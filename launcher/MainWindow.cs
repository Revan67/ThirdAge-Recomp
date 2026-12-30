using Microsoft.Win32;
using System.Diagnostics;
using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Media;

namespace ThirdAge.Launcher;
public record Configuration(bool Mute = true, bool Edges = true, string DisplayMode = "windowed");

public partial class MainWindow : Window
{
    readonly string root;
    readonly DiagnosticLog diagnostics;
    static DiagnosticLog? applicationLog;
    bool exporting;
    string? lastStep;

    string Preferences => Path.Combine(root, "settings.json");
    string Saves => Path.Combine(root, "saves");
    CancellationTokenSource? job;
    string? next;
    bool inGame, installed, exiting, busy, loadingOptions;
    const string Idle = "Direct3D 12   ·   XInput   ·   Combined";

    [STAThread]
    public static void Main(string[] args)
    {
        try
        {
            if (args.Length > 0 && args[0] == "--apply-update") { ReleaseUpdater.ApplyPending(args); return; }
            using var mutex = new Mutex(true, @"Local\ThirdAgeLauncher_v1", out var primary);
            if (!primary) { MessageBox.Show("The launcher is already open.", "The Third Age"); return; }
            applicationLog=new DiagnosticLog(AppContext.BaseDirectory);
            AppDomain.CurrentDomain.UnhandledException += (_,e) => {
                if (e.ExceptionObject is Exception failure) RecordFailure(applicationLog,failure);
            };
            var app = new Application();
            app.Exit += (_,e) => applicationLog.Write($"Launcher closed. Code {e.ApplicationExitCode}.");
            RenderOptions.ProcessRenderMode=System.Windows.Interop.RenderMode.SoftwareOnly;
            app.Run(new MainWindow());
        }
        catch(Exception ex) { RecordFailure(applicationLog,ex); MessageBox.Show(ex.Message, "The Third Age", MessageBoxButton.OK, MessageBoxImage.Error); Environment.ExitCode=1; }
    }

    static void RecordFailure(DiagnosticLog? log, Exception ex)
    {
        log?.Write($"{ex.GetType().Name} 0x{ex.HResult:X8}");
        foreach (var line in ex.Message.Split('\n').Take(12)) log?.Write(line.Trim());
    }

    public MainWindow() : this(AppContext.BaseDirectory, applicationLog) {}
    internal MainWindow(string dir, DiagnosticLog? log=null)
    {
        root = Path.TrimEndingDirectorySeparator(Path.GetFullPath(dir));
        diagnostics=log ?? new DiagnosticLog(root);
        InitializeComponent();
#if LOCAL_ARTWORK
        // Both overrides are embedded at compile time. No loose files are loaded.
        static ImageSource Artwork(string name) => new System.Windows.Media.Imaging.BitmapImage(
            new Uri($"pack://application:,,,/Artwork/{name}.png", UriKind.Absolute));
        Backdrop.Child = null;
        Backdrop.Background = new ImageBrush(Artwork("Eregion")) {
            Stretch = Stretch.UniformToFill, AlignmentX = AlignmentX.Right, AlignmentY = AlignmentY.Top
        };
        var title = new System.Windows.Controls.Image { Source = Artwork("Title"), Stretch = Stretch.Uniform };
        RenderOptions.SetBitmapScalingMode(title, BitmapScalingMode.HighQuality);
        System.Windows.Automation.AutomationProperties.SetName(title, "The Lord of the Rings · The Third Age");
        Heading.Child = title;
#endif
        // Limit cropping so that the faces and the title stay apart on tall windows.
        Scene.SizeChanged += (_,e) => {
            ArtworkFrame.MaxHeight = e.NewSize.Width * .54;
            ArtworkFrame.MaxWidth = e.NewSize.Height * 2.65;
        };
        Closing += (_,e) => {
            if (exporting) { e.Cancel=true; return; }
            if (exiting || job == null) return;
            e.Cancel=true;
            if (inGame) ShowStatus("Close the game to finish this session.");
            else Cancel();
        };
        var conf = new Configuration();
        ShowStatus(Idle);
        try {
            if (File.Exists(Preferences)) conf = JsonSerializer.Deserialize<Configuration>(File.ReadAllBytes(Preferences)) ?? new();
        }
        catch (Exception) { ShowStatus("Could not read settings. Using defaults for this session."); }
        ApplyOptions(conf);
        RefreshState();
        diagnostics.Write($"Release {VersionLabel.Text}. Imported={installed}, prepared={LocalBuild.IsReady(root)}.");
        LogOptions();
    }

    static string ValidMode(string? mode) => mode is "borderless" or "fullscreen" ? mode : "windowed";
    internal string DisplayMode => Fullscreen.IsChecked==true ? "fullscreen" :
        Borderless.IsChecked==true ? "borderless" : "windowed";

    void ApplyOptions(Configuration conf)
    {
        loadingOptions=true;
        try
        {
            Mute.IsChecked=conf.Mute;
            Edges.IsChecked=conf.Edges;
            var choice=ValidMode(conf.DisplayMode) switch {
                "fullscreen" => Fullscreen,
                "borderless" => Borderless,
                _ => Windowed
            };
            choice.IsChecked=true;
        }
        finally { loadingOptions=false; }
    }

    void DisplayChanged(object sender, RoutedEventArgs e)
    {
        DisplayHint.Text=DisplayMode switch {
            "fullscreen" => "Requests 1080p fullscreen. Uses borderless if your display doesn’t support it.",
            "borderless" => "Fills your screen at the current desktop resolution.",
            _ => "Fits the game window to the available space on your desktop."
        };
        if (!loadingOptions) SaveOptions(sender,e);
    }

    void LogOptions() => diagnostics.Write($"D3D12 Combined, display={DisplayMode}, 1080p, audioMuted={Mute.IsChecked==true}, edgeRule={Edges.IsChecked==true}.");

    void ShowStatus(string text)
    {
        Status.Text=text.Split('\n')[0].Trim();
        Status.ToolTip=text;
        string step=Status.Text.Split(" · ")[0];
        if (lastStep!=step && text!=Idle) diagnostics.Write(Status.Text);
        lastStep=step;
    }
    void RefreshState()
    {
        installed=DiscImporter.IsReady(root);
        bool prepared=installed && LocalBuild.IsReady(root);
        var tag=File.Exists(Path.Combine(root, "thirdage-release.json")) ? ReleaseUpdater.InstalledTag(root) : "v0.0.0";
        VersionLabel.Text=tag is "v0.0.0" or "0.0.0" ? "LOCAL TEST" : tag;
        Primary.Content=installed ? "_Play" : "_Add ISO";
        Folder.Visibility=installed ? Visibility.Collapsed : Visibility.Visible;
        Intro.Text=prepared ? "Your game is ready. Connect a controller and return to your adventure." :
            installed ? "Your Xbox copy is verified.\nPress Play to prepare and launch the game." :
            "Choose your Xbox ISO or extracted game folder.\nEverything else is included.";
        Note.Text=prepared ? (Mute.IsChecked==true ? "Audio muted   ·   Change in Settings" : "Audio on   ·   Change in Settings") :
            installed ? "First setup takes a few minutes and runs offline." :
            "North American Xbox release  ·  Version 8\nYour original files stay where they are.";
        if (!prepared && (!File.Exists(Path.Combine(root, "thirdage-release.json")) ||
                          !File.Exists(Path.Combine(root, "portable", "compile.py"))))
        {
            Intro.Text = "The offline build tools are missing.\nPlay requires the complete portable package.";
            Note.Text = "Extract the full playtest ZIP to a new folder.\nKeep the launcher and its files together.";
        }
        UpdateButton.Content=next==null ? "Check for updates" : "Install "+next;
    }
    void SetBusy(bool on)
    {
        busy=on;
        ExportButton.IsEnabled=CrashExport.IsEnabled=!on;
        Primary.IsEnabled=Folder.IsEnabled=SettingsButton.IsEnabled=!on;
        BusyBar.Visibility=on&&!inGame ? Visibility.Visible : Visibility.Collapsed;
        BusyBar.IsIndeterminate=on&&!inGame;
        UpdateButton.IsEnabled=!inGame;
        if (on) UpdateButton.Content=inGame ? "Playing" : "Cancel";
    }
    async Task Perform(Func<IProgress<string>,CancellationToken,Task> work)
    {
        if (busy) return;
        using var op=new CancellationTokenSource();
        job=op;
        SetBusy(true);
        try
        {
            var progress=new Progress<string>(msg => {if (job==op && !inGame && !op.IsCancellationRequested) ShowStatus(msg);});
            await work(progress,op.Token);
        }
        catch(OperationCanceledException) { ShowStatus("Cancelled. Your original game files are unchanged."); }
        catch(Exception ex)
        {
            RecordFailure(diagnostics, ex);
            ShowStatus("Action failed. Your original game files are unchanged.");
            MessageBox.Show(this,ex.Message,"The Third Age",MessageBoxButton.OK,MessageBoxImage.Warning);
        }
        finally
        {
            job=null; inGame=false;
            if (!exiting) { SetBusy(false); RefreshState(); }
        }
    }
    void Cancel()
    {
        if (inGame || job==null) return;
        job.Cancel(); ShowStatus("Cancelling…"); UpdateButton.IsEnabled=false;
    }
    async Task Import(string source)
    {
        await Perform(async (progress,token)=>{
            diagnostics.Write(Directory.Exists(source) ? "Folder import requested." : "ISO import requested.");
            await DiscImporter.ImportAsync(root,source,progress,token);
            ShowStatus("Game verified. Select Play to continue.");
        });
    }
    async void ImportFolder(object sender,RoutedEventArgs e)
    {
        var picker=new OpenFolderDialog{Title="Select the folder containing default.xbe and data"};
        if (picker.ShowDialog(this)==true) await Import(picker.FolderName);
    }
    async void PrimaryClick(object sender,RoutedEventArgs e)
    {
        if (busy) return;
        if (!installed)
        {
            var picker=new OpenFileDialog{Title="Choose your Xbox disc image",Filter="Xbox disc image|*.iso;*.xiso"};
            if (picker.ShowDialog(this)==true) await Import(picker.FileName);
            return;
        }
        await Perform(async (progress,token)=>{
            diagnostics.Write("Play requested.");
            CrashExport.Visibility=Visibility.Collapsed;
            LogOptions();
            if (!DiscImporter.IsReady(root)) throw new InvalidDataException("Check your extracted disc files.");
            if (!LocalBuild.IsReady(root))
                await LocalBuild.BuildAsync(root,progress,token);
            token.ThrowIfCancellationRequested();
            Directory.CreateDirectory(Saves);
            if ((File.GetAttributes(Saves)&FileAttributes.ReparsePoint)!=0) throw new IOException("Choose an installation with a regular saves folder.");
            string logPath=diagnostics.BeginGame();
            var info=StartInfo(root, Mute.IsChecked==true, Edges.IsChecked==true, DisplayMode, logPath);
            try {
                using var binary=File.OpenRead(info.FileName);
                diagnostics.Write("Game build ID "+Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(binary))[..16]);
            } catch (IOException) { diagnostics.Write("Game build ID unavailable."); }
            using var game=Process.Start(info)
                ?? throw new IOException("Could not start the game.");
            diagnostics.Write($"Started game process {game.Id}.");
            inGame=true; SetBusy(true);
            ShowStatus("Game running. Exit the game before updating.");
            WindowState=WindowState.Minimized;
            await game.WaitForExitAsync();
            diagnostics.EndGame(logPath, game.ExitCode);
            WindowState=WindowState.Normal;
            if (game.ExitCode!=0) CrashExport.Visibility=Visibility.Visible;
            ShowStatus(game.ExitCode==0 ? Idle : $"Game exited with code 0x{game.ExitCode:X8}. Export diagnostics for a report.");
        });
    }
    internal static ProcessStartInfo StartInfo(string root, bool mute, bool edge, string? displayMode="windowed", string? logPath=null)
    {
        var info=new ProcessStartInfo(LocalBuild.ExePath(root)) { WorkingDirectory=root, UseShellExecute=false };
        foreach (var key in new[]{"THIRDAGE_GAME_LOG","RECOMP_USB","THIRDAGE_SOFTWARE_RENDERER",
            "TA_UNCACHED_OPTIONS","TA_SCREEN_OFF","TA_DOWNSAMPLE_OFF","TA_DXT5_OFF","THIRDAGE_GP_SERVICE",
            "RECOMP_AUDIO_MUTE","RECOMP_NV2A_PROJECTIVE_EDGE_RULE","RECOMP_NV2A_COLOR_MASK"})
            info.Environment.Remove(key);
        info.Environment["THIRDAGE_SAVE_DIR"]=Path.Combine(root,"saves");
        info.Environment["THIRDAGE_DISPLAY_MODE"]=ValidMode(displayMode);
        if (!string.IsNullOrEmpty(logPath)) info.Environment["THIRDAGE_GAME_LOG"]=logPath;
        if (mute) info.Environment["RECOMP_AUDIO_MUTE"]="1";
        if (edge) info.Environment["RECOMP_NV2A_PROJECTIVE_EDGE_RULE"]="1";
        return info;
    }
    async void UpdateClick(object sender,RoutedEventArgs e)
    {
        if (busy) { Cancel();return; }
        await Perform(async (progress,token)=>{
            if (next==null)
            {
                ShowStatus("Checking GitHub Releases…");
                next=await ReleaseUpdater.CheckAsync(root,token);
                ShowStatus(next==null ? "No newer stable release is available." : $"Release {next} is ready to install.");
                return;
            }
            var tag=next;next=null;
            ShowStatus($"Downloading {tag}…");
            await ReleaseUpdater.InstallAsync(root,tag,progress,token);
            exiting=true;
            Close();
        });
    }
    void ToggleSettings(object sender,RoutedEventArgs e)
    {
        bool show=Options.Visibility!=Visibility.Visible;
        Options.Visibility=show ? Visibility.Visible : Visibility.Collapsed;
        Home.Visibility=show ? Visibility.Collapsed : Visibility.Visible;
        SettingsButton.Content=show ? "Back to _game" : "_Settings";
        Primary.IsDefault=!show;
    }
    void SaveOptions(object sender,RoutedEventArgs e)
    {
        try {
            var bytes=JsonSerializer.SerializeToUtf8Bytes(new Configuration(Mute.IsChecked==true,Edges.IsChecked==true,DisplayMode));
            var tmp=Preferences+"."+Guid.NewGuid().ToString("N");
            File.WriteAllBytes(tmp,bytes);
            File.Move(tmp,Preferences,true);
            LogOptions();
            ShowStatus("Settings saved for your next launch.");
            RefreshState();
        } catch(Exception ex) { ShowStatus("Could not save settings. "+ex.Message); }
    }
    void ResetOptions(object sender,RoutedEventArgs e)
    {
        ApplyOptions(new Configuration());
        SaveOptions(sender,e);
    }
    async void ExportDiagnostics(object sender, RoutedEventArgs e)
    {
        if (busy || exporting) return;
        exporting=true;
        SetBusy(true);
        Options.IsEnabled=UpdateButton.IsEnabled=false;
        UpdateButton.Content="Exporting…";
        ShowStatus("Preparing a filtered diagnostics ZIP…");
        try {
            string zip=await Task.Run(diagnostics.Export);
            ShowStatus("Diagnostics ZIP saved in the logs folder.");
            if (MessageBox.Show(this,
                $"Created {Path.GetFileName(zip)} in the logs folder.\n\nReview the filtered logs before sharing. Include what you were doing and when the problem happened. Nothing was uploaded.\n\nOpen the folder now?",
                "Diagnostics ready",MessageBoxButton.YesNo,MessageBoxImage.Information)==MessageBoxResult.Yes)
                Process.Start(new ProcessStartInfo(diagnostics.DirectoryPath){ UseShellExecute=true })?.Dispose();
        } catch(Exception ex) {
            RecordFailure(diagnostics,ex);
            ShowStatus("Could not finish the diagnostics export. Check the logs folder and available space.");
        } finally {
            exporting=false;
            Options.IsEnabled=true;
            SetBusy(false);
            RefreshState();
        }
    }
    void OpenSaves(object sender,RoutedEventArgs e)
    {
        try { Directory.CreateDirectory(Saves); Process.Start(new ProcessStartInfo(Saves) { UseShellExecute=true })?.Dispose(); }
        catch(Exception ex) { ShowStatus(ex.Message); }
    }
    void MinimizeWindow(object sender,RoutedEventArgs e) => WindowState=WindowState.Minimized;
    void ExitWindow(object sender,RoutedEventArgs e) => Close();
}
