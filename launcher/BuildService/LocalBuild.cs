using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace ThirdAge.Launcher;

public static class LocalBuild
{
    private const string Pin = "d6c032e16a0f247ff19e1171ed959229370400f5";
    private const string Xbe = "dump/game_files/default.xbe";
    private const string Manifest = "thirdage-release.json";
    private const string Game = "third_age_recomp.exe";
    private const string Output = "build/combat-candidate/cmake/Release";

    private static string Cache(string root) => Path.Combine(Path.GetFullPath(root), "build", "launcher");
    private static string Pointer(string root) => Path.Combine(Cache(root), "current.txt");

    public static string ExePath(string root)
    {
        string pointer = Pointer(root);
        string? directory = File.Exists(pointer) ? File.ReadLines(pointer).FirstOrDefault() : null;
        if (!Guid.TryParseExact(directory, "N", out var id))
            return Path.Combine(Cache(root), "pending", Game);
        return Path.Combine(Cache(root), id.ToString("N"), Game);
    }

    public static bool IsReady(string root)
    {
        try
        {
            if (!File.Exists(Pointer(root))) return false;
            string[] state = File.ReadAllLines(Pointer(root));
            if (state.Length != 3 || !Guid.TryParseExact(state[0], "N", out var id)) return false;
            string exe = Path.Combine(Cache(root), id.ToString("N"), Game);
            return File.Exists(exe) && state[1] == Fingerprint(root) && state[2] == Digest(exe);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException or InvalidDataException)
        {
            return false;
        }
    }

    private static string Digest(string file)
    {
        if ((File.GetAttributes(file) & FileAttributes.ReparsePoint) != 0)
            throw new InvalidDataException("Build inputs cannot be links. Check " + Path.GetFileName(file));
        using var stream = File.OpenRead(file);
        return Convert.ToHexString(SHA256.HashData(stream));
    }

    // Never recurse into generated src/recomp, game assets, or a developer checkout.
    private static IEnumerable<string> Inputs(string root)
    {
        yield return "CMakeLists.txt";
        yield return "config/seed_functions.json";
        foreach (var dir in new[] { "scripts", "src", "src/d3d12", "tests" })
        {
            string path = Path.Combine(root, dir);
            if (!Directory.Exists(path)) throw new InvalidDataException("The installation needs the " + dir + " folder.");
            if ((File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0)
                throw new InvalidDataException("Build source folders cannot be links.");
            foreach (string file in Directory.EnumerateFiles(path).Order(StringComparer.Ordinal))
            {
                bool include = dir switch {
                    "scripts" => Path.GetExtension(file) is ".py" or ".ps1" or ".patch",
                    "tests" => file.EndsWith(".c", StringComparison.Ordinal),
                    _ => Path.GetExtension(file) is ".c" or ".cpp" or ".h" or ".hpp" or ".inc"
                };
                if (include) yield return dir + "/" + Path.GetFileName(file);
            }
        }
        yield return Xbe;
    }

    internal static string Fingerprint(string root, string? copyTo = null)
    {
        string manifest = Path.Combine(root, Manifest);
        var data = File.Exists(manifest) ? File.ReadAllBytes(manifest) : null;
        using var document = data == null ? null : JsonDocument.Parse(data);
        JsonElement entries = default;
        if (document != null && (document.RootElement.ValueKind != JsonValueKind.Object ||
            !document.RootElement.TryGetProperty("files", out entries) || entries.ValueKind != JsonValueKind.Object))
            throw new InvalidDataException("The release manifest has no file list.");
        using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        hash.AppendData(Encoding.UTF8.GetBytes("Portable-Combined-v2\n" + Pin + "\n"));
        if (data != null) hash.AppendData(SHA256.HashData(data));
        foreach (string name in Inputs(root))
        {
            string path = Path.Combine(root, name);
            if (copyTo != null)
            {
                string target = Path.Combine(copyTo, name);
                Directory.CreateDirectory(Path.GetDirectoryName(target)!);
                File.Copy(path, target);
                path = target;
            }
            string digest = Digest(path);
            if (document != null && name != Xbe &&
                (!entries.TryGetProperty(name, out var entry) || entry.ValueKind != JsonValueKind.String ||
                 !digest.Equals(entry.GetString(), StringComparison.OrdinalIgnoreCase)))
                throw new InvalidDataException($"The file {name} differs from this release. Restore it before building.");
            hash.AppendData(Encoding.UTF8.GetBytes(name + "\0" + digest + "\n"));
        }
        if (copyTo != null && document != null) StagePortable(root, copyTo, entries);
        return Convert.ToHexString(hash.GetHashAndReset());
    }

    public static Task BuildAsync(string root, IProgress<string> progress, CancellationToken token) =>
        Task.Run(() => StageAsync(Path.GetFullPath(root), progress, token, CompileAsync), token);

    internal static async Task StageAsync(string root, IProgress<string> progress, CancellationToken token,
        Func<string, string, IProgress<string>, CancellationToken, Task> compile)
    {
        token.ThrowIfCancellationRequested();
        if (IsReady(root)) { progress.Report("Local build is ready."); return; }
        if (!File.Exists(Path.Combine(root, Xbe))) throw new FileNotFoundException("Add your disc image first.");
        if (!File.Exists(Path.Combine(root, "scripts", "build.ps1")))
            throw new FileNotFoundException("Extract the complete launcher ZIP before pressing Play.");
        string cache = Cache(root);
        foreach (string part in new[] { Path.Combine(root, "build"), cache })
        {
            Directory.CreateDirectory(part);
            if ((File.GetAttributes(part) & FileAttributes.ReparsePoint) != 0)
                throw new InvalidDataException("Choose an installation with a regular build folder.");
        }
        using var buildLock = File.Open(Path.Combine(cache, "build.lock"), FileMode.OpenOrCreate, FileAccess.Write, FileShare.None);
        string id = Guid.NewGuid().ToString("N");
        string work = Path.Combine(cache, "tmp-" + id[..12]);
        if (Directory.Exists(work)) throw new IOException("A temporary build folder already exists. Retry setup.");
        Directory.CreateDirectory(work);
        try
        {
            progress.Report("Verifying the offline tools…");
            string fingerprint = Fingerprint(root, work);
            await compile(root, work, progress, token).ConfigureAwait(false);
            token.ThrowIfCancellationRequested();
            string source = Path.Combine(work, Output, Game);
            if (!File.Exists(source) || new FileInfo(source).Length == 0)
                throw new InvalidDataException("The build completed without a game executable.");
            if (fingerprint != Fingerprint(root)) throw new IOException("Installation changed during the build. Please retry.");

            // main.c searches up to four parents. Keep the promoted executable
            // away from the XBE-only scratch tree and start it with root as cwd.
            string final = Path.Combine(cache, id);
            Directory.CreateDirectory(final);
            string digest = Digest(source);
            File.Move(source, Path.Combine(final, Game));
            string pending = Path.Combine(work, "current.txt");
            File.WriteAllLines(pending, [id, fingerprint, digest]);
            token.ThrowIfCancellationRequested();
            File.Move(pending, Pointer(root), true);
            progress.Report("Local build is ready.");
        }
        finally
        {
            try
            {
                // Only this call's fresh workspace is disposable. Ignore junctions
                // when clearing read-only scratch files before removal.
                if (!Path.GetFullPath(work).Equals(Path.Combine(cache, "tmp-" + id[..12]), StringComparison.OrdinalIgnoreCase)
                    || (File.GetAttributes(work) & FileAttributes.ReparsePoint) != 0)
                    throw new IOException("Build path changed.");
                foreach (var f in new DirectoryInfo(work).EnumerateFiles("*", new EnumerationOptions {
                    RecurseSubdirectories = true, AttributesToSkip = FileAttributes.ReparsePoint }))
                    if (f.IsReadOnly) f.IsReadOnly = false;
                Directory.Delete(work, recursive: true);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                progress.Report("Temporary build files remain in " + work);
            }
        }
    }

    // All generator/compiler files come from the installed release. Stage only
    // manifest entries into the private work tree, never a user-selected tools path.
    static void StagePortable(string root, string work, JsonElement files)
    {
        var staged = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var entry in files.EnumerateObject())
        {
            var name = entry.Name;
            if (!name.StartsWith("portable/", StringComparison.Ordinal)) continue;
            string source=root;
            foreach (var part in name.Split('/'))
            {
                if (part is "" or "." or ".." || part.EndsWith('.') || part.Trim() != part ||
                    part.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0 || part.Contains('\\'))
                    throw new InvalidDataException("Invalid path in the tool manifest.");
                source=Path.Combine(source, part);
                if ((File.GetAttributes(source) & FileAttributes.ReparsePoint) != 0)
                    throw new InvalidDataException("Bundled tools cannot be links.");
            }
            if (!staged.Add(name)) throw new InvalidDataException("Repeated tool in the release.");
            var target = Path.Combine(work, name);
            Directory.CreateDirectory(Path.GetDirectoryName(target)!);
            File.Copy(source, target);
            if (!Digest(target).Equals(entry.Value.GetString(), StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException($"Restore the complete launcher ZIP. File changed: {name}");
        }
    }

    static async Task CompileAsync(string root, string work, IProgress<string> progress, CancellationToken token)
    {
        foreach (string path in new[] { "py/python.exe", "cc/bin/clang-22.exe", "cc/bin/ld.lld.exe",
            "host/libxbox_kernel.a", "generate.py", "compile.py" })
            if (!File.Exists(Path.Combine(work, "portable", path)))
                throw new InvalidDataException("Extract the complete offline launcher ZIP to a new folder. Its build tools are missing.");
        progress.Report("Preparing your game offline…");
        await RunAsync(Path.Combine(work, "portable/py/python.exe"), work, progress, token,
            "-I", "-B", "-X", "utf8", Path.Combine(work, "portable/compile.py"), "--root", work);
    }

    internal static async Task<string> RunAsync(string program, string cwd, IProgress<string> progress,
        CancellationToken token, params string[] args)
    {
        token.ThrowIfCancellationRequested();
        var start = new ProcessStartInfo(program) {
            UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = cwd,
            RedirectStandardOutput = true, RedirectStandardError = true
        };
        foreach (string arg in args) start.ArgumentList.Add(arg);
        var sys = Environment.GetFolderPath(Environment.SpecialFolder.System);
        var win = Environment.GetFolderPath(Environment.SpecialFolder.Windows);
        start.Environment.Clear();
        start.Environment["SystemRoot"] = win;
        start.Environment["WINDIR"] = win;
        start.Environment["PATH"] = sys;
        start.Environment["SystemDrive"] = Path.GetPathRoot(win)!.TrimEnd('\\');
        start.Environment["TEMP"] = start.Environment["TMP"] = cwd;
        start.Environment["COMSPEC"] = Path.Combine(sys, "cmd.exe");
        start.Environment["NUMBER_OF_PROCESSORS"] = "2";
        using var process = Process.Start(start) ?? throw new InvalidOperationException("Unable to start " + Path.GetFileName(program));
        var tail = new Queue<string>();
        async Task Drain(StreamReader reader)
        {
            while (await reader.ReadLineAsync().ConfigureAwait(false) is { } line)
            {
                if (string.IsNullOrWhiteSpace(line)) continue;
                if (line.StartsWith("=== ", StringComparison.Ordinal)) progress.Report(line.Trim('=', ' '));
                lock (tail)
                {
                    if (tail.Count >= 10) tail.Dequeue();
                    tail.Enqueue(line.Length > 300 ? line[..300] : line);
                }
            }
        }
        Task output = Drain(process.StandardOutput), errors = Drain(process.StandardError);
        try { await process.WaitForExitAsync(token).ConfigureAwait(false); }
        catch (OperationCanceledException)
        {
            try { process.Kill(entireProcessTree: true); }
            catch (InvalidOperationException) { }
            await process.WaitForExitAsync().ConfigureAwait(false);
            await Task.WhenAll(output, errors).ConfigureAwait(false);
            throw;
        }
        await Task.WhenAll(output, errors).ConfigureAwait(false);
        string summary = string.Join(Environment.NewLine, tail);
        if (process.ExitCode != 0) throw new InvalidOperationException($"{Path.GetFileName(program)} failed ({process.ExitCode}).\n{summary}");
        return summary;
    }
}
