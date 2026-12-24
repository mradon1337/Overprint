# Numbers for the look pictures: Scripts/lookstat.ps1 dark <tags,>  (share of nearly black / rosy pixels of the 8 views) | flick <tag> (mean and p99 change of the paving between camera shifts)
param([string]$Mode,[string]$Tags)
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;using System.Drawing;using System.Drawing.Imaging;using System.Runtime.InteropServices;
public static class LS{
 static byte[] L(string f,out int w,out int h){using(var b=new Bitmap(f)){w=b.Width;h=b.Height;var d=b.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);var a=new byte[w*h*4];Marshal.Copy(d.Scan0,a,0,a.Length);b.UnlockBits(d);return a;}}
 static double Y(byte[] a,int i){return 0.11*a[i]+0.59*a[i+1]+0.30*a[i+2];}
 public static string Dark(string f){int w,h;var a=L(f,out w,out h);double n=w*h,k=0,k2=0,r=0;for(int i=0;i<a.Length;i+=4){double y=Y(a,i);if(y<18)k++;if(y<10)k2++;if(Math.Min(a[i+2],a[i])-a[i+1]>12&&a[i+2]>60&&a[i+2]>a[i]*0.8)r++;}return string.Format("<18 {0:F1}% <10 {1:F1}% rosy {2:F2}%",100*k/n,100*k2/n,100*r/n);}
 public static string Diff(string f,string g,int x0,int y0,int x1,int y1){int w,h;var a=L(f,out w,out h);var b=L(g,out w,out h);var H=new int[256];double s=0;int n=0;for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){int i=(y*w+x)*4;double d=Math.Abs(Y(a,i)-Y(b,i));s+=d;H[(int)d]++;n++;}int c=0,p=255;for(;p>0;p--){c+=H[p];if(c>n*0.01)break;}int big=0;for(int j=12;j<256;j++)big+=H[j];return string.Format("mean {0:F2} p99 {1} >=12: {2:F2}%",s/n,p,100.0*big/n);}
 public static string Avg(string f,int cx,int cy){int w,h;var a=L(f,out w,out h);double r=0,g=0,b=0;int n=0;for(int y=cy-30;y<cy+30;y++)for(int x=cx-60;x<cx+60;x++){int i=(y*w+x)*4;b+=a[i];g+=a[i+1];r+=a[i+2];n++;}return string.Format("{0:F0} {1:F0} {2:F0}",r/n,g/n,b/n);}
}
'@
$R=(Resolve-Path "$PSScriptRoot\..\Saved\Look").Path
foreach($t in $Tags.Split(',')){
 if($Mode -eq 'dark'){ foreach($n in 'a','b','c','na_spawn_a','na_targ_n','v_siteB_def','na_along_e','c_plac'){ "$t $n $([LS]::Dark("$R\$t\$n.png"))" } }
 if($Mode -eq 'flick'){ foreach($q in @('e0','e1',1300,1080,2200,1430),@('e0','e2',1300,1080,2200,1430),@('w0','w1',850,900,1950,1400),@('w0','w2',850,900,1950,1400)){ "$t $($q[0])-$($q[1]) $([LS]::Diff("$R\$t\$($q[0]).png","$R\$t\$($q[1]).png",$q[2],$q[3],$q[4],$q[5]))" } }
 if($Mode -eq 'avg'){ foreach($q in @('na_along_e',2100,1250),@('na_along_e',1950,1050),@('c_plac',900,1150),@('c_plac',1500,1300),@('b',1900,1000),@('b',2000,1330),@('c',800,1240),@('c',1900,1240),@('na_targ_n',2300,950),@('v_siteB_def',2300,960),@('v_siteB_def',2200,1050),@('na_along_e',1660,1220)){ "$t $($q -join ',') $([LS]::Avg("$R\$t\$($q[0]).png",$q[1],$q[2]))" } }
}
