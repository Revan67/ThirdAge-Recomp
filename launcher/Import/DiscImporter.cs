using System;
using System.Buffers.Binary;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

namespace ThirdAge.Launcher;

/// <summary>Local, read-only input. Copies a verified title into a new dump/game_files tree.</summary>
public static class DiscImporter
{
    // Same North American version 8 executable identity as scripts/build.ps1.
    private const string XbeHash = "A45CA85284A12B86877EBE37E9E86741F166207BFC5A4355DF990FA341A2485D";
    private const int Sector = 2048;
    private const int MaxDepth = 32;
    private const long MaxBytes = 10L << 30;
    private const int MaxXbe = 32 << 20;
    private const StringComparison IgnoreCase = StringComparison.OrdinalIgnoreCase;
    private static readonly char[] InvalidChars = Path.GetInvalidFileNameChars();

    public static bool IsReady(string root)
    {
        try
        {
            return Ready(Path.Combine(Full(root), "dump", "game_files"), XbeHash);
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or InvalidDataException
                                      or ArgumentException or NotSupportedException)
        {
            return false;
        }
    }

    public static Task ImportAsync(string root, string path, IProgress<string> progress, CancellationToken token)
        => Task.Run(() => Import(root, path, progress, token, XbeHash), token);

    private static string Full(string path) => Path.TrimEndingDirectorySeparator(Path.GetFullPath(path));

    private static void CheckPath(string path)
    {
        // Both the chosen input and existing installation ancestors must be ordinary paths.
        for (string? p = path; p != null; p = Path.GetDirectoryName(p))
            if ((File.GetAttributes(p) & FileAttributes.ReparsePoint) != 0)
                throw new InvalidDataException("Choose a local folder without links or junctions.");
    }

    private static bool Ready(string game, string expected)
    {
        string xbe = Path.Combine(game, "default.xbe");
        CheckPath(xbe);
        using var input = File.OpenRead(xbe);
        if (input.Length is < 1 or > MaxXbe || Convert.ToHexString(SHA256.HashData(input)) != expected)
            return false;
        // Quick asset checks. The XBE hash alone is also valid in a compile-only checkout.
        string data = Path.Combine(game, "data");
        string first = Path.Combine(data, "loadonce.scx");
        CheckPath(first);
        if (new FileInfo(first).Length == 0) return false;
        foreach (string sub in new[] { "game", "movies" })
        {
            string dir = Path.Combine(data, sub);
            CheckPath(dir);
            string? child = Directory.EnumerateFileSystemEntries(dir).FirstOrDefault();
            if (child == null) return false;
            CheckPath(child);
        }
        return true;
    }

    private sealed record Entry(string Name, long Offset, long Size, bool Directory);

    private sealed class Index
    {
        public readonly List<Entry> Entries = new();
        public long Total { get; private set; }
        private readonly HashSet<string> names = new(StringComparer.OrdinalIgnoreCase);

        public string Add(string parent, string name, long offset, long size, bool directory)
        {
            string device = name.Split('.')[0].TrimEnd().ToUpperInvariant();
            if (name.Length is 0 or > 255 || name.EndsWith(' ') || name.EndsWith('.') ||
                name.IndexOfAny(InvalidChars) >= 0 || name.Any(char.IsControl) ||
                device is "CON" or "PRN" or "AUX" or "NUL" or "CONIN$" or "CONOUT$" ||
                (device.Length == 4 && (device.StartsWith("LPT") || device.StartsWith("COM")) &&
                 "0123456789¹²³".Contains(device[3])))
                throw new InvalidDataException("Unsafe or unsupported file name in game data.");

            string relative = Path.Combine(parent, name);
            if (relative.Length > 1024 || !names.Add(relative))
                throw new InvalidDataException("Duplicate or oversized path in game data.");
            if (!directory) Total = checked(Total + size);
            if (Total > MaxBytes || Entries.Count >= 100_000)
                throw new InvalidDataException("The input exceeds the expected size for one Xbox disc.");
            Entries.Add(new(relative, offset, size, directory));
            return relative;
        }

        public void ReadFolder(string folder, CancellationToken token, string parent = "", int depth = 0)
        {
            if (depth > MaxDepth) throw new InvalidDataException("Too many nested folders.");
            foreach (string child in Directory.EnumerateFileSystemEntries(Path.Combine(folder, parent)))
            {
                token.ThrowIfCancellationRequested();
                CheckPath(child);
                bool dir = Directory.Exists(child);
                string name = Add(parent, Path.GetFileName(child), 0, dir ? 0 : new FileInfo(child).Length, dir);
                if (dir) ReadFolder(folder, token, name, depth + 1);
            }
        }

        // XDVDFS sector 32, either an XISO or a full XGD1 image with a video partition.
        // Directory children are DWORD offsets relative to the start of the directory table.
        public void ReadImage(FileStream image, CancellationToken token)
        {
            ReadOnlySpan<byte> magic = "MICROSOFT*XBOX*MEDIA"u8;
            Span<byte> descriptor = stackalloc byte[Sector];
            foreach (long partition in new long[] { 0, 0x18300000 })
            {
                if (image.Length < partition + 33 * Sector) continue;
                image.Position = partition + 32 * Sector;
                image.ReadExactly(descriptor);
                if (!descriptor.StartsWith(magic) || !descriptor.EndsWith(magic)) continue;
                long root = partition + (long)BinaryPrimitives.ReadUInt32LittleEndian(descriptor[20..]) * Sector;
                uint size = BinaryPrimitives.ReadUInt32LittleEndian(descriptor[24..]);
                ReadTable(image, partition, root, size, "", 0, token);
                return;
            }
            throw new InvalidDataException("Choose an uncompressed original Xbox ISO or XISO, or its extracted folder.");
        }

        private readonly HashSet<long> tables = new();
        private long tableBytes;

        private void ReadTable(FileStream image, long partition, long start, uint bytes,
                               string parent, int depth, CancellationToken token)
        {
            if (bytes == 0 && depth > 0) return;
            if (depth > MaxDepth || bytes is < 14 or > (1 << 20) || start > image.Length - bytes ||
                (tableBytes += bytes) > (64L << 20) || !tables.Add(start))
                throw new InvalidDataException("Invalid Xbox directory table.");
            byte[] table = new byte[bytes];
            image.Position = start;
            image.ReadExactly(table);
            var pending = new Stack<int>();
            var visited = new HashSet<int>();
            pending.Push(0);
            while (pending.TryPop(out int pos))
            {
                token.ThrowIfCancellationRequested();
                if (pos > table.Length - 14 || !visited.Add(pos))
                    throw new InvalidDataException("Invalid Xbox directory link.");
                ReadOnlySpan<byte> node = table.AsSpan(pos);
                int left = 4 * BinaryPrimitives.ReadUInt16LittleEndian(node);
                int right = 4 * BinaryPrimitives.ReadUInt16LittleEndian(node[2..]);
                if (left != 0) pending.Push(left);
                if (right != 0) pending.Push(right);
                long offset = partition + (long)BinaryPrimitives.ReadUInt32LittleEndian(node[4..]) * Sector;
                uint size = BinaryPrimitives.ReadUInt32LittleEndian(node[8..]);
                bool dir = (node[12] & 0x10) != 0;
                int count = node[13];
                if (node.Length < 14 + count || (size > 0 && offset > image.Length - size))
                    throw new InvalidDataException("A file extends beyond the Xbox disc image.");
                string name = Encoding.Latin1.GetString(node.Slice(14, count));
                string relative = Add(parent, name, offset, size, dir);
                if (dir) ReadTable(image, partition, offset, size, relative, depth + 1, token);
            }
        }
    }

    private static string Under(string parent, string relative)
    {
        string path = Full(Path.Combine(parent, relative));
        if (!path.StartsWith(Path.EndsInDirectorySeparator(parent) ? parent : parent + Path.DirectorySeparatorChar, IgnoreCase))
            throw new InvalidDataException("Unexpected path outside the game folder.");
        return path;
    }

    // The public entry point always uses the pinned hash. Tests exercise the same code with synthetic media.
    internal static void Import(string root, string path, IProgress<string> progress, CancellationToken token,
                                string expected)
    {
        token.ThrowIfCancellationRequested();
        root = Full(root);
        path = Full(path);
        CheckPath(root);
        CheckPath(path);
        string dump = Path.Combine(root, "dump");
        string game = Path.Combine(dump, "game_files");
        if (Directory.Exists(dump)) CheckPath(dump);
        if (Directory.Exists(game) || File.Exists(game))
            throw new IOException("dump/game_files already exists. Choose another installation or move the existing folder aside first.");

        bool folder = Directory.Exists(path);
        if (folder && (dump.Equals(path, IgnoreCase) ||
            dump.StartsWith(Path.EndsInDirectorySeparator(path) ? path : path + Path.DirectorySeparatorChar, IgnoreCase)))
            throw new InvalidDataException("Choose a separate source folder containing default.xbe.");

        progress.Report("Checking the disc and game version…");
        using FileStream? image = folder ? null : File.OpenRead(path);
        var index = new Index();
        if (image == null) index.ReadFolder(path, token);
        else index.ReadImage(image, token);

        FileStream OpenSource(Entry entry)
        {
            if (image != null)
            {
                if (entry.Size > 0) image.Position = entry.Offset;
                return image;
            }
            string source = Under(path, entry.Name);
            CheckPath(source);
            return File.OpenRead(source);
        }

        Entry? xbe = index.Entries.Find(e => e.Name.Equals("default.xbe", IgnoreCase) && !e.Directory);
        if (xbe == null || xbe.Size is < 1 or > MaxXbe)
            throw new InvalidDataException("Select the original Xbox game disc or the folder containing default.xbe.");
        var header = new byte[xbe.Size];
        var input = OpenSource(xbe);
        try { input.ReadExactly(header); }
        finally { if (image == null) input.Dispose(); }
        if (Convert.ToHexString(SHA256.HashData(header)) != expected)
            throw new InvalidDataException("Unsupported game version. Use The Third Age for original Xbox, North American version 8.");

        token.ThrowIfCancellationRequested();
        Directory.CreateDirectory(dump);
        CheckPath(dump);
        string stage = Under(dump, ".import-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(stage);
        bool published = false;
        try
        {
            byte[] buffer = new byte[1 << 20];
            int previous = -1;
            long completed = 0;
            // Read disc extents in sector order, even on a mechanical drive.
            foreach (Entry file in index.Entries.OrderBy(e => e.Directory ? -1 : e.Offset))
            {
                token.ThrowIfCancellationRequested();
                string target = Under(stage, file.Name);
                CheckPath(Path.GetDirectoryName(target)!);
                if (file.Directory)
                {
                    Directory.CreateDirectory(target);
                    continue;
                }
                using var output = new FileStream(target, FileMode.CreateNew, FileAccess.Write, FileShare.None);
                input = OpenSource(file);
                try
                {
                    if (image == null && input.Length != file.Size)
                        throw new IOException("The source changed during import. Try again with a stable copy.");
                    long remaining = file.Size;
                    while (remaining > 0)
                    {
                        token.ThrowIfCancellationRequested();
                        int next = (int)Math.Min(remaining, buffer.Length);
                        input.ReadExactly(buffer.AsSpan(0, next));
                        output.Write(buffer, 0, next);
                        remaining -= next;
                        completed += next;
                        int percent = (int)(completed * 100 / index.Total);
                        if (percent != previous)
                        {
                            progress.Report($"Installing game files · {percent}%");
                            previous = percent;
                        }
                    }
                }
                finally { if (image == null) input.Dispose(); }
            }

            token.ThrowIfCancellationRequested();
            progress.Report("Verifying the installed files…");
            if (!Ready(stage, expected)) throw new InvalidDataException("The game files are incomplete.");
            token.ThrowIfCancellationRequested();
            // Same-volume rename. Never merge into an existing installation or replace the input.
            // Windows may hold newly written files briefly. Retry only access and
            // sharing failures, and never replace a destination created meanwhile.
            for (int attempt = 0; ; ++attempt)
            {
                token.ThrowIfCancellationRequested();
                CheckPath(stage);
                try
                {
                    Directory.Move(stage, game);
                    break;
                }
                catch (Exception ex) when (attempt < 6 && ex is IOException or UnauthorizedAccessException &&
                    (ex.HResult & 0xffff) is 5 or 32 or 33 && !Path.Exists(game))
                {
                    if (token.WaitHandle.WaitOne(50 << attempt))
                        token.ThrowIfCancellationRequested();
                }
            }
            published = true;
        }
        catch (Exception ex) when (ex is FileNotFoundException or DirectoryNotFoundException)
        {
            throw new InvalidDataException("Game data is missing. Select a complete disc image or extracted folder.", ex);
        }
        finally
        {
            if (!published && Directory.Exists(stage))
            {
                CheckPath(stage);
                Directory.Delete(stage, recursive: true);
            }
        }
    }
}
