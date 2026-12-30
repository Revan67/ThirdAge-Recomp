using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;

namespace ThirdAge.Launcher;

// Launcher diagnostics are best-effort. Playback must work even on a full disk.
// Raw game logs stay local. Only redacted, size-limited text goes into the ZIP.
public sealed class DiagnosticLog
{
    const int KiB = 1024, MiB = 1024 * KiB;
    const int LauncherLimit = 256 * KiB, KernelLimit = 512 * KiB, NativeLimit = 8 * MiB;
    const int ArchiveLimit = 24 * MiB, RetainedSessions = 5;
    static readonly Encoding Utf8 = new UTF8Encoding(false);
    static readonly Regex Owned = new(@"^(launcher|game|kernel)-[0-9]{8}-[0-9]{9}-[0-9a-f]{12}\.log\z",
        RegexOptions.CultureInvariant);
    static readonly Regex PrivateText = Filter(
        @"[A-Z]:[\\/]|[\\/]{2}|(?:^|[\s'""=(])[/\\][A-Z0-9._-]|(?:^|[\s'""=(])(?:[A-Z_.-][\w.-]*[\\/])+[^\s]*" +
        @"|\b(?:username|hostname|computername|userprofile|authorization|cookie|password|passwd|bearer|secret|(?:access[_-]?)?token|api[_-]?key)\b\s*[:= ]" +
        @"|(?<!\S)\S+@\S+\.\S+|\b(?:https?|file)://|\b(?:\d{1,3}\.){3}\d{1,3}\b|(?<![^\s\\/])[^\s\\/]+\.(?:iso|xiso|img|sav|dmp)\b");
    static readonly Regex Excluded = Filter(
        @"(?:guest|xbox|native)\s+(?:stack|regs?|registers?|code|bytes|memory dump)\b|\[\s*(?:esp|rsp)(?:\s*[\+\-\]])" +
        @"|\b(?:hexdump|stack dump|opcode bytes|instruction bytes|memory dump|raw bytes|stack words)\b" +
        @"|^\s*(?:0x)?[0-9a-f]{6,16}\s*[:|]\s*(?:0x)?[0-9a-f]{2}");
    static readonly Regex ByteSequence = Filter(
        @"(?<![a-z0-9])(?:(?:0x)?[0-9a-f]{2}[\s,;-]+){3}(?:0x)?[0-9a-f]{2}\b" +
        @"|(?<![a-z0-9])(?:(?:0x)?[0-9a-f]{8,16}[\s,;]+){3}(?:0x)?[0-9a-f]{8,16}\b" +
        @"|(?<![a-z0-9])(?:0x)?[0-9a-f]{24,}\b");
    static Regex Filter(string expression) => new(expression,
        RegexOptions.IgnoreCase | RegexOptions.CultureInvariant | RegexOptions.Compiled,
        TimeSpan.FromMilliseconds(200));

    static string Id() => DateTime.UtcNow.ToString("yyyyMMdd-HHmmssfff", CultureInfo.InvariantCulture)
        + "-" + Guid.NewGuid().ToString("N")[..12];
    [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
    struct DisplayDevice {
        public uint Size;
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=32)] public string Name;
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=128)] public string Model;
        public uint Flags;
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=128)] public string DeviceId;
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=128)] public string DeviceKey;
    }
    [DllImport("user32.dll", CharSet=CharSet.Unicode, EntryPoint="EnumDisplayDevicesW", ExactSpelling=true)]
    static extern bool DisplayAt(string? device, uint index, ref DisplayDevice display, uint flags);
    static string DisplayModel()
    {
        try {
            for (uint i=0; i<32; i++) {
                var device=new DisplayDevice {Size=(uint)Marshal.SizeOf<DisplayDevice>()};
                if(!DisplayAt(null,i,ref device,0)) break;
                // Only the public model label. Omit adapter IDs and registry paths.
                if ((device.Flags & 4)!=0 && device.Model!=null && device.Model.All(c=>char.IsLetterOrDigit(c) || " ()-+.,/".Contains(c)))
                    return device.Model;
            }
        } catch (Exception) { }
        return "unknown";
    }
    static readonly Lazy<string> PrimaryDisplay=new(DisplayModel);
    static string Context() =>
        $"ThirdAgeLauncher {typeof(DiagnosticLog).Assembly.GetName().Version?.ToString(3)}\n" +
        $"{RuntimeInformation.OSDescription} ({RuntimeInformation.OSArchitecture})\n" +
        $"Runtime {RuntimeInformation.FrameworkDescription} ({RuntimeInformation.ProcessArchitecture})\n" +
        $"Logical processors {Environment.ProcessorCount}\nPrimary display adapter {PrimaryDisplay.Value}";
    readonly object gate = new();
    readonly string launcher = "", kernel = "";
    readonly string[] identifiers = [];
    string? running;
    (long length, DateTime written)? prior;
    public string DirectoryPath { get; } = "";

    public DiagnosticLog(string root)
    {
        try {
            var folder = Path.GetFullPath(root);
            DirectoryPath = Path.Combine(folder, "logs");
            kernel = Path.Combine(folder, "xbox_kernel.log");
            launcher = Path.Combine(DirectoryPath, "launcher-" + Id() + ".log");
            identifiers = new[]{ Environment.UserName, Environment.MachineName }
                .Where(s => !string.IsNullOrWhiteSpace(s) && s.Length >= 3).ToArray();
            EnsureFolder();
            Write("Launcher started. " + Context().Replace('\n', ' '));
            Prune("launcher");
        } catch (Exception) { /* An unavailable log location must not block startup. */ }
    }

    void EnsureFolder()
    {
        if (DirectoryPath.Length == 0 || launcher.Length == 0) throw new IOException();
        Directory.CreateDirectory(DirectoryPath);
        if ((File.GetAttributes(DirectoryPath) & FileAttributes.ReparsePoint) != 0)
            throw new IOException("Choose a regular logs folder.");
    }

    static bool Plain(string path)
    {
        try { return (File.GetAttributes(path) & (FileAttributes.Directory | FileAttributes.ReparsePoint)) == 0; }
        catch (Exception) { return false; }
    }

    // Never follow subdirectories or treat a tester's unrelated files as ours.
    string[] Recent(string kind) => Directory.EnumerateFiles(DirectoryPath, kind + "-*.log")
        .Where(f => Owned.IsMatch(Path.GetFileName(f)) && Plain(f))
        .OrderByDescending(f => f, StringComparer.Ordinal).ToArray();

    void Prune(string kind)
    {
        foreach (var file in Recent(kind).Skip(RetainedSessions)) {
            try {
                if (kind == "game" && Plain(file + ".prev")) File.Delete(file + ".prev");
                File.Delete(file);
            } catch (Exception) { }
        }
    }

    string? Sanitize(string line)
    {
        if (line.Length > 4096 || line.Any(c => char.IsControl(c) && c != '\t')) return null;
        try {
            // Keep useful scene markers without exporting paths from the dump.
            if (line.Contains(@"\Device\CdRom0\Data\Movies\e1c1f\e1c1f01.vid",StringComparison.OrdinalIgnoreCase))
                return "[scene] New Game opening movie";
            if (line.Contains(@"\Device\CdRom0\Data\Game\e01c\e01c01.scx",StringComparison.OrdinalIgnoreCase))
                return "[scene] New Game opening scene load";
            if (line.Contains(@"\Device\CdRom0\Data\Movies\logo\logo.vid",StringComparison.OrdinalIgnoreCase))
                return "[scene] Startup logos";
            if (Excluded.IsMatch(line)) return null;
            var path = PrivateText.Match(line);
            if (path.Success) line = line[..path.Index] + " [private]";
            var bytes = ByteSequence.Match(line);
            if (bytes.Success) line = line[..bytes.Index] + "[bytes omitted]";
            foreach (string value in identifiers)
                line = line.Replace(value, "[private]", StringComparison.OrdinalIgnoreCase);
            return line;
        } catch (RegexMatchTimeoutException) { return null; }
    }

    public void Write(string message)
    {
        lock (gate) {
            try {
                EnsureFolder();
                var safe = Sanitize(message.Replace('\r',' ').Replace('\n',' '));
                if (string.IsNullOrWhiteSpace(safe)) return;
                var data = Utf8.GetBytes($"{DateTime.UtcNow:O} {safe}\n");
                if (Plain(launcher)) {
                    if (new FileInfo(launcher).Length + data.Length > LauncherLimit) {
                        byte[] tail = CleanTail(launcher, LauncherLimit / 2);
                        File.WriteAllBytes(launcher, tail);
                    }
                    using var append = new FileStream(launcher, FileMode.Append, FileAccess.Write, FileShare.Read);
                    append.Write(data);
                } else {
                    using var create = new FileStream(launcher, FileMode.CreateNew, FileAccess.Write, FileShare.Read);
                    create.Write(data);
                }
            } catch (Exception) { }
        }
    }

    (long, DateTime)? KernelStamp()
    {
        if (!Plain(kernel)) return null;
        var info = new FileInfo(kernel);
        return (info.Length, info.LastWriteTimeUtc);
    }

    public string BeginGame()
    {
        lock (gate) {
            try {
                EnsureFolder();
                string id = Id();
                string path = Path.Combine(DirectoryPath, "game-" + id + ".log");
                if (Path.Exists(path)) return "";
                running = path;
                prior = KernelStamp();
                Write($"Game starting. Session {id}. Launcher {typeof(DiagnosticLog).Assembly.GetName().Version?.ToString(3)}.");
                Prune("game");
                return path;
            } catch (Exception) { Write("Game log unavailable."); return ""; }
        }
    }

    public void EndGame(string path, int exitCode)
    {
        lock (gate) {
            try {
                bool tracked = running != null && path == running;
                string id = tracked ? Path.GetFileNameWithoutExtension(path)[5..] : "untracked";
                Write($"Game ended. Session {id}. Exit code 0x{exitCode:X8}.");
                if (!tracked) return;
                running = null;
                EnsureFolder();
                Prune("game");
                var current = KernelStamp();
                if (current == null || current == prior) return;
                var snapshot = CleanTail(kernel, KernelLimit);
                using (var file = new FileStream(Path.Combine(DirectoryPath,"kernel-" + id + ".log"),
                                                FileMode.CreateNew, FileAccess.Write, FileShare.Read))
                    file.Write(snapshot);
                Prune("kernel");
            } catch (Exception) { Write("Kernel snapshot unavailable."); }
        }
    }

    byte[] CleanTail(string path, int limit)
    {
        if (limit <= 0 || !Plain(path)) return [];
        using var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
        long length = file.Length;
        int count = (int)Math.Min(length, limit);
        if (count == 0) return [];
        file.Position = length - count;
        byte[] data = new byte[count];
        file.ReadExactly(data);
        using var lines = new StringReader(Utf8.GetString(data));
        if (length > count) lines.ReadLine(); // Drop partial paths at a truncated boundary.
        var safe = new StringBuilder(count);
        while (lines.ReadLine() is string line) {
            if (Sanitize(line) is string text) safe.Append(text).Append('\n');
        }
        var result = Utf8.GetBytes(safe.ToString());
        if (result.Length <= limit) return result;
        int start = Array.IndexOf(result, (byte)'\n', result.Length-limit);
        return start < 0 ? [] : result[(start+1)..];
    }

    public string Export()
    {
        lock (gate) {
            string? created = null;
            try {
                EnsureFolder();
                Write("Creating local diagnostic archive.");
                string path = Path.Combine(DirectoryPath, "ThirdAge-diagnostics-" + Id() + ".zip");
                using var output = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None);
                created = path;
                using var zip = new ZipArchive(output, ZipArchiveMode.Create);
                int remaining = ArchiveLimit - 64*KiB;
                void Add(string name, byte[] bytes) {
                    if (bytes.Length == 0) return;
                    using var entry = zip.CreateEntry(name, CompressionLevel.Fastest).Open();
                    entry.Write(bytes);
                    remaining -= bytes.Length;
                }
                void Include(string source, int cap, string? name = null) {
                    if (remaining <= 0 || !Plain(source)) return;
                    byte[] data;
                    try { data = CleanTail(source, Math.Min(cap, remaining)); }
                    catch (IOException) { return; } // The file may have rotated.
                    catch (UnauthorizedAccessException) { return; }
                    Add(name ?? Path.GetFileName(source), data);
                }
                Add("summary.txt", Utf8.GetBytes($"{Context()}\nExported UTC {DateTime.UtcNow:O}\n" +
                    "Includes recent filtered log tails only. Review before sharing. Nothing is uploaded automatically.\n"));
                foreach (string log in Recent("launcher").Take(3)) Include(log, LauncherLimit);
                var kernels = Recent("kernel");
                foreach (string log in kernels.Take(3)) Include(log, KernelLimit);
                if (kernels.Length == 0) Include(kernel, KernelLimit, "kernel-latest.log");
                foreach (string log in Recent("game").Take(3)) {
                    Include(log, NativeLimit);
                    Include(log + ".prev", NativeLimit, Path.GetFileNameWithoutExtension(log) + "-previous.log");
                }
                return path;
            } catch (Exception) {
                if (created != null) try { File.Delete(created); } catch (Exception) { }
                throw new IOException("Could not create the diagnostics ZIP. Check free space and write access to the logs folder.");
            }
        }
    }
}
