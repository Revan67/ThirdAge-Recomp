using System.Windows;
using System.Windows.Media;

namespace ThirdAge.Launcher;

// One original vector scene. Cache the drawing and scale it with the window.
public sealed class Landscape : FrameworkElement
{
    static readonly DrawingGroup Scene = Paint();
    static SolidColorBrush Ink(string value) => new((Color)ColorConverter.ConvertFromString("#"+value));
    static LinearGradientBrush Fade(string high,string low,int angle=90) => new(Ink(high).Color,Ink(low).Color,angle);
    static DrawingGroup Paint()
    {
        var group=new DrawingGroup();
        var r=new Random(29);
        using(var d=group.Open())
        {
            void Shape(string color,string path) => d.DrawGeometry(Ink(color),null,Geometry.Parse(path));
            void Rect(Brush b,double x,double y,double w,double h) => d.DrawRectangle(b,null,new Rect(x,y,w,h));
            void Hill(string color, double x,double y,double w,double h)
            {
                var g=new StreamGeometry();
                using(var c=g.Open())
                {
                    c.BeginFigure(new(x,y-h),true,true);
                    for(int i=1;i<=6;i++){
                        c.LineTo(new(x+w*i/6,y-h+i*h/6),true,false);
                        c.LineTo(new(x+w*i/12,y-h+i*h/6-h*.022),true,false);
                    }
                    for(int i=6;i>=1;i--){
                        c.LineTo(new(x-w*i/6,y-h+i*h/6),true,false);
                        c.LineTo(new(x-w*i/12,y-h+(i-1)*h/6),true,false);
                    }
                }
                d.DrawGeometry(Ink(color),null,g);
            }
            var sky=Fade("1D4553","F6CF86");
            sky.GradientStops.Add(new(Ink("8CACA6").Color,.42));
            sky.GradientStops.Add(new(Ink("E4CB94").Color,.70));
            Rect(sky,0,0,960,480);
            var sun=new Point(695,123);
            d.DrawEllipse(new RadialGradientBrush(Ink("CCFFD578").Color,Ink("00FFDA92").Color),null,sun,221,190);
            d.DrawEllipse(Ink("FFF1C1"),null,sun,49,49);
            for(int i=0;i<82;i++){
                var x=r.Next(960);var y=r.Next(202);
                d.DrawEllipse(Ink("88F9ECC3"),null,new Point(x,y),.8,.8);
            }
            for(int i=0;i<34;i++){
                var x=r.Next(430,980);var y=r.Next(98,205);
                d.DrawEllipse(Ink("18FFE1A7"),null,new Point(x,y),r.Next(12,107),r.Next(1,4));
            }
            Shape("8B9990","M220 280 L403 152 477 191 515 119 551 163 576 150 651 218 687 193 721 207 788 138 915 255 960 225 V480 H0 Z");
            Shape("CDD0AF","M441 186 L515 119 551 163 526 148 541 174 510 141 478 194 488 156 Z M549 169 L576 150 651 218 591 181 576 163 564 185 Z");
            Shape("526F73","M260 217 L418 132 456 166 490 134 536 212 566 224 600 263 673 294 720 280 960 223 V480 H0 Z");
            Shape("A3B1A3","M490 134 L536 212 510 189 513 216 480 169 440 206 Z M418 132 L456 166 442 182 418 151 389 183 Z");
            Shape("31515F","M570 324 L657 249 711 227 753 152 774 141 836 60 868 117 891 144 960 100 V480 H540 Z");
            Shape("A9B7AA","M589 309 L657 249 711 227 753 152 774 141 836 60 796 160 763 174 744 216 729 225 725 244 692 251 Z");
            Shape("F0E3BD","M701 250 L753 152 774 141 836 60 868 117 842 91 855 135 830 107 804 138 816 103 784 163 773 151 742 201 745 184 Z");
            Shape("617E81","M835 95 L864 151 868 142 901 180 880 166 902 218 872 180 881 225 Z M766 197 L787 165 824 132 793 184 775 186 758 238 733 258 Z");
            Shape("476672","M678 289 L795 220 826 176 840 201 904 149 952 76 960 71 V300 Z");
            Shape("CDD5BE","M885 186 L904 149 952 76 960 71 V115 L951 104 936 142 939 115 914 159 921 131 Z");
            var mist=Fade("00FFDFAC","F1D8A4"); Rect(mist,0,197,960,142);
            // Stone watchtowers along the wooded ridge.
            Shape("355659","M490 353 L605 323 703 306 751 261 810 253 865 222 960 213 V480 H470 Z");
            var stone=Ink("304E51");
            foreach(var t in new[]{(730,258,10),(743,244,13),(759,221,14),(778,239,9),(793,249,11)}){
                var (x,y,w)=t;
                Rect(stone,x,y,w,43);
                Rect(stone,x-1,y,w+2,4);
                Shape("263F48",$"M{x-2} {y} L{x+w/2} {y-w*2} {x+w+2} {y} Z");
                Rect(Ink("D4B477"),x+3,y+7,1.5,5);
                Rect(Ink("506B67"),x,y+4,2,31);
            }
            Rect(stone,736,258,66,17);
            Shape("1D4146","M0 256 Q275 200 417 271 T683 351 Q744 311 835 301 L960 230 V480 H0 Z");
            for(int i=0;i<190;i++){
                var x=r.Next(664,965);var h=r.Next(10,44);
                Hill("1E4146",x,361-(x-680)*.39+Math.Sin(x*.038)*7,h*.21,h);
            }
            Shape("14353C","M0 267 Q373 247 523 334 T808 361 L960 295 V480 H0 Z");
            Shape("728B80","M469 354 Q563 350 659 367 Q764 383 640 397 C575 406 654 427 779 480 H649 C513 431 520 414 608 393 Q713 373 469 354 Z");
            for(int i=0;i<156;i++){
                var x=r.Next(681,980);var h=r.Next(15,92);
                Hill("0F2D32",x,447-(x-680)*.34,h*.235,h);
            }
            Shape("0F2D32","M685 480 Q776 390 859 363 L960 306 V480 Z");
            for(int i=0;i<25;i++){
                var x=r.Next(829,986);var h=r.Next(82,240);Hill("0A2127",x,511-(x-850)*.48,h*.205,h);
            }
            for(int i=0;i<6;i++){
                var x=r.Next(520,613);var y=r.Next(80,139);
                d.DrawGeometry(null,new Pen(Ink("354E52"),1.35),Geometry.Parse($"M{x} {y} q4 -1 8 4 q2 -5 8 -6"));
            }
            var shade=Fade("F508181E","0008181E",0);
            shade.GradientStops.Add(new(Ink("DB08181E").Color,.33));
            shade.GradientStops.Add(new(Ink("2508181E").Color,.63));
            Rect(shade,0,0,960,480);
            Rect(Fade("0008181E","B208181E"),0,337,960,143);
        }
        group.Freeze();return group;
    }
    protected override void OnRender(DrawingContext dc)
    {
        dc.PushTransform(new ScaleTransform(ActualWidth/960,ActualHeight/480));
        dc.DrawDrawing(Scene);
        dc.Pop();
    }
}
