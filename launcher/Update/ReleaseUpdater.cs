using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Net.Http;
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;

namespace ThirdAge.Launcher;

public static class ReleaseUpdater
{
    const string Repo = "Revan67/ThirdAge-Recomp";
    const string Asset = "ThirdAge-windows-x64.zip";
    const string Launcher = "ThirdAgeLauncher.exe";
    const string Manifest = "thirdage-release.json";
    const string Prefix = ".thirdage-update-";
    const int MaxZip = 1024 * 1024 * 1024, MaxFiles = 20000, MaxManifest = 8 * 1024 * 1024;
    const long MaxExpanded = 3L * 1024 * 1024 * 1024;
    static readonly StringComparer Names = StringComparer.OrdinalIgnoreCase;
    static readonly HttpClient Client = new(new HttpClientHandler { AllowAutoRedirect = false })
    {
        Timeout = TimeSpan.FromSeconds(45), MaxResponseContentBufferSize = MaxManifest
    };

    record Release(string Tag, string Hash, long Size);
    record Package(string Tag, Dictionary<string,string> Files);

    static void Require(bool ok, string message)
    {
        if (!ok) throw new InvalidDataException(message);
    }

    static Version VersionOf(string tag)
    {
        Require(Regex.IsMatch(tag, @"\Av?[0-9]+\.[0-9]+(?:\.[0-9]+){0,2}\z"), "Expected a stable numeric version tag.");
        var v = Version.Parse(tag.TrimStart('v'));
        return new Version(v.Major, v.Minor, Math.Max(0, v.Build), Math.Max(0, v.Revision));
    }

    static string ValidateHash(string? hash)
    {
        Require(hash is { Length: 64 } && hash.All(Uri.IsHexDigit), "Missing or invalid SHA-256 digest.");
        return hash!;
    }

    static HttpRequestMessage Request(Uri uri)
    {
        var req = new HttpRequestMessage(HttpMethod.Get, uri);
        req.Headers.UserAgent.ParseAdd("ThirdAgeLauncher/1.0");
        return req;
    }

    static async Task<Release?> Latest(CancellationToken token)
    {
        using var req = Request(new Uri($"https://api.github.com/repos/{Repo}/releases/latest"));
        using var response = await Client.SendAsync(req, token).ConfigureAwait(false);
        if (response.StatusCode == HttpStatusCode.NotFound) return null;
        response.EnsureSuccessStatusCode();
        using var json = JsonDocument.Parse(await response.Content.ReadAsByteArrayAsync(token).ConfigureAwait(false));
        var r = json.RootElement;
        Require(!r.GetProperty("prerelease").GetBoolean() && !r.GetProperty("draft").GetBoolean(), "Release is not stable.");
        var tag = r.GetProperty("tag_name").GetString() ?? "";
        VersionOf(tag);
        var matches = r.GetProperty("assets").EnumerateArray().Where(a => a.GetProperty("name").GetString() == Asset).ToArray();
        Require(matches.Length == 1, $"No unique {Asset} in release {tag}.");
        var file = matches[0];
        var digest = file.TryGetProperty("digest", out var d) ? d.GetString() : null;
        Require(digest?.StartsWith("sha256:", StringComparison.Ordinal) == true, "GitHub has no SHA-256 digest for this asset.");
        long size = file.GetProperty("size").GetInt64();
        Require(size is > 0 and <= MaxZip, "Unexpected release size.");
        return new Release(tag, ValidateHash(digest![7..]), size);
    }

    public static string InstalledTag(string root) => ReadInstalled(Path.GetFullPath(root)).Tag;

    public static async Task<string?> CheckAsync(string root, CancellationToken token)
    {
        var release = await Latest(token).ConfigureAwait(false);
        return release != null && VersionOf(release.Tag) > VersionOf(InstalledTag(root)) ? release.Tag : null;
    }

    static async Task Download(Release release, string path, IProgress<string> progress, CancellationToken token)
    {
        var uri = new Uri($"https://github.com/{Repo}/releases/download/{release.Tag}/{Asset}");
        for (int redirects = 0; redirects < 4; redirects++)
        {
            Require(uri.Scheme == "https" && uri.IsDefaultPort && uri.UserInfo == "" &&
                uri.Host is "github.com" or "release-assets.githubusercontent.com" or "objects.githubusercontent.com",
                "Unrecognized release download host.");
            using var request = Request(uri);
            using var result = await Client.SendAsync(request, HttpCompletionOption.ResponseHeadersRead, token).ConfigureAwait(false);
            if ((int)result.StatusCode is 301 or 302 or 303 or 307 or 308 && result.Headers.Location != null)
            {
                uri = new Uri(uri, result.Headers.Location);
                continue;
            }
            result.EnsureSuccessStatusCode();
            using var source = await result.Content.ReadAsStreamAsync(token).ConfigureAwait(false);
            using var output = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None);
            byte[] b = new byte[128 * 1024];
            int n, percent = -1;
            while ((n = await source.ReadAsync(b, token).ConfigureAwait(false)) != 0)
            {
                Require(output.Position + n <= release.Size, "Release exceeds its advertised size.");
                await output.WriteAsync(b.AsMemory(0,n), token).ConfigureAwait(false);
                int current = (int)(output.Position * 100 / release.Size);
                if (current != percent) progress.Report($"Downloading {release.Tag}  {percent = current}%");
            }
            Require(output.Position == release.Size, "Incomplete release download.");
            return;
        }
        throw new InvalidDataException("Too many download redirects.");
    }

    public static async Task InstallAsync(string root, string tag, IProgress<string> progress, CancellationToken token)
    {
        root = Path.TrimEndingDirectorySeparator(Path.GetFullPath(root));
        Require(Names.Equals(Environment.ProcessPath, Path.Combine(root, Launcher)), "Run the installed launcher to update.");
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(token);
        timeout.CancelAfter(TimeSpan.FromMinutes(30));
        token = timeout.Token;
        var release = await Latest(token).ConfigureAwait(false);
        Require(release?.Tag == tag && VersionOf(tag) > VersionOf(InstalledTag(root)), "Release changed. Check again.");
        var work = Path.Combine(root, Prefix + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(work);
        EnsureSafe(work);
        string zip = Path.Combine(work, Asset);
        await Download(release!, zip, progress, token).ConfigureAwait(false);
        progress.Report("Checking the release and installed files…");
        await Task.Run(() => Stage(root, work, tag, release!.Hash, token), token).ConfigureAwait(false);
        token.ThrowIfCancellationRequested();
        StartHelper(root, work, tag, release!.Hash);
    }

    // The same single-file launcher runs from a private directory while replacing its installed copy.
    internal static void StartHelper(string root, string work, string tag, string hash)
    {
        var exe = Path.Combine(work, Launcher);
        File.Copy(Path.Combine(root, Launcher), exe);
        var info = new ProcessStartInfo(exe) { WorkingDirectory = work, UseShellExecute = false };
        info.ArgumentList.Add("--apply-update");
        info.ArgumentList.Add(Environment.ProcessId.ToString());
        info.ArgumentList.Add(tag);
        info.ArgumentList.Add(hash);
        using var process = Process.Start(info) ?? throw new IOException("Failed to start update helper.");
    }

    public static void ApplyPending(string[] args)
    {
        Require(args.Length == 4 && args[0] == "--apply-update", "Invalid update command.");
        var work = Path.GetDirectoryName(Environment.ProcessPath!)!;
        Require(Regex.IsMatch(Path.GetFileName(work), @"\A\.thirdage-update-[a-f0-9]{32}\z"), "Invalid update directory.");
        var root = Directory.GetParent(work)!.FullName;
        EnsureSafe(work);
        var launcher = Path.Combine(root, Launcher);
        EnsureSafe(launcher);
        Require(HashFile(launcher) == HashFile(Environment.ProcessPath!), "Installed launcher has changed.");
        int parentId = int.Parse(args[1]);
        try
        {
            using var parent = Process.GetProcessById(parentId);
            if (!parent.WaitForExit(45000)) throw new IOException("Close the launcher before updating.");
        }
        catch (ArgumentException) { /* Parent already exited. */ }
        Commit(root, work, args[2], args[3], () =>
        {
            using var p = Process.Start(new ProcessStartInfo(launcher) { UseShellExecute = false, WorkingDirectory = root })
                ?? throw new IOException("Updated launcher could not start.");
        });
    }

    // Only release-owned paths are eligible. Never mirror an archive over an installation.
    static void CheckPath(string relative)
    {
        var parts = relative.Split('/');
        Require(relative.Length <= 220 && (relative is Launcher or "CMakeLists.txt" or "LICENSE" or "README.md" or
            "BUILD.md" or ".gitmodules" or ".gitattributes" or ".gitignore" ||
            parts.Length > 1 && (parts[0] is "portable" or "scripts" or "config" or "src" or "tests" or "docs" ||
            relative.StartsWith("vendor/xboxrecomp/", StringComparison.Ordinal))), $"Unmanaged path {relative}.");
        foreach (var part in parts)
        {
            Require(part.Length > 0 && !part.EndsWith('.') && part == part.Trim() &&
                part.IndexOfAny(Path.GetInvalidFileNameChars()) < 0 && !part.Contains('\\') && !part.Contains('~') &&
                !Regex.IsMatch(part, @"(?i)^(?:con|conin\$|conout\$|prn|aux|nul|com[0-9¹²³]|lpt[0-9¹²³])(?: *\.|$)") &&
                !Regex.IsMatch(part, @"(?i)^(?:\.git|\.venv|dump|game|game_files|saves?|settings\.json|userdata|build|research|extracted)$") &&
                !Regex.IsMatch(part, @"(?i)\.(?:iso|xiso|xbe|xex|xsv|xbx|sav|vhd|key|pfx|pem|dmp|pdb|log|pyc|pyo|bik|xpr|wav|pcm)$") &&
                !Regex.IsMatch(part, @"(?i)^(?:generated|__pycache__|\.env|tdata|udata)$|^private(?:\.|$)|^recomp_(?:\d+|dispatch|stubs_unresolved|funcs)\."),
                $"Unsafe or private path {relative}.");
        }
        Require(!relative.StartsWith("src/recomp/", StringComparison.OrdinalIgnoreCase), "Generated game code cannot be installed.");
        Require(relative == Launcher || parts[0] == "portable" || !relative.EndsWith(".exe", StringComparison.OrdinalIgnoreCase),
            $"Unsupported executable {relative}.");
        if (parts[0] == "portable")
        {
            // Keep this in sync with check_portable() in package_release.py.
            Require(parts.Length == 2
                ? Regex.IsMatch(parts[1], @"(?i)^(?:[^/]+\.(?:py|json|txt|md)|license|version|copying)$")
                : parts[1] is "py" or "cc" or "host" or "tools" or "templates" or "licenses" or "notices",
                $"Unrecognized portable tool path {relative}.");
            if (relative.EndsWith(".exe", StringComparison.OrdinalIgnoreCase))
                Require(Regex.IsMatch(relative, @"^portable/(?:py/pythonw?|cc/(?:bin/)?(?:x86_64-w64-mingw32-)?(?:clang(?:\+\+|-\d+|-cl|-target-wrapper)?|lld(?:-link)?|ld(?:\.lld)?|llvm-ar))\.exe$"),
                    $"Unexpected tool executable {relative}.");
            if (Regex.IsMatch(relative, @"(?i)\.(?:dll|pyd)$"))
                Require(parts[1] is "py" or "cc", $"Unexpected tool library {relative}.");
            if (relative.EndsWith(".zip", StringComparison.OrdinalIgnoreCase))
                Require(Regex.IsMatch(relative, @"^portable/py/python[0-9]+\.zip$"), $"Unexpected archive {relative}.");
        }
    }

    static void EnsureSafe(string path)
    {
        for (string? p = Path.GetFullPath(path); p != null; p = Path.GetDirectoryName(p))
        {
            try { Require((File.GetAttributes(p) & FileAttributes.ReparsePoint) == 0, "Updates cannot cross links or junctions."); }
            catch (FileNotFoundException) { }
            catch (DirectoryNotFoundException) { }
        }
    }

    static Package ParseManifest(byte[] bytes)
    {
        Require(bytes.Length <= MaxManifest, "Oversized release manifest.");
        using var doc = JsonDocument.Parse(bytes);
        var tag = doc.RootElement.GetProperty("tag").GetString() ?? "";
        VersionOf(tag);
        var files = new Dictionary<string,string>(Names);
        foreach (var f in doc.RootElement.GetProperty("files").EnumerateObject())
        {
            CheckPath(f.Name);
            Require(files.TryAdd(f.Name, ValidateHash(f.Value.GetString())) && files.Count <= MaxFiles, "Duplicate or excessive files.");
        }
        Require(files.ContainsKey(Launcher), "This release has no launcher.");
        return new Package(tag, files);
    }

    static Package ReadInstalled(string root)
    {
        var path = Path.Combine(root, Manifest);
        EnsureSafe(path);
        if (File.Exists(path))
        {
            Require(new FileInfo(path).Length <= MaxManifest, "Oversized installed manifest.");
            return ParseManifest(File.ReadAllBytes(path));
        }
        var files = new Dictionary<string,string>(Names);
        var exe = Path.Combine(root, Launcher);
        EnsureSafe(exe);
        if (File.Exists(exe)) files.Add(Launcher, HashFile(exe));
        return new Package("v0.0.0", files);
    }

    static string HashFile(string file)
    {
        using var stream = File.OpenRead(file);
        return Convert.ToHexString(SHA256.HashData(stream));
    }

    static void Preflight(string root, Package prior, Package next, CancellationToken token = default)
    {
        Require(VersionOf(next.Tag) > VersionOf(prior.Tag), "The update is no longer newer.");
        foreach (var name in prior.Files.Keys.Union(next.Files.Keys, Names))
        {
            token.ThrowIfCancellationRequested();
            var file = Path.Combine(root, name);
            EnsureSafe(file);
            Require(!Directory.Exists(file), $"A directory blocks {name}.");
            if (!File.Exists(file)) continue;
            Require(prior.Files.TryGetValue(name, out var hash) && Names.Equals(hash, HashFile(file)),
                $"Existing local file {name} is unmanaged or modified. Back it up and move it aside first.");
        }
    }

    static byte[] ReadManifest(ZipArchive archive)
    {
        var entry = archive.GetEntry(Manifest) ?? throw new InvalidDataException("Release manifest missing.");
        Require(entry.Length is > 0 and <= MaxManifest, "Invalid manifest size.");
        using var source = entry.Open();
        var data = new byte[(int)entry.Length];
        source.ReadExactly(data);
        Require(source.ReadByte() == -1, "Manifest length mismatch.");
        return data;
    }

    static FileStream OpenVerified(string work, string digest)
    {
        var path = Path.Combine(work, Asset);
        EnsureSafe(path);
        var stream = File.OpenRead(path);
        try
        {
            Require(stream.Length <= MaxZip && Names.Equals(Convert.ToHexString(SHA256.HashData(stream)), ValidateHash(digest)),
                "GitHub release digest mismatch.");
            stream.Position = 0;
            return stream;
        }
        catch { stream.Dispose(); throw; }
    }

    internal static void Stage(string root, string work, string tag, string digest, CancellationToken token)
    {
        using var file = OpenVerified(work, digest);
        using var archive = new ZipArchive(file);
        byte[] manifest = ReadManifest(archive);
        var next = ParseManifest(manifest);
        Require(next.Tag == tag && archive.Entries.Count == next.Files.Count + 1, "Unexpected release contents.");
        Preflight(root, ReadInstalled(root), next, token);
        var seen = new HashSet<string>(Names);
        long remaining = MaxExpanded;
        var buffer = new byte[131072];
        foreach (var entry in archive.Entries)
        {
            token.ThrowIfCancellationRequested();
            string name = entry.FullName;
            Require(entry.Length <= remaining || name == Manifest, "Release expands beyond its limit.");
            Require(seen.Add(name) && (entry.ExternalAttributes & 0x400) == 0 &&
                ((entry.ExternalAttributes >> 16) & 0xf000) is 0 or 0x8000, "Duplicate entry or link in release.");
            if (name == Manifest) continue;
            CheckPath(name);
            Require(next.Files.TryGetValue(name, out var hash), "Unlisted release file.");
            var path = Path.Combine(work, "new", name);
            EnsureSafe(path);
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            using var checksum = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
            using (var target = new FileStream(path, FileMode.CreateNew, FileAccess.Write))
            using (var source = entry.Open())
            {
                int n;
                while ((n = source.Read(buffer)) > 0)
                {
                    token.ThrowIfCancellationRequested();
                    Require((remaining -= n) >= 0, "Release expands beyond its limit.");
                    checksum.AppendData(buffer, 0, n);
                    target.Write(buffer, 0, n);
                }
                Require(target.Position == entry.Length, "File length mismatch.");
            }
            Require(Names.Equals(Convert.ToHexString(checksum.GetHashAndReset()), hash), $"Incorrect release file digest for {name}.");
        }
    }

    internal static void Commit(string root, string work, string tag, string digest, Action restart)
    {
        EnsureSafe(work);
        using var gate = new FileStream(Path.Combine(root, ".thirdage-update.lock"), FileMode.CreateNew,
            FileAccess.Write, FileShare.None, 4096, FileOptions.DeleteOnClose);
        using var file = OpenVerified(work, digest);
        using var archive = new ZipArchive(file);
        var bytes = ReadManifest(archive);
        var next = ParseManifest(bytes);
        Require(next.Tag == tag, "Unexpected release tag.");
        var prior = ReadInstalled(root);
        Preflight(root, prior, next);
        var fresh = Path.Combine(work, "new");
        var old = Path.Combine(work, "previous");
        foreach (var (name, hash) in next.Files)
        {
            var path = Path.Combine(fresh, name);
            EnsureSafe(path);
            Require(Names.Equals(HashFile(path), hash), $"Staged file changed at {name}.");
        }
        using (var m = new FileStream(Path.Combine(fresh, Manifest), FileMode.CreateNew, FileAccess.Write)) m.Write(bytes);

        // Same-volume moves keep intact originals available until even process startup succeeds.
        var undo = new Stack<(string From, string To)>();
        void Move(string from, string to)
        {
            EnsureSafe(from);
            EnsureSafe(to);
            Directory.CreateDirectory(Path.GetDirectoryName(to)!);
            File.Move(from, to);
            undo.Push((to, from));
        }
        try
        {
            foreach (var name in prior.Files.Keys.Append(Manifest))
            {
                var target = Path.Combine(root, name);
                if (File.Exists(target)) Move(target, Path.Combine(old, name));
            }
            foreach (var name in next.Files.Keys.Append(Manifest))
                Move(Path.Combine(fresh, name), Path.Combine(root, name));
            restart();
        }
        catch (Exception ex)
        {
            var errors = new List<Exception> { ex };
            while (undo.TryPop(out var pair))
            {
                try { File.Move(pair.From, pair.To); }
                catch (Exception rollback) { errors.Add(rollback); }
            }
            if (errors.Count > 1) throw new AggregateException($"Recovery incomplete. Preserve {work} for repair.", errors);
            throw new IOException($"The previous version was restored. {ex.Message}", ex);
        }
    }
}
