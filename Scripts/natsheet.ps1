param([string]$Res,[string]$Names,[string]$Out,[int]$Cols=2)
Add-Type -AssemblyName System.Drawing
$W=960;$H=540;$ids=$Names.Split(',')
$rows=[math]::Ceiling($ids.Count/$Cols)
$b=New-Object System.Drawing.Bitmap ($W*$Cols),($H*$rows); $g=[System.Drawing.Graphics]::FromImage($b); $g.InterpolationMode='HighQualityBicubic'
for($k=0;$k -lt $ids.Count;$k++){ $p="$PSScriptRoot\..\Saved\Shots\nat_{0}_{1}.png" -f $Res,$ids[$k]; if(Test-Path $p){ $i=[System.Drawing.Image]::FromFile($p); $g.DrawImage($i,($k%$Cols)*$W,[math]::Floor($k/$Cols)*$H,$W,$H); $i.Dispose() } }
$b.Save(((Resolve-Path "$PSScriptRoot\..\Saved\Shots").Path + "\$Out")); $g.Dispose(); $b.Dispose()
