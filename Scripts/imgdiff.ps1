# Usage: Scripts/imgdiff.ps1 -Dir Saved/Shots -Res 1920x1080 -Base preset_high -Others aa_0,aa_1   (png: bench_<Res>_<name>.png)
# Prints mean absolute difference (0..255) and the share of pixels that differ by more than 4 levels.
param([string]$Dir="$PSScriptRoot\..\Saved\Shots",[string]$Res="1920x1080",[string]$Base="preset_high",[string]$Others,[int]$Thr=4)
Add-Type -TypeDefinition @"
using System; using System.Drawing; using System.Drawing.Imaging;
public static class OPDiff {
  public static string Run(string a, string b, int thr) {
    using (Bitmap A = new Bitmap(a)) using (Bitmap B = new Bitmap(b)) {
      if (A.Width != B.Width || A.Height != B.Height) return "size differs";
      Rectangle r = new Rectangle(0,0,A.Width,A.Height);
      BitmapData da = A.LockBits(r, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb), db = B.LockBits(r, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
      long sum = 0, cnt = 0, n = (long)A.Width * A.Height; int bytes = Math.Abs(da.Stride) * A.Height;
      byte[] pa = new byte[bytes], pb = new byte[bytes];
      System.Runtime.InteropServices.Marshal.Copy(da.Scan0, pa, 0, bytes); System.Runtime.InteropServices.Marshal.Copy(db.Scan0, pb, 0, bytes);
      A.UnlockBits(da); B.UnlockBits(db);
      for (int y = 0; y < A.Height; y++) { int o = y * da.Stride; for (int x = 0; x < A.Width; x++) { int i = o + x*4; int m = 0;
        for (int c = 0; c < 3; c++) { int d = Math.Abs(pa[i+c]-pb[i+c]); sum += d; if (d > m) m = d; } if (m > thr) cnt++; } }
      return String.Format("mean {0:F3}  changed>{1}: {2:F2} %", sum / (3.0*n), thr, 100.0*cnt/n);
    }
  }
}
"@ -ReferencedAssemblies System.Drawing
foreach($o in $Others.Split(',')){
  $a=Join-Path $Dir "bench_${Res}_$Base.png"; $b=Join-Path $Dir "bench_${Res}_$o.png"
  if(!(Test-Path $a) -or !(Test-Path $b)){ "{0,-14} missing file" -f $o; continue }
  "{0,-14} vs {1}: {2}" -f $o,$Base,[OPDiff]::Run($a,$b,$Thr)
}
