using System.Diagnostics;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text.Json;
using ThirdAge.Launcher;

if(args.Length != 3) throw new ArgumentException("Pass release ZIP, original ISO, and unused test folder.");
var root = Path.GetFullPath(args[2]);
bool quick=args[1]=="--quick-upgrade";
bool upgrade=quick || args[1]=="--upgrade";
if(!upgrade && Path.Exists(root)) throw new IOException("Use a new directory.");
void Check(bool valid, string description)
{
    if (!valid) throw new Exception("FAIL " + description);
    Console.WriteLine("PASS " + description);
}
string Digest(string file)
{
    using var s=File.OpenRead(file);
    return Convert.ToHexString(SHA256.HashData(s)).ToLowerInvariant();
}
var timer=Stopwatch.StartNew();
var win = Environment.GetFolderPath(Environment.SpecialFolder.Windows);
Environment.SetEnvironmentVariable("PATH", Path.Combine(win, "System32"));
foreach(var key in new[]{"INCLUDE","LIB","LIBPATH","VCINSTALLDIR","VSINSTALLDIR","WindowsSdkDir","DOTNET_ROOT","PYTHONHOME","PYTHONPATH","VIRTUAL_ENV","GIT_EXEC_PATH","LLVM_HOME","CMAKE_PREFIX_PATH"})
    Environment.SetEnvironmentVariable(key, null);
Check(!new[]{"python.exe","cmake.exe","cl.exe","git.exe","dotnet.exe","clang.exe","ninja.exe","py.exe"}.Any(e=>Environment.GetEnvironmentVariable("PATH")!.Split(';').Any(d=>File.Exists(Path.Combine(d,e)))), "No developer tools on PATH");
if (upgrade)
{
    Check(DiscImporter.IsReady(root) && LocalBuild.IsReady(root), "Already prepared isolated installation");
    using var zip = ZipFile.OpenRead(args[0]);
    using var package = JsonDocument.Parse(zip.GetEntry("thirdage-release.json")!.Open());
    var tag = package.RootElement.GetProperty("tag")!.GetString()!;
    var digest = Digest(args[0]);
    var scratch = Path.Combine(root,".thirdage-update-"+Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(scratch);
    File.Copy(args[0],Path.Combine(scratch, "ThirdAge-windows-x64.zip"));
    var protectedFiles=new[]{"dump","saves"}.SelectMany(d=>Directory.GetFiles(Path.Combine(root,d),"*",SearchOption.AllDirectories)).ToArray();
    string prefs=Path.Combine(root,"settings.json");
    if (File.Exists(prefs)) protectedFiles=[..protectedFiles,prefs];
    string Identity(string file)
    {
        var info=new FileInfo(file);
        if(!quick || info.Length<=1024*1024 || file.EndsWith(".xbe",StringComparison.OrdinalIgnoreCase)
            || file==prefs) return Digest(file);
        return $"metadata {info.Length} {info.LastWriteTimeUtc.Ticks}";
    }
    var hashes=protectedFiles.ToDictionary(path=>path,Identity);
    if(quick) Console.WriteLine($"Quick upgrade uses file lengths and timestamps for {hashes.Values.Count(v=>v.StartsWith("metadata "))} large data files.");
    Console.WriteLine($"Checked {hashes.Count} imported and save files. Updating from {ReleaseUpdater.InstalledTag(root)} to {tag}");
    ReleaseUpdater.Stage(root,scratch,tag,digest,default);
    ReleaseUpdater.Commit(root,scratch,tag,digest,()=>Check(ReleaseUpdater.InstalledTag(root)==tag,"Upgraded manifest"));
    Check(hashes.All(pair=>Identity(pair.Key)==pair.Value), quick ?
        "Game and save metadata, XBE, settings and small-file checks passed" :
        "All game, save and settings hashes unchanged by update");
}
else ZipFile.ExtractToDirectory(args[0], root);
Console.WriteLine("Version " + ReleaseUpdater.InstalledTag(root));
using var manifest = JsonDocument.Parse(File.ReadAllBytes(Path.Combine(root, "thirdage-release.json")));
bool Intact()=>manifest.RootElement.GetProperty("files").EnumerateObject().All(kv=>Digest(Path.Combine(root,kv.Name))==kv.Value.GetString());
Check(Intact(), "All package hashes before setup");
var progress=new ProgressLog();
var token=CancellationToken.None;
if(!upgrade) await DiscImporter.ImportAsync(root, args[1], progress, token);
Check(DiscImporter.IsReady(root),"Supported real ISO imported");
Console.WriteLine($"Import or update at {timer.Elapsed}");
Check(!LocalBuild.IsReady(root),"Local build required");
var files = Directory.GetFiles(Path.Combine(root,"dump","game_files"),"*",SearchOption.AllDirectories);
Check(files.Length==146, "Complete file count");
await LocalBuild.BuildAsync(root, progress, token);
Console.WriteLine($"First build at {timer.Elapsed}");
Check(LocalBuild.IsReady(root), "First offline build ready");
var path=LocalBuild.ExePath(root);
var hash=Digest(path);
Console.WriteLine($"Game SHA256 {hash}");
var repeat=Stopwatch.StartNew();
await LocalBuild.BuildAsync(root,progress,token);
Check(LocalBuild.ExePath(root)==path && Digest(path)==hash, "No rebuild on second Play");
Console.WriteLine($"Repeat check {repeat.Elapsed}");
Check(Intact(), "Tool and source files unmodified");
Check(!Directory.GetDirectories(Path.Combine(root,"build","launcher"),"tmp-*").Any(),"No temporary compiler workspace");
if(!upgrade) Check(!Directory.Exists(Path.Combine(root,"saves")),"No user saves created by setup");
Console.WriteLine("PASS End-to-end offline installation");
sealed class ProgressLog : IProgress<string> {
 public void Report(string msg) { if(!msg.Contains('%') || msg.EndsWith("00%")) Console.WriteLine(DateTime.Now.ToString("HH:mm:ss")+" "+msg); }
}
