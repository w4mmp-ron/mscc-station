using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Layout;
using Avalonia.Media;

namespace MSCC.Avalonia;

/// <summary>Simple owner-centered Yes/No/Cancel dialogs (WPF MessageBox stand-in).</summary>
internal static class MsccDialog
{
    public enum Result
    {
        Cancel = 0,
        No = 1,
        Yes = 2,
        Ok = 3
    }

    public static Task AlertAsync(string message, string title = "MSCC")
        => ShowAsync(title, message, ok: true).ContinueWith(_ => { });

    public static async Task<bool> ConfirmAsync(string message, string title = "MSCC")
        => await ShowAsync(title, message, yesNo: true) == Result.Yes;

    /// <summary>Yes / No; closing the window with its X gives Cancel.</summary>
    public static Task<Result> YesNoAsync(string message, string title = "MSCC")
        => ShowAsync(title, message, yesNo: true);

    private static IBrush FaceBrush(string key, string fallback)
    {
        if (Application.Current?.TryGetResource(key, null, out var value) == true && value is IBrush brush)
            return brush;
        return new SolidColorBrush(Color.Parse(fallback));
    }

    public static Task<Result> YesNoCancelAsync(string message, string title = "MSCC")
        => ShowAsync(title, message, yesNoCancel: true);

    /// <summary>
    /// Three captions. The first is the default (Result.Yes), the second is Result.No,
    /// and the third or the window X is Result.Cancel.
    /// </summary>
    public static Task<Result> ChooseAsync(string message, string title, string yes, string no, string cancel)
        => ShowAsync(title, message, yesNoCancel: true, yesCaption: yes, noCaption: no, cancelCaption: cancel);

    public static async Task<bool> OkCancelAsync(string message, string title = "MSCC")
        => await ShowAsync(title, message, okCancel: true) == Result.Ok;

    private static async Task<Result> ShowAsync(
        string title,
        string message,
        bool ok = false,
        bool yesNo = false,
        bool yesNoCancel = false,
        bool okCancel = false,
        string? yesCaption = null,
        string? noCaption = null,
        string? cancelCaption = null)
    {
        var owner = Owner();
        var chosen = Result.Cancel;

        var win = new Window
        {
            Title = title,
            Width = 460,
            SizeToContent = SizeToContent.Height,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            CanResize = false,
            ShowInTaskbar = false,
            Background = new SolidColorBrush(Color.Parse("#FF2B2B2B")),
        };

        var text = new TextBlock
        {
            Text = message,
            TextWrapping = TextWrapping.Wrap,
            Foreground = FaceBrush("UiInputTextBrush", "#FFFFFFFF"),
            FontSize = 13,
            Margin = new Thickness(16, 16, 16, 8),
        };

        var buttons = new StackPanel
        {
            Orientation = Orientation.Horizontal,
            HorizontalAlignment = HorizontalAlignment.Right,
            Spacing = 8,
            Margin = new Thickness(16, 8, 16, 16),
        };

        Button Add(string caption, Result result, bool isDefault = false, bool isCancel = false)
        {
            var b = new Button
            {
                Content = caption,
                MinWidth = 80,
                Height = 28,
                IsDefault = isDefault,
                IsCancel = isCancel,
            };
            b.Classes.Add("mscc-bar");
            b.Classes.Add("mscc-nobar");
            b.Click += (_, _) =>
            {
                chosen = result;
                win.Close();
            };
            buttons.Children.Add(b);
            return b;
        }

        if (ok)
            Add("OK", Result.Ok, isDefault: true, isCancel: true);
        else if (okCancel)
        {
            Add("OK", Result.Ok, isDefault: true);
            Add("Cancel", Result.Cancel, isCancel: true);
        }
        else if (yesNoCancel)
        {
            Add(yesCaption ?? "Yes", Result.Yes, isDefault: true);
            Add(noCaption ?? "No", Result.No);
            Add(cancelCaption ?? "Cancel", Result.Cancel, isCancel: true);
        }
        else
        {
            Add("Yes", Result.Yes, isDefault: true);
            Add("No", Result.No, isCancel: true);
        }

        win.Content = new StackPanel { Children = { text, buttons } };

        if (owner != null)
            await win.ShowDialog(owner);
        else
        {
            win.WindowStartupLocation = WindowStartupLocation.CenterScreen;
            win.Show();
            var tcs = new TaskCompletionSource();
            win.Closed += (_, _) => tcs.TrySetResult();
            await tcs.Task;
        }

        return chosen;
    }

    private static Window? Owner()
    {
        if (Application.Current?.ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desk)
            return desk.MainWindow;
        return null;
    }
}
