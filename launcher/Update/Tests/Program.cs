using System.Diagnostics;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text.Json;
using ThirdAge.Launcher;

if (args.Length > 0 && args[0] == "--apply-update")
{
    try { ReleaseUpdater.ApplyPending(args); }
    catch (Exception e) { File.WriteAllText("error.txt", e.ToString()); throw; }
    return;
}
if (args.Length == 0)
{
    File.WriteAllText("restart.txt", ReleaseUpdater.InstalledTag(Environment.CurrentDirectory));
    return;
}
if (args[0] == "child")
{
    ReleaseUpdater.StartHelper(Environment.CurrentDirectory, args[1], "v1.0.0", args[2]);
    return;
}
if (args[0] == "stage-package")
{
    string empty = Path.Combine(args[1], "first-install");
    Directory.CreateDirectory(empty);
    ReleaseUpdater.Stage(empty,args[1],args[2],args[3],default);
    Console.WriteLine("PASS ReleaseUpdater accepted locally packaged synthetic ZIP");
    return;
}
if (args[0] != "run") throw new Exception("Use run");
string sandbox = Path.Combine(Environment.CurrentDirectory, "test-output", Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(sandbox);
string Hash(byte[] content) => Convert.ToHexString(SHA256.HashData(content));
const string Exe = "ThirdAgeLauncher.exe", Manifest = "thirdage-release.json";
static void Write(string file, byte[] data)
{
    Directory.CreateDirectory(Path.GetDirectoryName(file)!);
    File.WriteAllBytes(file, data);
}
byte[] Describe(string tag, Dictionary<string,byte[]> content) => JsonSerializer.SerializeToUtf8Bytes(new {
    tag, files = content.ToDictionary(p => p.Key, p => Hash(p.Value))
});
void Check(bool ok, string test) { if (!ok) throw new Exception(test); Console.WriteLine("PASS " + test); }
void Reject(Action act,string name)
{
    try { act(); } catch (IOException) { Check(true, name); return; }
    catch (InvalidDataException) { Check(true, name); return; }
    throw new Exception("Accepted " + name);
}
(string Work,string Digest) Package(string root, Dictionary<string,byte[]> content, string tag = "v1.0.0", bool link = false)
{
    string work = Path.Combine(root, ".thirdage-update-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(work);
    string zip = Path.Combine(work, "ThirdAge-windows-x64.zip");
    using (var a = ZipFile.Open(zip, ZipArchiveMode.Create))
    {
        foreach (var (name,data) in content.Append(new KeyValuePair<string,byte[]>(Manifest,Describe(tag,content))))
        {
            var entry = a.CreateEntry(name,CompressionLevel.NoCompression);
            if (link && name == "portable/py/python.exe") entry.ExternalAttributes = unchecked((int)0xA1FF0000);
            using var target = entry.Open();
            target.Write(data);
        }
    }
    return (work,Hash(File.ReadAllBytes(zip)));
}
string root = Path.Combine(sandbox,"installed");
string At(string name) => Path.Combine(root,name);
Dictionary<string,byte[]> old = new(){[Exe]=[1],["scripts/build.ps1"]=[2],["docs/obsolete.md"]=[3]};
Dictionary<string,byte[]> fresh = new(){[Exe]=[4],["scripts/build.ps1"]=[5],["src/feature.c"]=[6],
    ["portable/generate.py"]=[7],["portable/py/python.exe"]=[8],["portable/py/python314.zip"]=[9],
    ["portable/cc/bin/clang-22.exe"]=[10],["portable/cc/bin/ld.lld.exe"]=[11],["portable/cc/lib/libc++.a"]=[12],
    ["portable/host/runtime.a"]=[13],["portable/templates/runtime/recomp_types.h"]=[14],
    ["portable/licenses/compiler.txt"]=[15],["portable/tools/recomp/__main__.py"]=[16]};
Dictionary<string,byte[]> personal = new(){["dump/game_files/default.xbe"]=[9],["game/data"]=[9],["saves/slot1"]=[9],
    ["settings.json"]=[9],["build/tester-saves/profile"]=[9],["original.iso"]=[9],["src/unrelated.c"]=[9],["portable/host/local.txt"]=[9]};
foreach (var (name,data) in old.Concat(personal)) Write(At(name),data);
Write(At(Manifest),Describe("v0.1.0",old));
bool Match(Dictionary<string,byte[]> files) => files.All(p=>File.ReadAllBytes(At(p.Key)).SequenceEqual(p.Value));
void Stage((string Work,string Digest) package) => ReleaseUpdater.Stage(root,package.Work,"v1.0.0",package.Digest,default);
foreach (var name in personal.Keys.Concat(["../escape","src/../escape","src/abc:stream","src/fake.iso","src/.git/config","src/CON.txt","src/entry. ","docs\\test",
    "portable/../escape","portable/tools/../../../escape","portable/research/report.txt","portable/py/hidden.exe",
    "portable/host/third_age_recomp.exe","portable/host/recomp_0001.c","portable/host/udata/state",
    "portable/host/recomp_dispatch.c","portable/host/game_files/object.bin","portable/tools/data.xbe",
    "portable/cc/.git/index","portable/host/firmware.zip","portable/host/config.key","portable/cc/conin$",
    "portable/cc/clang.exe:other","portable/tools/other.dll","portable/cc/experimental.iso", "src/third_age_recomp.exe",
    "src/recomp_0010.c", "docs/private.md", "portable/host/intro.bik"]))
{
    var bad = Package(root, new(fresh) {[name]=[8]});
    Reject(()=> Stage(bad),"reject " + name);
}
Reject(()=>Stage(Package(root,fresh,link:true)), "reject tool symlink");
Reject(()=>Stage(Package(root,new(fresh) {["portable/py/PYTHON.exe"]=[0]})), "reject duplicate portable path");
var fixture = Package(root,fresh);
Reject(()=>Stage((fixture.Work,new string('0',64))),"digest mismatch");
File.WriteAllText(At("scripts/build.ps1"),"local");
Reject(()=>Stage(fixture),"protect modified file");
Write(At("scripts/build.ps1"),[2]);
Stage(fixture);
File.WriteAllText(Path.Combine(fixture.Work,"new",Exe),"damaged");
Reject(()=>ReleaseUpdater.Commit(root,fixture.Work,"v1.0.0",fixture.Digest,()=>{}),"tamper after staging");
var retry = Package(root,fresh);
Stage(retry);
Reject(()=>ReleaseUpdater.Commit(root,retry.Work,"v1.0.0",retry.Digest,()=>throw new IOException("fault")),"simulated restart failure");
Check(Match(old) && Match(personal) && !File.Exists(At("src/feature.c")) && ReleaseUpdater.InstalledTag(root)=="v0.1.0","rollback");
var valid = Package(root,fresh);
Stage(valid);
ReleaseUpdater.Commit(root,valid.Work,"v1.0.0",valid.Digest,()=>{});
Check(Match(fresh) && Match(personal) && !File.Exists(At("docs/obsolete.md")) && ReleaseUpdater.InstalledTag(root)=="v1.0.0","upgraded, retired obsolete files, preserved personal files");
Reject(()=>Stage(Package(root,fresh)),"same version");
var revised = new Dictionary<string,byte[]>(fresh) { ["portable/cc/bin/clang-22.exe"] = [19] };
revised.Remove("portable/templates/runtime/recomp_types.h");
var portableUpdate = Package(root,revised,"v1.1.0");
Write(At("portable/host/runtime.a"), [77]);
Reject(()=>ReleaseUpdater.Stage(root,portableUpdate.Work,"v1.1.0",portableUpdate.Digest,default),
       "protect customized local tool");
Write(At("portable/host/runtime.a"), fresh["portable/host/runtime.a"]);
ReleaseUpdater.Stage(root,portableUpdate.Work,"v1.1.0",portableUpdate.Digest,default);
ReleaseUpdater.Commit(root,portableUpdate.Work,"v1.1.0",portableUpdate.Digest,()=>{});
Check(Match(revised) && Match(personal) && !File.Exists(At("portable/templates/runtime/recomp_types.h")),
      "upgrade compiler and retire managed templates without touching personal files");

var clean = Path.Combine(sandbox,"live");
var binary = File.ReadAllBytes(Environment.ProcessPath!);
string app = Path.Combine(clean,Exe);
Write(app,binary);
var live = Package(clean,new(){[Exe]=binary,["config/new.json"]=[8]});
ReleaseUpdater.Stage(clean, live.Work,"v1.0.0",live.Digest,default);
var info = new ProcessStartInfo(app){ WorkingDirectory=clean, UseShellExecute=false, CreateNoWindow=true };
info.ArgumentList.Add("child");info.ArgumentList.Add(live.Work);info.ArgumentList.Add(live.Digest);
using var child = Process.Start(info)!;
Check(child.WaitForExit(15000) && child.ExitCode == 0,"hand off to single-file helper");
string flag = Path.Combine(clean,"restart.txt"), failure = Path.Combine(live.Work,"error.txt");
SpinWait.SpinUntil(()=>File.Exists(flag)||File.Exists(failure),TimeSpan.FromSeconds(15));
if (File.Exists(failure)) throw new Exception(File.ReadAllText(failure));
Check(File.ReadAllText(flag)=="v1.0.0","real launcher process exits, staged helper installs, process restarts");
