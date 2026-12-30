using System.Buffers.Binary;
using System.Security.Cryptography;
using System.Text;
using ThirdAge.Launcher;

// Synthetic data only. No checkout, game files or network needed.
var work = Path.GetFullPath(Path.Combine("bin", $"media-fixture-{Guid.NewGuid():N}"));
Directory.CreateDirectory(work);
string At(string name) => Path.Combine(work, name);
string root = At("install");
Directory.CreateDirectory(root);
string iso = At("fixture.iso");
var fake = "stub executable"u8.ToArray();
var hash = Convert.ToHexString(SHA256.HashData(fake));
var status = new Inline(_ => { });
int passed = 0;
void Check(bool ok, string label)
{
    if (!ok) throw new Exception("Failed " + label);
    Console.WriteLine("PASS " + label);
    passed++;
}
void Reject(Action run, string label, Type? expected = null)
{
    try { run(); }
    catch (Exception ex) when (ex.GetType() == (expected ?? typeof(InvalidDataException)))
    {
        Check(true, label);
        return;
    }
    throw new Exception("Expected rejection " + label);
}

const int sector = 2048;
byte[] Image()
{
    byte[] buf = new byte[46 * sector];
    void Entry(int parent, int at, string name, int start, int length, bool dir, int left = 0, int right = 0)
    {
        Span<byte> node = buf.AsSpan(parent * sector + at);
        BinaryPrimitives.WriteUInt16LittleEndian(node, (ushort)(left / 4));
        BinaryPrimitives.WriteUInt16LittleEndian(node[2..], (ushort)(right / 4));
        BinaryPrimitives.WriteInt32LittleEndian(node[4..], start);
        BinaryPrimitives.WriteInt32LittleEndian(node[8..], length);
        node[12] = (byte)(dir ? 16 : 32);
        node[13] = (byte)name.Length;
        Encoding.ASCII.GetBytes(name, node[14..]);
    }
    var descriptor = buf.AsSpan(32 * sector, sector);
    "MICROSOFT*XBOX*MEDIA"u8.CopyTo(descriptor);
    "MICROSOFT*XBOX*MEDIA"u8.CopyTo(descriptor[^20..]);
    BinaryPrimitives.WriteInt32LittleEndian(descriptor[20..], 35);
    BinaryPrimitives.WriteInt32LittleEndian(descriptor[24..], sector);
    Entry(35, 0, "default.xbe", 40, fake.Length, false, 32);
    Entry(35, 32, "data", 36, sector, true);
    Entry(36, 0, "loadonce.scx", 41, 7, false, 32, 64);
    Entry(36, 32, "game", 37, sector, true);
    Entry(36, 64, "movies", 38, sector, true);
    Entry(37, 0, "level.bin", 42, 5, false);
    Entry(38, 0, "intro.bin", 43, 8, false);
    fake.CopyTo(buf, 40 * sector);
    "fixture"u8.CopyTo(buf.AsSpan(41 * sector));
    "level"u8.CopyTo(buf.AsSpan(42 * sector));
    "preamble"u8.CopyTo(buf.AsSpan(43 * sector));
    return buf;
}

void Run(string dest, string path, IProgress<string>? report = null, CancellationToken token = default)
{
    Directory.CreateDirectory(dest);
    DiscImporter.Import(dest, path, report ?? status, token, hash);
}
void Malformed(Action<byte[]> mutate, string label)
{
    var b = Image();
    mutate(b);
    File.WriteAllBytes(iso, b);
    Reject(() => Run(root, iso), label);
}

try
{
    Malformed(b => b[32 * sector] = 0, "bad volume signature");
    Malformed(b => b[33 * sector - 1] = 0, "bad trailing signature");
    Malformed(b => b[35 * sector + 32] = 8, "cyclic directory link");
    Malformed(b => b[35 * sector + 32 + 4] = 35, "cyclic directory table");
    Malformed(b => b[35 * sector + 4] = 90, "extent outside image");
    Malformed(b => b[35 * sector + 1] = 99, "entry outside table");
    Malformed(b => "../x"u8.CopyTo(b.AsSpan(35 * sector + 32 + 14)), "path traversal");
    Malformed(b => "CON."u8.CopyTo(b.AsSpan(35 * sector + 32 + 14)), "unsafe path");
    Malformed(b => "COM1"u8.CopyTo(b.AsSpan(35 * sector + 32 + 14)), "device name");
    Malformed(b => "a:b."u8.CopyTo(b.AsSpan(35 * sector + 32 + 14)), "alternate stream");
    Malformed(b => { b[36 * sector + 64 + 13] = 4; "GAME"u8.CopyTo(b.AsSpan(36 * sector + 64 + 14)); }, "case-insensitive collision");
    Malformed(b => b[40 * sector] = 0, "wrong XBE hash");
    Malformed(b => b[36 * sector + 2] = 0, "missing assets");

    var bytes = Image();
    File.WriteAllBytes(iso, bytes);
    Reject(() => DiscImporter.ImportAsync(root, iso, status, default).GetAwaiter().GetResult(),
        "public API rejects synthetic executable");
    using var cancel = new CancellationTokenSource();
    Reject(() => Run(root, iso, new Inline(msg => { if (msg.Contains('%')) cancel.Cancel(); }), cancel.Token),
           "cancel during copy", typeof(OperationCanceledException));
    Check(!Directory.EnumerateFileSystemEntries(Path.Combine(root, "dump")).Any(), "failed imports leave no files");

    Run(root, iso);
    string game = Path.Combine(root, "dump", "game_files");
    Check(File.ReadAllText(Path.Combine(game, "data", "movies", "intro.bin")) == "preamble", "XISO import");
    Check(!DiscImporter.IsReady(root), "public API rejects synthetic installation");
    File.WriteAllText(Path.Combine(game, "sentinel"), "unchanged");
    Reject(() => Run(root, iso), "existing installation protected", typeof(IOException));
    Check(File.ReadAllText(Path.Combine(game, "sentinel")) == "unchanged", "local data preserved");
    Check(File.ReadAllBytes(iso).SequenceEqual(bytes), "original image unchanged");
    Run(At("from-folder"), game);
    Check(File.ReadAllText(At(@"from-folder\dump\game_files\data\game\level.bin")) == "level", "folder import");
    Reject(() => Run(At("nested"), work), "nested source rejected");
    using (var full = File.Create(iso))
    {
        full.Position = 0x18300000;
        full.Write(bytes);
    }
    Run(At("xgd"), iso);
    Check(File.ReadAllText(At(@"xgd\dump\game_files\data\loadonce.scx")) == "fixture", "XGD1 full image import");
    if (Directory.Exists("bin/junction-fixture"))
        Reject(() => Run(At("link"), Path.GetFullPath("bin/junction-fixture")), "junction source refused");
    Console.WriteLine($"{passed} checks passed.");
}
finally
{
    if (Path.GetDirectoryName(work) == Path.GetFullPath("bin") && Path.GetFileName(work).StartsWith("media-fixture-"))
        Directory.Delete(work, recursive: true);
}

sealed class Inline(Action<string> callback) : IProgress<string>
{
    public void Report(string value) => callback(value);
}
