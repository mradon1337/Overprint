# Contact sheet of effect pictures: fxsheet.ps1 -Names a,b -Cols 6 -Out sheet.png (names = file name stems in Saved/Shots without .png)
param([string]$NamesCsv,[int]$Cols=3,[string]$Out="fxsheet.png",[int]$W=640)
$Names=$NamesCsv.Split(","); Add-Type -AssemblyName System.Drawing
$H=[int]($W*9/16); $rows=[math]::Ceiling($Names.Count/$Cols)
$b=New-Object System.Drawing.Bitmap ($W*$Cols),($H*$rows); $g=[System.Drawing.Graphics]::FromImage($b); $g.InterpolationMode='HighQualityBicubic'
$f=New-Object System.Drawing.Font("Arial",13); $br=[System.Drawing.Brushes]::Yellow
for($k=0;$k -lt $Names.Count;$k++){ $p="$PSScriptRoot\..\Saved\Shots\$($Names[$k]).png"; $x=($k%$Cols)*$W; $y=[math]::Floor($k/$Cols)*$H
 if(Test-Path $p){ $i=[System.Drawing.Image]::FromFile($p); $g.DrawImage($i,$x,$y,$W,$H); $i.Dispose() }
 $g.DrawString($Names[$k].Replace("fx_",""),$f,$br,$x+4,$y+2) }
$b.Save(((Resolve-Path "$PSScriptRoot\..\Saved\Shots").Path + "\$Out")); $g.Dispose(); $b.Dispose()
