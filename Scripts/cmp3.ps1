# Usage: cmp3.ps1 -Dir Saved/Cmp -Prefixes H,V,N -Idx 4,6 -Out x.png [-W 640]   rows = views, columns = prefixes (label in corner)
param([string]$Dir,[string]$Prefixes,[string]$Idx,[string]$Out,[int]$W=640)
Add-Type -AssemblyName System.Drawing
$pf=$Prefixes.Split(','); $ids=$Idx.Split(','); $H=[int]($W*9/16)
$b=New-Object System.Drawing.Bitmap ($W*$pf.Count),($H*$ids.Count); $g=[System.Drawing.Graphics]::FromImage($b); $g.InterpolationMode='HighQualityBicubic'
$f=New-Object System.Drawing.Font('Arial',16,[System.Drawing.FontStyle]::Bold)
for($r=0;$r -lt $ids.Count;$r++){ for($c=0;$c -lt $pf.Count;$c++){ $p=Join-Path $Dir ("{0}_{1}.png" -f $pf[$c],$ids[$r]); if(Test-Path $p){ $i=[System.Drawing.Image]::FromFile((Resolve-Path $p)); $g.DrawImage($i,$c*$W,$r*$H,$W,$H); $i.Dispose() }
 $g.DrawString(("{0} #{1}" -f $pf[$c],$ids[$r]),$f,[System.Drawing.Brushes]::Yellow,$c*$W+6,$r*$H+4) } }
$b.Save((Join-Path (Get-Location) $Out)); $g.Dispose(); $b.Dispose()
