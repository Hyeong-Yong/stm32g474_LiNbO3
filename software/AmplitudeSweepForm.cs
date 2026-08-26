using ScottPlot.WinForms;

namespace LiNbO3;

public sealed class AmplitudeSweepForm : Form
{
    private const int SweepPointCount = 21;
    private const double SweepStepVolts = 0.5;

    private readonly MainForm _owner;
    private readonly object _captureLock = new();
    private readonly List<double> _capturedVoltages = [];
    private readonly List<SweepResult> _results = [];
    private TaskCompletionSource<SweepCaptureStatus>? _stageCompletion;
    private CancellationTokenSource? _runCancellation;
    private bool _acceptSamples;
    private bool _closing;
    private int _expectedAmplitudeMillivolts;

    private readonly ComboBox _channel = new()
    {
        Width = 65,
        DropDownStyle = ComboBoxStyle.DropDownList
    };
    private readonly NumericUpDown _frequency = new()
    {
        DecimalPlaces = 1,
        Increment = 1M,
        Minimum = 1M,
        Maximum = 1000M,
        Value = 10M,
        Width = 90,
        TextAlign = HorizontalAlignment.Right
    };
    private readonly NumericUpDown _cycles = new()
    {
        Minimum = 1,
        Maximum = 100,
        Value = 10,
        Width = 60,
        TextAlign = HorizontalAlignment.Right
    };
    private readonly Button _startButton = new() { Text = "Start Sweep", AutoSize = true };
    private readonly Button _stopButton = new() { Text = "Stop", AutoSize = true, Enabled = false };
    private readonly Button _saveButton = new() { Text = "Save Results CSV", AutoSize = true, Enabled = false };
    private readonly ProgressBar _progress = new() { Minimum = 0, Maximum = SweepPointCount, Width = 180 };
    private readonly Label _status = new()
    {
        AutoSize = true,
        Padding = new Padding(10, 7, 0, 0),
        Text = "Ready"
    };
    private readonly FormsPlot _plot = new() { Dock = DockStyle.Fill };
    private readonly DataGridView _grid = new()
    {
        Dock = DockStyle.Fill,
        ReadOnly = true,
        AllowUserToAddRows = false,
        AllowUserToDeleteRows = false,
        AllowUserToResizeRows = false,
        AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill,
        RowHeadersVisible = false,
        SelectionMode = DataGridViewSelectionMode.FullRowSelect
    };

    public AmplitudeSweepForm(MainForm owner)
    {
        _owner = owner;
        Text = "LiNbO3 Amplitude Sweep";
        ClientSize = new Size(1050, 760);
        MinimumSize = new Size(850, 600);
        StartPosition = FormStartPosition.CenterParent;
        BuildUi();

        _channel.Items.AddRange(["A", "B"]);
        _channel.SelectedIndex = 0;
        _frequency.Maximum = Math.Max(1, (int)owner.DeviceMaximumWaveformFrequencyHz);
        _startButton.Enabled = owner.IsSweepReady;
        _startButton.Click += async (_, _) => await RunSweepAsync();
        _stopButton.Click += (_, _) => CancelSweep();
        _saveButton.Click += async (_, _) => await SaveResultsAsync();

        owner.SweepAdcBlockReceived += HandleAdcBlock;
        owner.SweepStatusReceived += HandleSweepStatus;
        owner.DeviceReadyChanged += HandleDeviceReadyChanged;
        FormClosing += AmplitudeSweepForm_FormClosing;
    }

    private void BuildUi()
    {
        var controls = new FlowLayoutPanel
        {
            Dock = DockStyle.Fill,
            AutoSize = true,
            WrapContents = true,
            Padding = new Padding(8)
        };
        controls.Controls.AddRange([
            CreateLabel("Channel"), _channel,
            CreateLabel("Frequency [Hz]", 10), _frequency,
            CreateLabel("Cycles", 10), _cycles,
            CreateLabel("Offset: 0 V fixed", 14),
            _startButton, _stopButton, _saveButton, _progress, _status]);

        _grid.Columns.Add("Applied", "Applied amplitude [Vpeak]");
        _grid.Columns.Add("Measured", "Measured ADC amplitude [Vpeak]");
        _grid.Columns.Add("Offset", "Measured offset [V]");
        _grid.Columns.Add("Rmse", "Fit RMSE [V]");
        _grid.Columns.Add("Samples", "Samples");

        var note = new Label
        {
            Dock = DockStyle.Fill,
            AutoSize = true,
            Padding = new Padding(8, 4, 8, 4),
            Text = "Sweep: 0, 0.5, ... 10 Vpeak. Measured values use the ADC 0-3.3 V conversion; external analog scaling is not applied."
        };

        var layout = new TableLayoutPanel
        {
            Dock = DockStyle.Fill,
            ColumnCount = 1,
            RowCount = 4,
            Padding = new Padding(8)
        };
        layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        layout.RowStyles.Add(new RowStyle(SizeType.Percent, 62));
        layout.RowStyles.Add(new RowStyle(SizeType.Percent, 38));
        layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        layout.Controls.Add(controls, 0, 0);
        layout.Controls.Add(_plot, 0, 1);
        layout.Controls.Add(_grid, 0, 2);
        layout.Controls.Add(note, 0, 3);
        Controls.Add(layout);

        _plot.Plot.Title("Applied DAC Amplitude vs Measured ADC Amplitude");
        _plot.Plot.XLabel("Applied amplitude [Vpeak]");
        _plot.Plot.YLabel("Measured ADC amplitude [Vpeak]");
    }

    private static Label CreateLabel(string text, int leftPadding = 0) => new()
    {
        Text = text,
        AutoSize = true,
        Padding = new Padding(leftPadding, 7, 0, 0)
    };

    private async Task RunSweepAsync()
    {
        if (_runCancellation is not null || !_owner.IsSweepReady)
        {
            MessageBox.Show("Connect to a ready LiNbO3 device first.", "Amplitude Sweep",
                MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }

        byte channel = (byte)Math.Max(0, _channel.SelectedIndex);
        double frequencyHz = (double)_frequency.Value;
        uint frequencyMillihz = checked((uint)decimal.Round(_frequency.Value * 1000M));
        ushort cycles = checked((ushort)_cycles.Value);
        _runCancellation = new CancellationTokenSource();
        CancellationToken cancellationToken = _runCancellation.Token;
        bool completed = false;

        _results.Clear();
        _grid.Rows.Clear();
        _plot.Plot.Clear();
        _plot.Refresh();
        _progress.Value = 0;
        SetRunningUi(true);
        _owner.SetSweepBusy(true);
        _owner.AppendSweepLog($"Amplitude sweep started: channel {(char)('A' + channel)}, " +
                              $"frequency={frequencyHz:F3} Hz, cycles={cycles}");

        try
        {
            for (int point = 0; point < SweepPointCount; point++)
            {
                cancellationToken.ThrowIfCancellationRequested();
                double appliedVolts = point * SweepStepVolts;
                int amplitudeMillivolts = point * 500;
                _status.Text = $"Measuring {appliedVolts:F1} Vpeak ({point + 1}/{SweepPointCount})";

                SweepResult result = await CaptureStageAsync(
                    channel, frequencyMillihz, frequencyHz, amplitudeMillivolts, cycles, cancellationToken);
                _results.Add(result);
                AddResultToUi(result);
                _progress.Value = point + 1;
            }

            completed = true;
            _status.Text = $"Complete: {_results.Count} points";
            _owner.AppendSweepLog($"Amplitude sweep completed: {_results.Count} points");
        }
        catch (OperationCanceledException)
        {
            _status.Text = "Cancelled";
            _owner.AppendSweepLog("Amplitude sweep cancelled");
        }
        catch (Exception ex)
        {
            _status.Text = $"Error: {ex.Message}";
            _owner.AppendSweepLog($"AMPLITUDE SWEEP ERROR: {ex.Message}");
            if (!_closing)
                MessageBox.Show(ex.Message, "Amplitude sweep failed",
                    MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
        finally
        {
            if (!completed && _owner.IsSweepReady)
                _owner.StopSweepCapture();
            _runCancellation.Dispose();
            _runCancellation = null;
            _owner.SetSweepBusy(false);
            if (!_closing && !IsDisposed)
                SetRunningUi(false);
        }
    }

    private async Task<SweepResult> CaptureStageAsync(
        byte channel, uint frequencyMillihz, double frequencyHz,
        int amplitudeMillivolts, ushort cycles, CancellationToken cancellationToken)
    {
        var completion = new TaskCompletionSource<SweepCaptureStatus>(
            TaskCreationOptions.RunContinuationsAsynchronously);
        lock (_captureLock)
        {
            _capturedVoltages.Clear();
            _acceptSamples = false;
            _expectedAmplitudeMillivolts = amplitudeMillivolts;
            _stageCompletion = completion;
        }

        if (!_owner.StartSweepCapture(channel, frequencyMillihz, amplitudeMillivolts, cycles))
        {
            lock (_captureLock)
                _stageCompletion = null;
            throw new IOException("Failed to transmit the sweep capture command.");
        }

        double captureSeconds = cycles / frequencyHz;
        TimeSpan timeout = TimeSpan.FromSeconds(Math.Clamp(captureSeconds * 2.0 + 5.0, 8.0, 240.0));
        SweepCaptureStatus status;
        try
        {
            status = await completion.Task.WaitAsync(timeout, cancellationToken);
        }
        finally
        {
            lock (_captureLock)
            {
                _acceptSamples = false;
                if (ReferenceEquals(_stageCompletion, completion))
                    _stageCompletion = null;
            }
        }

        if (status.State != SweepCaptureState.Complete || status.Status != 0)
            throw new InvalidOperationException(
                $"Capture failed (state={status.State}, status={status.Status}, drops={status.DroppedBlocks}).");

        double[] captured;
        lock (_captureLock)
            captured = _capturedVoltages.ToArray();
        if (captured.Length != status.TargetSamples || status.CapturedSamples != status.TargetSamples)
            throw new InvalidDataException(
                $"Expected {status.TargetSamples} samples but received {captured.Length}.");

        SineFitResult fit = SineAmplitudeEstimator.Estimate(captured, _owner.DeviceSampleRate, frequencyHz);
        return new SweepResult(
            amplitudeMillivolts / 1000.0,
            fit.Amplitude,
            fit.Offset,
            fit.RootMeanSquareError,
            captured.Length,
            frequencyHz,
            cycles);
    }

    private void HandleAdcBlock(AdcDataBlock block)
    {
        lock (_captureLock)
        {
            if (!_acceptSamples || _stageCompletion is null)
                return;
            double fullScale = (1u << block.AdcBits) - 1u;
            foreach (ushort raw in block.Samples)
                _capturedVoltages.Add(raw * 3.3 / fullScale);
        }
    }

    private void HandleSweepStatus(SweepCaptureStatus status)
    {
        TaskCompletionSource<SweepCaptureStatus>? completion = null;
        lock (_captureLock)
        {
            if (_stageCompletion is null ||
                status.AppliedAmplitudeMillivolts != _expectedAmplitudeMillivolts)
                return;

            if (status.State == SweepCaptureState.Capturing && status.Status == 0)
            {
                _acceptSamples = true;
            }
            else
            {
                _acceptSamples = false;
                completion = _stageCompletion;
            }
        }
        completion?.TrySetResult(status);
    }

    private void HandleDeviceReadyChanged(bool ready)
    {
        if (InvokeRequired)
        {
            try { BeginInvoke(() => HandleDeviceReadyChanged(ready)); }
            catch (InvalidOperationException) { }
            return;
        }
        if (!ready)
        {
            _runCancellation?.Cancel();
            _status.Text = "Device disconnected";
        }
        _startButton.Enabled = ready && _runCancellation is null;
    }

    private void AddResultToUi(SweepResult result)
    {
        _grid.Rows.Add(
            result.AppliedAmplitudeVolts.ToString("F1"),
            result.MeasuredAmplitudeVolts.ToString("F6"),
            result.MeasuredOffsetVolts.ToString("F6"),
            result.RootMeanSquareErrorVolts.ToString("F6"),
            result.SampleCount.ToString("N0"));

        double[] applied = _results.Select(item => item.AppliedAmplitudeVolts).ToArray();
        double[] measured = _results.Select(item => item.MeasuredAmplitudeVolts).ToArray();
        _plot.Plot.Clear();
        _plot.Plot.Add.Scatter(applied, measured);
        _plot.Plot.Axes.AutoScale();
        _plot.Refresh();
    }

    private void SetRunningUi(bool running)
    {
        _channel.Enabled = !running;
        _frequency.Enabled = !running;
        _cycles.Enabled = !running;
        _startButton.Enabled = !running && _owner.IsSweepReady;
        _stopButton.Enabled = running;
        _saveButton.Enabled = !running && _results.Count > 0;
    }

    private void CancelSweep()
    {
        _runCancellation?.Cancel();
        if (_owner.IsSweepReady)
            _owner.StopSweepCapture();
    }

    private async Task SaveResultsAsync()
    {
        if (_results.Count == 0)
            return;
        SweepResult[] snapshot = _results.ToArray();
        using var dialog = new SaveFileDialog
        {
            Title = "Save Amplitude Sweep Results",
            Filter = "CSV files (*.csv)|*.csv",
            DefaultExt = "csv",
            AddExtension = true,
            FileName = $"LiNbO3_Sweep_{DateTime.Now:yyyyMMdd_HHmmss}.csv"
        };
        if (dialog.ShowDialog(this) != DialogResult.OK)
            return;

        try
        {
            _saveButton.Enabled = false;
            await SweepCsvExporter.SaveAsync(dialog.FileName, snapshot);
            _status.Text = $"Saved {snapshot.Length} points";
            _owner.AppendSweepLog($"SWEEP CSV saved: {dialog.FileName} ({snapshot.Length} points)");
        }
        catch (Exception ex)
        {
            _owner.AppendSweepLog($"SWEEP CSV SAVE ERROR: {ex.Message}");
            MessageBox.Show(ex.Message, "CSV save failed",
                MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
        finally
        {
            if (!_closing)
                _saveButton.Enabled = _runCancellation is null && _results.Count > 0;
        }
    }

    private void AmplitudeSweepForm_FormClosing(object? sender, FormClosingEventArgs e)
    {
        _closing = true;
        CancelSweep();
        _owner.SweepAdcBlockReceived -= HandleAdcBlock;
        _owner.SweepStatusReceived -= HandleSweepStatus;
        _owner.DeviceReadyChanged -= HandleDeviceReadyChanged;
    }
}
