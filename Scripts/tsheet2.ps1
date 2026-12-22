param([string]$Idx,[string]$Out,[int]$Cols=2,[string]$Dir='Shots')
Add-Type -AssemblyName System.Drawing
$W=960;$H=540;$ids=$Idx.Split(',')
$rows=[math]::Ceiling($ids.Count/$Cols)
$b=New-Object System.Drawing.Bitmap ($W*$Cols),($H*$rows); $g=[System.Drawing.Graphics]::FromImage($b); $g.InterpolationMode='HighQualityBicubic'
for($k=0;$k -lt $ids.Count;$k++){ $f=Get-ChildItem "$PSScriptRoot\..\Saved\$Dir" -Filter ("tour_{0:00}_*.png" -f [int]$ids[$k]) | Select-Object -First 1; if($f){ $i=[System.Drawing.Image]::FromFile($f.FullName); $g.DrawImage($i,($k%$Cols)*$W,[math]::Floor($k/$Cols)*$H,$W,$H); $i.Dispose() } }
$b.Save(((Resolve-Path "$PSScriptRoot\..\Saved\$Dir").Path + "\$Out")); $g.Dispose(); $b.Dispose()
