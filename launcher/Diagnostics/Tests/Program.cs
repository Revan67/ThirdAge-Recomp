using System.IO.Compression;
using ThirdAge.Launcher;

static void Check(bool condition, string name) {
    if (!condition) throw new Exception("FAIL " + name);
    Console.WriteLine("PASS " + name);
}
var root = Path.Combine(AppContext.BaseDirectory, "test-"+Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(root);
try {
    var blocked = Path.Combine(root,"blocked");
    File.WriteAllText(blocked, "do not overwrite");
    var unavailable = new DiagnosticLog(blocked);
    unavailable.Write("unwritable");
    string noLog = unavailable.BeginGame();
    unavailable.EndGame(noLog,-1);
    Check(noLog=="" && File.ReadAllText(blocked)=="do not overwrite", "unavailable location does not block launch");
    bool failed = false;
    try { unavailable.Export(); } catch (IOException) { failed = true; }
    Check(failed,"clear export failure for unwritable location");

    var log = new DiagnosticLog(root);
    string folder = log.DirectoryPath;
    Check(folder == Path.Combine(root, "logs"), "isolated log folder");
    var kernel = Path.Combine(root,"xbox_kernel.log");
    File.WriteAllText(kernel,"old kernel record\n");
    using (var early = ZipFile.OpenRead(log.Export())) {
        Check(early.GetEntry("kernel-latest.log") != null,"historical kernel log fallback");
    }
    string native = log.BeginGame();
    Check(!Path.Exists(native) && Path.IsPathFullyQualified(native) && Path.GetDirectoryName(native)==folder,"absolute game log");
    File.WriteAllText(native,"""
[GPU] device ready.
[FATAL] code=0xC0000005 thread=0x00000009 game_rva=0x00B0746B read=0x00000000FE812040
[APU] MMIO decode fail at RIP=00007FF784EF6223 offset=0x2000: F7 84 06 F0 1F FE
[CRASH] Access violation at RIP=0x7FF784EF6223, fault addr=0xFE812000 (read)
Xbox regs: eax=0xDEADC0DE ecx=0x00000000 edx=0x00000000
guest stack (return addresses, innermost first):
[esp+32  ] 0xDEADC0DE
Native stack (first 8 return addrs):
[0] RVA 0xBBEAB0
[KERNEL] Saving to C:\Users\samplePII\Saved Games\Third Age\private.img
[KERNEL] server \\share\samplePII
[FILE] loading /home/samplePII/from.iso
[FILE] data\samplePII\default.xbe
[CLIENT] Authorization: Bearer samplePII
[CLIENT] token=samplePII
[CLIENT] samplePII@example.org
[CLIENT] https://example.org/?password=samplePII
""");
    File.WriteAllText(native+".prev","previous game record");
    File.WriteAllText(kernel,"new kernel record\nUser profile: C:\\Users\\samplePII\\Games");
    File.WriteAllText(Path.Combine(root,"settings.json"),"samplePII");
    File.WriteAllText(Path.Combine(folder,"game-private.log"),"samplePII");
    File.WriteAllText(Path.Combine(folder,"kernel-private.log"),"samplePII");
    File.WriteAllText(Path.Combine(folder,"anything.dmp"),"samplePII");
    log.Write(@"Import failed at D:\path with spaces\samplePII.iso");
    log.Write("Launch mode=windowed, muted=true");
    log.EndGame(native,unchecked((int)0xc0000005));
    File.WriteAllText(kernel,"samplePII");
    using(var archive = ZipFile.OpenRead(log.Export())) {
        var text = string.Join("\n",archive.Entries.Select(e=> {
            using var reader = new StreamReader(e.Open());
            return reader.ReadToEnd();
        }));
        Check(archive.Entries.Count==5 && archive.Entries.All(e=>e.Name==e.FullName),"ZIP allowlist");
        Check(text.Contains("new kernel record") && !text.Contains("old kernel record"), "kernel snapshot survives replacement");
        Check(text.Contains("0xC0000005") && text.Contains("0xFE812000") && text.Contains("0xBBEAB0"),"exit status and PC details preserved");
        Check(text.Contains("game_rva=0x00B0746B read=0x00000000FE812040"),"native fatal summary retained");
        Check(text.Contains("windowed") && text.Contains("previous game record"),"launcher events and rolled native log");
        Check(!text.Contains("DEADC0DE") && !text.Contains("F7 84") && !text.Contains("guest stack"),"guest memory and instructions excluded");
        Check(!text.Contains("samplePII") && !text.Contains("Users") && !text.Contains(root),"private paths, settings and credentials excluded");
    }
    var repeated = log.BeginGame();
    Check(repeated != native,"unique per game");
    log.EndGame(repeated,0);
    Check(Directory.GetFiles(folder,"kernel-*.log").Count(f=>!f.Contains("private"))==1,"no stale kernel snapshot");
    for(int i=0;i<6;i++) {
        var round = new DiagnosticLog(root);
        var path = round.BeginGame();
        File.WriteAllText(path,"game "+i);
        File.WriteAllText(path+".prev","previous "+i);
        File.WriteAllText(kernel,"kernel "+new string('k',i+1));
        round.EndGame(path,i);
    }
    Check(new[]{"launcher-*.log","game-*.log","kernel-*.log","game-*.log.prev"}.All(p=>Directory.GetFiles(folder,p).Count(f=>!f.Contains("private"))<=5),"session rotation");
    Check(File.Exists(Path.Combine(folder,"game-private.log")),"unrelated files preserved");

    var limits = new DiagnosticLog(root);
    for (int i=0;i<300;i++) limits.Write(new string('x',1024)+" tail "+i);
    Check(Directory.GetFiles(folder,"launcher-*.log").All(p=>new FileInfo(p).Length<=256*1024),"bounded launcher output");
    var huge=limits.BeginGame();
    using(var w = File.CreateText(huge)) {
        w.WriteLine("oldest omitted");
        for(int i=0;i<8193;i++) w.WriteLine(new string('X',1024));
        w.WriteLine("latest game event");
    }
    File.Copy(huge,huge+".prev");
    limits.EndGame(huge,0);
    using var result=ZipFile.OpenRead(limits.Export());
    Check(result.Entries.Sum(e=>e.Length)<24*1024*1024 && result.Entries.Max(e=>e.Length)<=8*1024*1024,"export limits");
    var game = result.GetEntry(Path.GetFileName(huge))!;
    using var stream = new StreamReader(game.Open());
    string tail=stream.ReadToEnd();
    Check(!tail.Contains("oldest omitted") && tail.Contains("latest game event"),"native log tail retained");
} finally {
    Directory.Delete(root,true);
}
