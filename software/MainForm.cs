using System.IO.Ports;
using ScottPlot.WinForms;

namespace LiNbO3;

public partial class MainForm : Form
{
    private readonly PacketParser _parser = new();
    private readonly DataRecorder _recorder = new();
    private readonly object _sampleLock = new();
    private readonly Queue<double> _plotSamples = new();
    private readonly System.Windows.Forms.Timer _plotTimer = new() { Interval = 100 };
    private readonly System.Windows.Forms.Timer _handshakeTimer = new() { Interval = 500 };
    private double[] _displayedSamples = [];
    private uint _displayedSampleRate;
    private bool _chartSaveInProgress;
    private AmplitudeSweepForm? _sweepForm;
    private bool _sweepBusy;

    private SerialConnection? _serial;
    private DeviceInfo? _deviceInfo;
    private uint _sampleRate = 10_000;
    private uint _lastSequence;
    private uint _deviceDroppedBlocks;
    private long _hostDroppedBlocks;
    private long _lastCrcErrors;
    private long _lastFormatErrors;
    private double _latestVoltage;
    private double _chartWindowSeconds = 5.0;

    private readonly ComboBox _portCombo = new()
    {
        Width = 190,
        DropDownWidth = 240,
        DropDownStyle = ComboBoxStyle.DropDownList,
        Enabled = false
    };
    private readonly Button _editButton = new() { Text = "Edit", AutoSize = true };
    private readonly Button _saveButton = new() { Text = "Save", AutoSize = true, Enabled = false };
    private readonly Button _connectButton = new() { Text = "Connect", AutoSize = true };
    private readonly Button _disconnectButton = new() { Text = "Disconnect", AutoSize = true, Enabled = false };

    private readonly Button _acquireButton = new() { Text = "Acquire Once", AutoSize = true, Enabled = false };
    private readonly Button _startButton = new() { Text = "Start Stream", AutoSize = true, Enabled = false };
    private readonly Button _stopButton = new() { Text = "Stop Stream", AutoSize = true, Enabled = false };
    private readonly Button _saveChartButton = new() { Text = "Save CSV", AutoSize = true, Enabled = false };
    private readonly Button _clearChartButton = new() { Text = "Clear Chart", AutoSize = true, Enabled = false };
    private readonly NumericUpDown _chartWindowInput = new()
    {
        DecimalPlaces = 1,
        Increment = 0.5M,
        Minimum = 0.1M,
        Maximum = 30M,
        Value = 5M,
        Width = 70,
        TextAlign = HorizontalAlignment.Right
    };
    private readonly Button _recordButton = new() { Text = "Start CSV", AutoSize = true, Enabled = false };
    private readonly Button _recordStopButton = new() { Text = "Stop CSV", AutoSize = true, Enabled = false };

    private readonly NumericUpDown _dacA = CreateVoltageInput(-10, 10);
    private readonly NumericUpDown _dacB = CreateVoltageInput(-10, 10);
    private readonly Button _setAButton = new() { Text = "Set A", AutoSize = true, Enabled = false };
    private readonly Button _setBButton = new() { Text = "Set B", AutoSize = true, Enabled = false };
    private readonly Button _setBothButton = new() { Text = "Apply A+B", AutoSize = true, Enabled = false };
    private readonly Button _zeroButton = new() { Text = "Zero", AutoSize = true, Enabled = false };

    private readonly ComboBox _waveChannel = new()
    {
        Width = 65,
        DropDownStyle = ComboBoxStyle.DropDownList,
        Enabled = false
    };
    private readonly NumericUpDown _waveFrequency = new()
    {
        DecimalPlaces = 1, Increment = 1M, Minimum = 1M, Maximum = 1000M,
        Value = 10M, Width = 90, TextAlign = HorizontalAlignment.Right, Enabled = false
    };
    private readonly NumericUpDown _waveAmplitude = CreateVoltageInput(0, 10);
    private readonly NumericUpDown _waveOffset = CreateVoltageInput(-10, 10);
    private readonly Button _waveStartButton = new() { Text = "Start Sine", AutoSize = true, Enabled = false };
    private readonly Button _waveStopButton = new() { Text = "Stop Sine", AutoSize = true, Enabled = false };
    private readonly Button _sweepWindowButton = new() { Text = "Amplitude Sweep", AutoSize = true, Enabled = false };
    private readonly Label _waveStatus = new() { Text = "Stopped", AutoSize = true, Padding = new Padding(10, 7, 0, 0) };

    private readonly FormsPlot _plot = new() { Dock = DockStyle.Fill };
    private readonly RichTextBox _logBox = new()
    {
        Dock = DockStyle.Fill,
        ReadOnly = true,
        BackColor = Color.FromArgb(25, 25, 25),
        ForeColor = Color.Gainsboro,
        Font = new Font("Consolas", 9F),
        WordWrap = false
    };
    private readonly ToolStripStatusLabel _connectionStatus = new("Disconnected");
    private readonly ToolStripStatusLabel _dataStatus = new("No data");
    private readonly ToolStripStatusLabel _recordStatus = new("CSV idle");

    internal event Action<AdcDataBlock>? SweepAdcBlockReceived;
    internal event Action<SweepCaptureStatus>? SweepStatusReceived;
    internal event Action<bool>? DeviceReadyChanged;

    internal bool IsDeviceReady => _serial?.IsOpen == true && _deviceInfo is not null;
    internal bool IsSweepReady => IsDeviceReady && _deviceInfo!.ProtocolVersion >= 2;
    internal uint DeviceSampleRate => _deviceInfo?.SampleRate ?? _sampleRate;
    internal ushort DeviceMaximumWaveformFrequencyHz =>
        _deviceInfo is { WaveformMaximumFrequencyHz: > 0 } info ? info.WaveformMaximumFrequencyHz : (ushort)1000;

    public MainForm()
    {
        InitializeComponent();
        BuildUi();
        LoadSavedPort();
        _plotTimer.Tick += (_, _) => RefreshPlotAndStatus();
        _handshakeTimer.Tick += (_, _) => RequestDeviceHandshake();
        _plotTimer.Start();
        FormClosed += MainForm_FormClosed;
        AppendLog("LiNbO3 software started");
    }

    private static NumericUpDown CreateVoltageInput(decimal minimum, decimal maximum) => new()
    {
        DecimalPlaces = 3,
        Increment = 0.010M,
        Minimum = minimum,
        Maximum = maximum,
        Width = 90,
        TextAlign = HorizontalAlignment.Right,
        Enabled = false
    };

    private void BuildUi()
    {
        _waveChannel.Items.AddRange(["A", "B"]);
        _waveChannel.SelectedIndex = 0;

        var root = new TableLayoutPanel
        {
            Dock = DockStyle.Fill,
            ColumnCount = 1,
            RowCount = 7,
            Padding = new Padding(8)
        };
        for (int i = 0; i < 4; i++)
            root.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        root.RowStyles.Add(new RowStyle(SizeType.Percent, 70));
        root.RowStyles.Add(new RowStyle(SizeType.Percent, 30));
        root.RowStyles.Add(new RowStyle(SizeType.AutoSize));

        var connection = CreateFlowGroup("Connection");
        connection.Controls.AddRange([
            new Label { Text = "COM Port", AutoSize = true, Padding = new Padding(0, 7, 0, 0) },
            _portCombo, _editButton, _saveButton, _connectButton, _disconnectButton]);

        var acquisition = CreateFlowGroup("ADC Acquisition");
        acquisition.Controls.AddRange([
            _acquireButton, _startButton, _stopButton, _saveChartButton, _clearChartButton,
            new Label { Text = "Time window [s]", AutoSize = true, Padding = new Padding(12, 7, 0, 0) },
            _chartWindowInput,
            _recordButton, _recordStopButton, _sweepWindowButton]);

        var dac = CreateFlowGroup("DAC8562 DC Output");
        dac.Controls.AddRange([
            new Label { Text = "A [V]", AutoSize = true, Padding = new Padding(0, 7, 0, 0) }, _dacA, _setAButton,
            new Label { Text = "B [V]", AutoSize = true, Padding = new Padding(12, 7, 0, 0) }, _dacB, _setBButton,
            _setBothButton, _zeroButton]);

        var waveform = CreateFlowGroup("DAC Sine Wave");
        waveform.Controls.AddRange([
            new Label { Text = "Channel", AutoSize = true, Padding = new Padding(0, 7, 0, 0) }, _waveChannel,
            new Label { Text = "Frequency [Hz]", AutoSize = true, Padding = new Padding(10, 7, 0, 0) }, _waveFrequency,
            new Label { Text = "Amplitude peak [V]", AutoSize = true, Padding = new Padding(10, 7, 0, 0) }, _waveAmplitude,
            new Label { Text = "Offset [V]", AutoSize = true, Padding = new Padding(10, 7, 0, 0) }, _waveOffset,
            _waveStartButton, _waveStopButton, _waveStatus]);

        var logGroup = new GroupBox { Text = "Communication Log", Dock = DockStyle.Fill };
        var logLayout = new TableLayoutPanel { Dock = DockStyle.Fill, RowCount = 2, ColumnCount = 1 };
        logLayout.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
        logLayout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        var clearLog = new Button { Text = "Clear Log", AutoSize = true, Anchor = AnchorStyles.Right };
        clearLog.Click += (_, _) => _logBox.Clear();
        logLayout.Controls.Add(_logBox, 0, 0);
        logLayout.Controls.Add(clearLog, 0, 1);
        logGroup.Controls.Add(logLayout);

        var statusStrip = new StatusStrip();
        statusStrip.Items.Add(_connectionStatus);
        statusStrip.Items.Add(new ToolStripSeparator());
        statusStrip.Items.Add(_dataStatus);
        statusStrip.Items.Add(new ToolStripSeparator());
        statusStrip.Items.Add(_recordStatus);

        root.Controls.Add(connection, 0, 0);
        root.Controls.Add(acquisition, 0, 1);
        root.Controls.Add(dac, 0, 2);
        root.Controls.Add(waveform, 0, 3);
        root.Controls.Add(_plot, 0, 4);
        root.Controls.Add(logGroup, 0, 5);
        root.Controls.Add(statusStrip, 0, 6);
        Controls.Add(root);

        _plot.Plot.Title("LiNbO3 ADC Streaming");
        _plot.Plot.XLabel("Time [s]");
        _plot.Plot.YLabel("ADC Voltage [V]");

        _portCombo.DropDown += (_, _) => RefreshPorts();
        _editButton.Click += (_, _) => BeginPortEdit();
        _saveButton.Click += (_, _) => SavePort();
        _connectButton.Click += (_, _) => Connect();
        _disconnectButton.Click += (_, _) => Disconnect();
        _acquireButton.Click += (_, _) => SendCommand(Instructions.AdcAcquire);
        _startButton.Click += (_, _) => StartStreaming();
        _stopButton.Click += (_, _) => SendCommand(Instructions.StreamStop);
        _saveChartButton.Click += async (_, _) => await SaveChartCsvAsync();
        _clearChartButton.Click += (_, _) => ClearChart();
        _chartWindowInput.ValueChanged += (_, _) => ChangeChartWindow();
        _recordButton.Click += (_, _) => StartRecording();
        _recordStopButton.Click += async (_, _) => await StopRecordingSafeAsync();
        _setAButton.Click += (_, _) => SetDac(0, _dacA.Value);
        _setBButton.Click += (_, _) => SetDac(1, _dacB.Value);
        _setBothButton.Click += (_, _) => { SetDac(0, _dacA.Value); SetDac(1, _dacB.Value); };
        _zeroButton.Click += (_, _) => SetDac(2, 0M);
        _waveStartButton.Click += (_, _) => StartWaveform();
        _waveStopButton.Click += (_, _) => SendCommand(Instructions.WaveformStop);
        _sweepWindowButton.Click += (_, _) => ToggleSweepForm();
    }

    private static FlowLayoutPanel CreateFlowGroup(string title)
    {
        var panel = new FlowLayoutPanel
        {
            Dock = DockStyle.Top,
            AutoSize = true,
            WrapContents = false,
            Padding = new Padding(8),
            Margin = new Padding(0, 0, 0, 4)
        };
        panel.Controls.Add(new Label
        {
            Text = title,
            Font = new Font(SystemFonts.DefaultFont, FontStyle.Bold),
            AutoSize = true,
            Padding = new Padding(0, 7, 16, 0)
        });
        return panel;
    }

    private void LoadSavedPort()
    {
        string? savedPort = ApplicationSettingsStore.Load().PortName;
        RefreshPorts(savedPort);
        SetConnectionUi(false);
    }

    private void RefreshPorts(string? preferredPort = null)
    {
        string? selected = preferredPort ?? _portCombo.SelectedItem?.ToString() ?? _portCombo.Text;
        string[] ports = SerialPort.GetPortNames().OrderBy(port => port).ToArray();
        _portCombo.Items.Clear();
        _portCombo.Items.AddRange(ports);
        if (!string.IsNullOrWhiteSpace(selected) && ports.Contains(selected))
            _portCombo.SelectedItem = selected;
        else if (ports.Length > 0)
            _portCombo.SelectedIndex = 0;
        _connectButton.Enabled = _serial?.IsOpen != true && _portCombo.SelectedItem is not null && !_portCombo.Enabled;
    }

    private void BeginPortEdit()
    {
        RefreshPorts();
        _portCombo.Enabled = true;
        _editButton.Enabled = false;
        _saveButton.Enabled = true;
        _connectButton.Enabled = false;
        _portCombo.Focus();
        AppendLog("COM port edit mode");
    }

    private void SavePort()
    {
        try
        {
            ApplicationSettingsStore.Save(new ApplicationSettings(_portCombo.SelectedItem?.ToString()));
            _portCombo.Enabled = false;
            _editButton.Enabled = true;
            _saveButton.Enabled = false;
            _connectButton.Enabled = _portCombo.SelectedItem is not null;
            AppendLog($"COM port setting saved: {_portCombo.SelectedItem ?? "none"}");
        }
        catch (Exception ex)
        {
            AppendLog($"ERROR saving settings: {ex.Message}");
            MessageBox.Show(ex.Message, "Save failed", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }

    private void Connect()
    {
        if (_portCombo.SelectedItem is null)
        {
            MessageBox.Show("Select and save a COM port first.", "LiNbO3",
                MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        try
        {
            _serial = new SerialConnection(_parser, _portCombo.SelectedItem.ToString()!);
            _serial.PacketReceived += HandlePacket;
            _serial.Log += AppendLog;
            _serial.Error += ex => AppendLog($"SERIAL ERROR: {ex.Message}");
            _serial.Connect();
            SetConnectionUi(true, false);
            _connectionStatus.Text = $"Connected: {_serial.PortName} | waiting for device";
            RequestDeviceHandshake();
            _handshakeTimer.Start();
        }
        catch (Exception ex)
        {
            AppendLog($"CONNECTION FAILED: {ex.Message}");
            Disconnect();
            MessageBox.Show(ex.Message, "Connection failed", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }

    private void Disconnect()
    {
        _handshakeTimer.Stop();
        try
        {
            if (_serial?.IsOpen == true)
            {
                SendCommand(Instructions.StreamStop);
                SendCommand(Instructions.WaveformStop);
            }
            _serial?.Dispose();
        }
        catch (Exception ex)
        {
            AppendLog($"DISCONNECT ERROR: {ex.Message}");
        }
        finally
        {
            _serial = null;
            _deviceInfo = null;
            SetConnectionUi(false);
            _connectionStatus.Text = "Disconnected";
            _waveStatus.Text = "Stopped";
            DeviceReadyChanged?.Invoke(false);
        }
    }

    private void RequestDeviceHandshake()
    {
        if (_serial?.IsOpen != true || _deviceInfo is not null)
        {
            _handshakeTimer.Stop();
            return;
        }

        SendCommand(Instructions.DeviceInfo);
    }

    private void SetConnectionUi(bool connected, bool deviceReady = false)
    {
        _portCombo.Enabled = false;
        _editButton.Enabled = !connected;
        _saveButton.Enabled = false;
        _connectButton.Enabled = !connected && _portCombo.SelectedItem is not null;
        _disconnectButton.Enabled = connected;
        bool enabled = connected && deviceReady && !_sweepBusy;
        _acquireButton.Enabled = enabled;
        _startButton.Enabled = enabled;
        _stopButton.Enabled = enabled;
        _recordButton.Enabled = enabled && !_recorder.IsRecording;
        _setAButton.Enabled = enabled;
        _setBButton.Enabled = enabled;
        _setBothButton.Enabled = enabled;
        _zeroButton.Enabled = enabled;
        _dacA.Enabled = enabled;
        _dacB.Enabled = enabled;
        _waveChannel.Enabled = enabled;
        _waveFrequency.Enabled = enabled;
        _waveAmplitude.Enabled = enabled;
        _waveOffset.Enabled = enabled;
        _waveStartButton.Enabled = enabled;
        _waveStopButton.Enabled = enabled;
        _sweepWindowButton.Enabled = (enabled && IsSweepReady) || _sweepForm is { IsDisposed: false };
    }

    private bool SendCommand(byte instruction, ReadOnlySpan<byte> payload = default)
    {
        try
        {
            if (_serial?.IsOpen != true)
                return false;
            _serial.Send(instruction, payload);
            return true;
        }
        catch (Exception ex)
        {
            AppendLog($"SEND FAILED {Instructions.NameOf(instruction)}: {ex.Message}");
            return false;
        }
    }

    internal bool StartSweepCapture(byte channel, uint frequencyMillihz,
                                    int amplitudeMillivolts, ushort cycles) =>
        IsSweepReady && SendCommand(Instructions.SweepCaptureStart,
            DeviceProtocol.CreateSweepCapturePayload(channel, frequencyMillihz, amplitudeMillivolts, cycles));

    internal bool StopSweepCapture() => SendCommand(Instructions.SweepCaptureStop);

    internal void AppendSweepLog(string message) => AppendLog(message);

    internal void SetSweepBusy(bool busy)
    {
        if (IsDisposed)
            return;
        if (InvokeRequired)
        {
            try { BeginInvoke(() => SetSweepBusy(busy)); }
            catch (InvalidOperationException) { }
            return;
        }
        _sweepBusy = busy;
        SetConnectionUi(_serial?.IsOpen == true, _deviceInfo is not null);
    }

    private void ToggleSweepForm()
    {
        if (_sweepForm is null || _sweepForm.IsDisposed)
        {
            var form = new AmplitudeSweepForm(this);
            _sweepForm = form;
            _sweepWindowButton.Text = "Close Sweep";
            form.FormClosed += (_, _) =>
            {
                if (ReferenceEquals(_sweepForm, form))
                    _sweepForm = null;
                _sweepWindowButton.Text = "Amplitude Sweep";
                _sweepWindowButton.Enabled = IsSweepReady;
            };
            form.Show(this);
        }
        else
        {
            _sweepForm.Close();
        }
    }

    private void StartStreaming()
    {
        _lastSequence = 0;
        _deviceDroppedBlocks = 0;
        Interlocked.Exchange(ref _hostDroppedBlocks, 0);
        lock (_sampleLock)
            _plotSamples.Clear();
        SendCommand(Instructions.StreamStart);
    }

    private void SetDac(byte channel, decimal volts)
    {
        int millivolts = Decimal.ToInt32(decimal.Round(volts * 1000M));
        SendCommand(Instructions.DacSet, DeviceProtocol.CreateDacPayload(channel, millivolts));
        _waveStatus.Text = "Stopped by DC command";
    }

    private void StartWaveform()
    {
        decimal amplitude = _waveAmplitude.Value;
        decimal offset = _waveOffset.Value;
        if (offset - amplitude < -10M || offset + amplitude > 10M)
        {
            string message = "Offset ± amplitude must remain within -10 V to +10 V.";
            AppendLog($"WAVEFORM REJECTED: {message}");
            MessageBox.Show(message, "Invalid sine wave", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return;
        }
        byte channel = (byte)Math.Max(0, _waveChannel.SelectedIndex);
        uint frequencyMillihz = checked((uint)decimal.Round(_waveFrequency.Value * 1000M));
        int amplitudeMv = Decimal.ToInt32(decimal.Round(amplitude * 1000M));
        int offsetMv = Decimal.ToInt32(decimal.Round(offset * 1000M));
        SendCommand(Instructions.WaveformStart,
            DeviceProtocol.CreateWaveformPayload(channel, frequencyMillihz, amplitudeMv, offsetMv));
    }

    private void HandlePacket(Packet packet)
    {
        if (DeviceProtocol.TryDecodeAdc(packet, out AdcDataBlock? block) && block is not null)
        {
            HandleAdcBlock(block);
            return;
        }
        if (DeviceProtocol.TryDecodeDeviceInfo(packet, out DeviceInfo? info) && info is not null)
        {
            _deviceInfo = info;
            _sampleRate = info.SampleRate;
            BeginInvoke(() =>
            {
                _handshakeTimer.Stop();
                if (info.WaveformMaximumFrequencyHz > 0)
                    _waveFrequency.Maximum = info.WaveformMaximumFrequencyHz;
                SetConnectionUi(true, true);
                _connectionStatus.Text = $"{info.Name} | FW {info.FirmwareVersion} | {info.SampleRate:N0} SPS";
                DeviceReadyChanged?.Invoke(IsSweepReady);
                SendCommand(Instructions.DacGet);
            });
            AppendLog($"RX DEVICE_INFO: {info.Name}, FW {info.FirmwareVersion}, protocol {info.ProtocolVersion}, " +
                      $"ADC {info.SampleRate} SPS, DAC {info.DacMinimumMillivolts / 1000.0:F1}.." +
                      $"{info.DacMaximumMillivolts / 1000.0:F1} V, sine max {info.WaveformMaximumFrequencyHz} Hz");
            if (info.ProtocolVersion < 2)
                AppendLog("Amplitude sweep is disabled because firmware protocol version 2 or later is required.");
            return;
        }
        if (DeviceProtocol.TryDecodeDacStatus(packet, out DacStatus? dac) && dac is not null)
        {
            BeginInvoke(() =>
            {
                if (dac.Status == 0)
                {
                    _dacA.Value = Math.Clamp(dac.ChannelAMillivolts / 1000M, _dacA.Minimum, _dacA.Maximum);
                    _dacB.Value = Math.Clamp(dac.ChannelBMillivolts / 1000M, _dacB.Minimum, _dacB.Maximum);
                }
            });
            AppendLog(dac.Status == 0
                ? $"RX DAC_STATUS OK: A={dac.ChannelAMillivolts} mV, B={dac.ChannelBMillivolts} mV"
                : $"RX DAC_STATUS ERROR: code {dac.Status}");
            return;
        }
        if (DeviceProtocol.TryDecodeWaveformStatus(packet, out WaveformStatus? wave) && wave is not null)
        {
            BeginInvoke(() => _waveStatus.Text = wave.Status == 0
                ? (wave.Running ? $"Running {wave.FrequencyMillihz / 1000.0:F1} Hz / {wave.PointCount} points" : "Stopped")
                : $"Error {wave.Status}");
            AppendLog(wave.Status == 0
                ? $"RX WAVEFORM_STATUS: {(wave.Running ? "RUN" : "STOP")}, channel {(char)('A' + wave.Channel)}, " +
                  $"f={wave.FrequencyMillihz / 1000.0:F3} Hz, amplitude={wave.AmplitudeMillivolts} mV, offset={wave.OffsetMillivolts} mV"
                : $"RX WAVEFORM_STATUS ERROR: code {wave.Status}");
            return;
        }
        if (DeviceProtocol.TryDecodeSweepStatus(packet, out SweepCaptureStatus? sweep) && sweep is not null)
        {
            AppendLog($"RX SWEEP_STATUS: state={sweep.State}, status={sweep.Status}, " +
                      $"amplitude={sweep.AppliedAmplitudeMillivolts} mV, " +
                      $"samples={sweep.CapturedSamples}/{sweep.TargetSamples}, drops={sweep.DroppedBlocks}");
            SweepStatusReceived?.Invoke(sweep);
            return;
        }
        if (packet.Instruction == Instructions.Ack && packet.Data.Length >= 2)
        {
            AppendLog($"RX ACK {Instructions.NameOf(packet.Data[0])}: status {packet.Data[1]}");
            return;
        }
        if (packet.Instruction == Instructions.Error && packet.Data.Length >= 2)
        {
            AppendLog($"RX ERROR {Instructions.NameOf(packet.Data[0])}: code {packet.Data[1]}");
            return;
        }
        AppendLog($"RX UNKNOWN {Instructions.NameOf(packet.Instruction)} ({packet.Data.Length} payload bytes)");
    }

    private void HandleAdcBlock(AdcDataBlock block)
    {
        if (_lastSequence != 0 && block.Sequence > _lastSequence + 1)
            Interlocked.Add(ref _hostDroppedBlocks, block.Sequence - _lastSequence - 1);
        _lastSequence = block.Sequence;
        _deviceDroppedBlocks = block.DeviceDroppedBlocks;
        _sampleRate = block.SampleRate;
        double scale = 3.3 / ((1u << block.AdcBits) - 1u);
        lock (_sampleLock)
        {
            int capacity = GetChartCapacity(_sampleRate, _chartWindowSeconds);
            foreach (ushort raw in block.Samples)
            {
                _latestVoltage = raw * scale;
                _plotSamples.Enqueue(_latestVoltage);
            }
            while (_plotSamples.Count > capacity)
                _plotSamples.Dequeue();
        }
        _recorder.TryWrite(block);
        SweepAdcBlockReceived?.Invoke(block);
    }

    private static int GetChartCapacity(uint sampleRate, double windowSeconds)
    {
        double requestedSamples = Math.Ceiling(sampleRate * windowSeconds);
        return (int)Math.Clamp(requestedSamples, 1.0, int.MaxValue);
    }

    private void ClearChart()
    {
        lock (_sampleLock)
            _plotSamples.Clear();

        _displayedSamples = [];
        _displayedSampleRate = 0;
        _plot.Plot.Clear();
        _plot.Plot.Axes.SetLimitsX(0, _chartWindowSeconds);
        _plot.Refresh();
        _saveChartButton.Enabled = false;
        _clearChartButton.Enabled = false;
        AppendLog("Chart cleared");
    }

    private void ChangeChartWindow()
    {
        lock (_sampleLock)
        {
            _chartWindowSeconds = Decimal.ToDouble(_chartWindowInput.Value);
            int capacity = GetChartCapacity(_sampleRate, _chartWindowSeconds);
            while (_plotSamples.Count > capacity)
                _plotSamples.Dequeue();
        }

        RefreshPlotAndStatus();
    }

    private void RefreshPlotAndStatus()
    {
        double[] samples;
        uint sampleRate;
        double windowSeconds;
        lock (_sampleLock)
        {
            samples = _plotSamples.ToArray();
            sampleRate = _sampleRate;
            windowSeconds = _chartWindowSeconds;
        }

        _displayedSamples = samples;
        _displayedSampleRate = sampleRate;
        _plot.Plot.Clear();
        if (samples.Length > 0 && sampleRate > 0)
        {
            _plot.Plot.Add.Signal(samples, 1.0 / sampleRate);
            _plot.Plot.Axes.AutoScaleY();
        }
        _plot.Plot.Axes.SetLimitsX(0, windowSeconds);
        _plot.Refresh();
        _saveChartButton.Enabled = !_chartSaveInProgress && samples.Length > 0;
        _clearChartButton.Enabled = samples.Length > 0;
        _dataStatus.Text = $"ADC {_latestVoltage:F4} V | {_sampleRate:N0} SPS | Packets {_parser.ValidPacketCount:N0} | " +
                           $"Host drop {_hostDroppedBlocks:N0} | Device drop {_deviceDroppedBlocks:N0} | CRC {_parser.CrcErrorCount:N0}";
        if (_recorder.IsRecording)
            _recordStatus.Text = $"CSV {_recorder.WrittenSamples:N0} samples | queue drop {_recorder.DroppedBlocks:N0}";
        if (_parser.CrcErrorCount != _lastCrcErrors)
        {
            AppendLog($"CRC ERROR count changed: {_lastCrcErrors} -> {_parser.CrcErrorCount}");
            _lastCrcErrors = _parser.CrcErrorCount;
        }
        if (_parser.FormatErrorCount != _lastFormatErrors)
        {
            AppendLog($"PACKET FORMAT ERROR count changed: {_lastFormatErrors} -> {_parser.FormatErrorCount}");
            _lastFormatErrors = _parser.FormatErrorCount;
        }
    }

    private async Task SaveChartCsvAsync()
    {
        double[] samples = (double[])_displayedSamples.Clone();
        uint sampleRate = _displayedSampleRate;

        if (samples.Length == 0 || sampleRate == 0)
        {
            MessageBox.Show("There is no chart data to save.", "Save CSV",
                MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }

        using var dialog = new SaveFileDialog
        {
            Title = "Save Current Chart Data",
            Filter = "CSV files (*.csv)|*.csv",
            DefaultExt = "csv",
            AddExtension = true,
            FileName = $"LiNbO3_Chart_{DateTime.Now:yyyyMMdd_HHmmss}.csv"
        };
        if (dialog.ShowDialog(this) != DialogResult.OK)
            return;

        try
        {
            _chartSaveInProgress = true;
            _saveChartButton.Enabled = false;
            await ChartCsvExporter.SaveAsync(dialog.FileName, samples, sampleRate);
            if (!_recorder.IsRecording)
                _recordStatus.Text = $"Chart saved: {samples.Length:N0} samples";
            AppendLog($"CHART CSV saved: {dialog.FileName} ({samples.Length} samples at {sampleRate} SPS)");
        }
        catch (Exception ex)
        {
            AppendLog($"CHART CSV SAVE ERROR: {ex.Message}");
            MessageBox.Show(ex.Message, "CSV save failed",
                MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
        finally
        {
            _chartSaveInProgress = false;
            _saveChartButton.Enabled = _displayedSamples.Length > 0;
        }
    }

    private void StartRecording()
    {
        using var dialog = new SaveFileDialog
        {
            Filter = "CSV files (*.csv)|*.csv",
            DefaultExt = "csv",
            AddExtension = true,
            FileName = $"LiNbO3_{DateTime.Now:yyyyMMdd_HHmmss}.csv"
        };
        if (dialog.ShowDialog(this) != DialogResult.OK)
            return;
        try
        {
            _recorder.Start(dialog.FileName, _deviceInfo);
            _recordButton.Enabled = false;
            _recordStopButton.Enabled = true;
            _recordStatus.Text = $"Recording: {Path.GetFileName(dialog.FileName)}";
            AppendLog($"CSV recording started: {dialog.FileName}");
        }
        catch (Exception ex)
        {
            AppendLog($"CSV START ERROR: {ex.Message}");
            MessageBox.Show(ex.Message, "Recording failed", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }

    private async Task StopRecordingSafeAsync()
    {
        try
        {
            await _recorder.StopAsync();
            _recordButton.Enabled = _serial?.IsOpen == true && _deviceInfo is not null;
            _recordStopButton.Enabled = false;
            _recordStatus.Text = $"CSV stopped: {_recorder.WrittenSamples:N0} samples";
            AppendLog($"CSV recording stopped: {_recorder.WrittenSamples} samples, {_recorder.DroppedBlocks} queue drops");
        }
        catch (Exception ex)
        {
            AppendLog($"CSV STOP ERROR: {ex.Message}");
        }
    }

    private void AppendLog(string message)
    {
        if (IsDisposed)
            return;
        if (InvokeRequired)
        {
            try { BeginInvoke(() => AppendLog(message)); } catch (InvalidOperationException) { }
            return;
        }
        if (_logBox.TextLength > 40_000)
        {
            _logBox.Select(0, 10_000);
            _logBox.SelectedText = string.Empty;
        }
        _logBox.AppendText($"[{DateTime.Now:HH:mm:ss.fff}] {message}{Environment.NewLine}");
        _logBox.SelectionStart = _logBox.TextLength;
        _logBox.ScrollToCaret();
    }

    private void MainForm_FormClosed(object? sender, FormClosedEventArgs e)
    {
        _plotTimer.Stop();
        Disconnect();
        try
        {
            _recorder.DisposeAsync().AsTask().GetAwaiter().GetResult();
        }
        catch (Exception ex)
        {
            System.Diagnostics.Debug.WriteLine($"Recorder shutdown error: {ex}");
        }
    }
}
