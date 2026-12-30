using System.Text.Json;
using System.Security.Cryptography;
using ThirdAge.Launcher;

if (args.Length > 0)
{
    if (args[0] == "wait") await Task.Delay(8000);
    Console.WriteLine("=== Checked output ===");
    Console.WriteLine(args[0]);
    Console.Error.WriteLine("test stderr");
    if (args[0] == "fail") Environment.ExitCode = 21;
    return;
}

int count = 0;
void Check(bool ok, string what)
{
    if (!ok) throw new Exception("Failed: " + what);
    Console.WriteLine("PASS " + what);
    count++;
}
async Task Expect<T>(Func<Task> work, string what) where T : Exception
{
    try { await work(); } catch (T) { Check(true, what); return; }
    throw new Exception("Expected " + typeof(T) + " for " + what);
}

string root = Path.Combine(Directory.GetCurrentDirectory(), "bin", "test installs", Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(root);
string P(string path) => Path.Combine(root, path);
void Write(string path, string value)
{
    Directory.CreateDirectory(Path.GetDirectoryName(P(path))!);
    File.WriteAllText(P(path), value);
}
string Read(string path) => File.ReadAllText(P(path));
var progress = new Reporter();
var token = CancellationToken.None;
int calls = 0;

Check(!LocalBuild.IsReady(root), "empty installation");
await Expect<FileNotFoundException>(() => LocalBuild.BuildAsync(root,progress,token), "missing game input");
Write("dump/game_files/default.xbe","fake XBE");
await Expect<FileNotFoundException>(() => LocalBuild.BuildAsync(root,progress,token), "missing release files");
string[] release = ["scripts/build.ps1", "scripts/prepare_renderer.py", "scripts/xboxrecomp-flag-joins.patch",
    "src/main.c", "src/d3d12/bridge.cpp", "src/d3d12/header.h", "CMakeLists.txt", "config/seed_functions.json", "tests/test_1.c"];
foreach(string path in release) Write(path,"synthetic");
string[] privateFiles = ["saves/slot1.sav", "game.iso", "dump/game_files/other", "src/recomp/gen/recomp.c",
    "research/source.h", "build/Release/third_age_recomp.exe", ".venv/Scripts/python.exe", "vendor/xboxrecomp/tests/private"];
foreach(string path in privateFiles) Write(path,"preserved");
void Stamp(string tag)
{
    var files = release.ToDictionary(x => x,x => Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(P(x)))).ToLowerInvariant());
    Write("thirdage-release.json",JsonSerializer.Serialize(new { tag,files }));
}
void Output(string work)
{
    var output = Path.Combine(work, "build/combat-candidate/cmake/Release");
    Directory.CreateDirectory(output);
    File.WriteAllText(Path.Combine(output,"third_age_recomp.exe"),"synthetic result " + calls);
}
Task Fake(string install, string work, IProgress<string> p, CancellationToken cancel)
{
    calls++;
    Check(install == root && Path.GetDirectoryName(work) == P(@"build\launcher"),"separate workspace");
    Check(release.All(name => File.Exists(Path.Combine(work,name))) &&
        File.Exists(Path.Combine(work,"dump/game_files/default.xbe")), "all required inputs staged");
    Check(privateFiles.All(name => !File.Exists(Path.Combine(work,name))), "private files excluded");
    string obj = Path.Combine(work, ".git-object");
    File.WriteAllText(obj,"git");
    File.SetAttributes(obj,FileAttributes.ReadOnly);
    Output(work);
    return Task.CompletedTask;
}
Task Build() => LocalBuild.StageAsync(root, progress, token, Fake);
Stamp("v0.1.0");
await Expect<InvalidDataException>(()=>LocalBuild.BuildAsync(root,progress,token),"missing portable tools rejected with no fallback");
var initialRelease = release;
release = [..initialRelease, "portable/compile.py", "portable/cc/bin/clang-22.exe"];
Write("portable/compile.py", "synthetic compiler");
Write("portable/cc/bin/clang-22.exe", "inert fixture");
Stamp("v0.2.0");
Write("portable/compile.py", "modified");
await Expect<InvalidDataException>(Build, "changed bundled compiler rejected");
Write("portable/compile.py", "synthetic compiler");
var manifestText = Read("thirdage-release.json");
Write("thirdage-release.json", manifestText.Replace("portable/compile.py", "portable/../compile.py"));
await Expect<InvalidDataException>(Build, "portable path traversal rejected");
Write("thirdage-release.json",manifestText);
Write("portable/local.py", "untracked");
string testStage = P("standalone");
LocalBuild.Fingerprint(root, testStage);
Check(File.ReadAllText(Path.Combine(testStage,"portable/compile.py"))=="synthetic compiler" &&
    !File.Exists(Path.Combine(testStage,"portable/local.py")), "only manifest tools copied");
release = initialRelease;
Stamp("v0.1.0");
await Build();
Check(LocalBuild.IsReady(root), "successful installation");
string first = LocalBuild.ExePath(root);
Check(Path.GetFullPath(Path.Combine(Path.GetDirectoryName(first)!,"../../..")) == root, "runtime resolves full dump");
await Build();
Check(calls == 1, "no-op rebuild");
Stamp("v0.2.0");
Check(!LocalBuild.IsReady(root), "release upgrade detected");
Write("scripts/build.ps1","unexpected");
await Expect<InvalidDataException>(Build, "changed release file rejected before compile");
Check(calls == 1, "no unverified script execution");
Write("scripts/build.ps1","synthetic");
await Expect<InvalidDataException>(() => LocalBuild.StageAsync(root,progress,token,(_,_,_,_)=>Task.CompletedTask), "missing executable");
await Expect<IOException>(() => LocalBuild.StageAsync(root,progress,token,(_,_,_,_)=>throw new IOException()), "build failure");
Check(LocalBuild.ExePath(root) == first && File.Exists(first),"failed update preserves previous result");
await Expect<IOException>(() => LocalBuild.StageAsync(root,progress,token,(_,work,_,_)=>{
    Output(work); Stamp("v0.3.0"); return Task.CompletedTask;
}),"mid-build update rejected");
using (var c = new CancellationTokenSource())
    await Expect<OperationCanceledException>(() => LocalBuild.StageAsync(root,progress,c.Token,(_,work,_,_)=>{
        Output(work); c.Cancel(); return Task.CompletedTask;
    }),"cancelled build");
Check(LocalBuild.ExePath(root) == first && File.Exists(first),"cancellation preserves previous result");
await Build();
Check(calls == 2 && LocalBuild.IsReady(root) && first != LocalBuild.ExePath(root), "new executable activated");
Check(!Directory.EnumerateDirectories(P(@"build\launcher"), "tmp-*").Any(),"temporary workspaces removed");
Check(privateFiles.All(name=>Read(name)=="preserved"),"saves, dumps, virtual environment and playback retained");
Write("dump/game_files/default.xbe","changed");
Check(!LocalBuild.IsReady(root),"XBE change detected");
Write("dump/game_files/default.xbe","fake XBE");
File.AppendAllText(LocalBuild.ExePath(root),"x");
Check(!LocalBuild.IsReady(root),"executable change detected");
File.Delete(P("thirdage-release.json"));
await Build();
Check(LocalBuild.IsReady(root), "local development installation");
Write("src/d3d12/header.h","changed");
Check(!LocalBuild.IsReady(root),"source change detected");
string self = Environment.ProcessPath!;
string echo = await LocalBuild.RunAsync(self,root,progress,token,"argument spaces & operators");
Check(echo.Contains("argument spaces & operators") && echo.Contains("test stderr") && progress.Messages.Contains("Checked output"),
    "argument boundaries, both streams and phase progress");
await Expect<InvalidOperationException>(()=>LocalBuild.RunAsync(self,root,progress,token,"fail"),"tool failure");
using (var cancel = new CancellationTokenSource(250))
    await Expect<OperationCanceledException>(()=>LocalBuild.RunAsync(self,root,progress,cancel.Token,"wait"),"active tool cancellation");
Console.WriteLine($"{count} checks passed on synthetic inputs. No game executable or game media used.");
sealed class Reporter : IProgress<string>
{
    internal List<string> Messages {get;} = new();
    public void Report(string text) { lock (Messages) Messages.Add(text); }
}
