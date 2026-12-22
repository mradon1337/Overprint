param([string]$Prefix,[string]$Idx,[string]$Out)
Add-Type -AssemblyName System.Drawing
$W=800;$H=450;$ids=$Idx.Split(',')
$rows=[math]::Ceiling($ids.Count/2)
$b=New-Object System.Drawing.Bitmap ($W*2),($H*$rows); $g=[System.Drawing.Graphics]::FromImage($b); $g.InterpolationMode='HighQualityBicubic'
for($k=0;$k -lt $ids.Count;$k++){ $p="D:\Overprint\Saved\Wk_postacie\Saved\Shots\{0}_{1:d3}.png" -f $Prefix,[int]$ids[$k]; if(Test-Path $p){ $i=[System.Drawing.Image]::FromFile($p); $g.DrawImage($i,($k%2)*$W,[math]::Floor($k/2)*$H,$W,$H); $i.Dispose() } }
$b.Save("D:\Overprint\Saved\Wk_postacie\Saved\Shots\$Out"); $g.Dispose(); $b.Dispose()
