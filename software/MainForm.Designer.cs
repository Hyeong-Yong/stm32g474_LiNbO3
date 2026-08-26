#nullable enable

namespace LiNbO3;

partial class MainForm
{
    private System.ComponentModel.IContainer? components;

    protected override void Dispose(bool disposing)
    {
        if (disposing)
            components?.Dispose();
        base.Dispose(disposing);
    }

    private void InitializeComponent()
    {
        components = new System.ComponentModel.Container();
        AutoScaleMode = AutoScaleMode.Font;
        ClientSize = new Size(1320, 900);
        MinimumSize = new Size(1080, 720);
        Name = "MainForm";
        StartPosition = FormStartPosition.CenterScreen;
        Text = "LiNbO3";
    }
}
