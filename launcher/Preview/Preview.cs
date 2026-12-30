using System.Windows;
using System.IO;
using ThirdAge.Launcher;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Controls;
class Preview {
 static void Capture(MainWindow w,string file,int width=972,int height=610) {
  w.Width=width;w.Height=height; var view=(FrameworkElement)w.Content;view.Measure(new Size(width,height));view.Arrange(new Rect(0,0,width,height));view.UpdateLayout();
  var img=new RenderTargetBitmap(width,height,96,96,PixelFormats.Pbgra32); img.Render(view);
  var png=new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(img));using var f=File.Create(file+".png");png.Save(f);
 }
 static void Press(Button b) => b.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
 [STAThread] static void Main(string[] args) {
  var app=new Application();
  var tmp=Directory.CreateTempSubdirectory("thirdage-preview-").FullName;
  var w=new MainWindow(tmp);
  if (w.Folder.Visibility!=Visibility.Visible || !w.Primary.Content.Equals("_Add ISO")) throw new Exception("initial state");
  if (!w.Intro.Text.Contains("complete portable package")) throw new Exception("missing toolchain guidance");
  var previewManifest = new { tag="v0.2.12", files=new Dictionary<string,string> {
      ["ThirdAgeLauncher.exe"] = new string('0',64) } };
  File.WriteAllText(Path.Combine(tmp,"thirdage-release.json"), System.Text.Json.JsonSerializer.Serialize(previewManifest));
  Directory.CreateDirectory(Path.Combine(tmp,"portable"));
  File.WriteAllText(Path.Combine(tmp,"portable","compile.py"),"");
  w=new MainWindow(tmp);
  if (!w.Intro.Text.Contains("Choose your Xbox ISO")) throw new Exception("packaged setup");
  string config=Path.Combine(tmp,"settings.json");
  if (w.DisplayMode!="windowed" || w.Windowed.IsChecked!=true || File.Exists(config)) throw new Exception("default mode");
  Capture(w,"setup");Capture(w,"compact",820,540);Capture(w,"tall",820,832);Press(w.SettingsButton);Capture(w,"settings");
  Capture(w,"settings-compact",820,540);
  w.Mute.IsChecked=false;w.Edges.IsChecked=false;
  w.Mute.RaiseEvent(new RoutedEventArgs(CheckBox.ClickEvent));
  w.Borderless.IsChecked=true;
  var w2=new MainWindow(tmp);
  if (w2.Mute.IsChecked!=false||w2.Edges.IsChecked!=false||w2.DisplayMode!="borderless") throw new Exception("persist");
  w.Fullscreen.IsChecked=true;
  if (new MainWindow(tmp).DisplayMode!="fullscreen") throw new Exception("fullscreen persistence");
  Capture(w,"settings-fullscreen",820,540);
  Press(w.Defaults);
  var defaults=new MainWindow(tmp);
  if (defaults.DisplayMode!="windowed"||defaults.Mute.IsChecked!=true||defaults.Edges.IsChecked!=true) throw new Exception("restore defaults");
  foreach (var extra in new[]{"", ",\"DisplayMode\":\"unsupported\"", ",\"DisplayMode\":null"}) {
   string original="{\"Mute\":false,\"Edges\":false"+extra+"}";
   File.WriteAllText(config,original);
   var old=new MainWindow(tmp);
   if (old.DisplayMode!="windowed"||old.Mute.IsChecked!=false||old.Edges.IsChecked!=false||File.ReadAllText(config)!=original) throw new Exception("legacy settings");
  }
  Environment.SetEnvironmentVariable("RECOMP_USB","0");
  Environment.SetEnvironmentVariable("THIRDAGE_DISPLAY_MODE","inherited");
  var analysisKeys = new[] { "THIRDAGE_SOFTWARE_RENDERER", "TA_UNCACHED_OPTIONS",
      "TA_SCREEN_OFF", "TA_DOWNSAMPLE_OFF", "TA_DXT5_OFF", "THIRDAGE_GP_SERVICE" };
  foreach (var key in analysisKeys) Environment.SetEnvironmentVariable(key,"1");
  var si=MainWindow.StartInfo(tmp,true,true); var alt=MainWindow.StartInfo(tmp,false,false);
  foreach (var key in analysisKeys)
   if (si.Environment.ContainsKey(key) || alt.Environment.ContainsKey(key)) throw new Exception("analysis setting reached Play: "+key);
  if (si.Environment["THIRDAGE_DISPLAY_MODE"]!="windowed" || MainWindow.StartInfo(tmp,true,true,"invalid").Environment["THIRDAGE_DISPLAY_MODE"]!="windowed") throw new Exception("default launch mode");
  foreach (var mode in new[]{"windowed","fullscreen","borderless"})
   if (MainWindow.StartInfo(tmp,true,true,mode).Environment["THIRDAGE_DISPLAY_MODE"]!=mode) throw new Exception("launch mode "+mode);
  if (si.RedirectStandardOutput || si.RedirectStandardError || si.Environment.ContainsKey("RECOMP_USB") || si.Environment["THIRDAGE_SAVE_DIR"]!=Path.Combine(tmp,"saves") || si.Environment["RECOMP_AUDIO_MUTE"]!="1" || si.Environment["RECOMP_NV2A_PROJECTIVE_EDGE_RULE"]!="1" || alt.Environment.ContainsKey("RECOMP_AUDIO_MUTE") ||alt.Environment.ContainsKey("RECOMP_NV2A_PROJECTIVE_EDGE_RULE")) throw new Exception("launch flags");
  var path=new DiagnosticLog(tmp).BeginGame();
  Environment.SetEnvironmentVariable("THIRDAGE_GAME_LOG","bad-inherited-test");
  if (path.Length==0||File.Exists(path)||MainWindow.StartInfo(tmp,true,true).Environment.ContainsKey("THIRDAGE_GAME_LOG")||
      MainWindow.StartInfo(tmp,true,true,"windowed",path).Environment["THIRDAGE_GAME_LOG"]!=path) throw new Exception("log launch flags");
  var w3=new MainWindow(args[0],new DiagnosticLog(tmp));
  if(w3.Folder.Visibility!=Visibility.Collapsed || !w3.Primary.Content.Equals("_Play")) throw new Exception("installed state");
  Capture(w3,"play");
  w3.CrashExport.Visibility=Visibility.Visible; Capture(w3,"crash");
  foreach (var file in Directory.GetFiles(Path.Combine(tmp,"logs"))) File.Delete(file);
  Directory.Delete(Path.Combine(tmp,"logs"));
  File.Delete(Path.Combine(tmp,"portable","compile.py")); Directory.Delete(Path.Combine(tmp,"portable"));
  File.Delete(Path.Combine(tmp,"thirdage-release.json"));
  File.Delete(Path.Combine(tmp,"settings.json")); Directory.Delete(tmp);
  Console.WriteLine("Setup, display modes, legacy settings, defaults, persistence, launch flags and local Play verified without game launch.");
 }
}
