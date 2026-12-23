# montage.ps1 -Files a.png,b.png -Labels "x,y" -Cols 3 -W 533 -H 300 [-Crop x,y,w,h] -Out out.png : labelled contact sheet of test pictures
param([string]$Files,[string]$Labels="",[int]$Cols=3,[int]$W=640,[int]$H=360,[string]$Crop="",[string]$Out)
Add-Type -AssemblyName System.Drawing
$f=$Files.Split(';'); $l=$Labels.Split(';'); $rows=[math]::Ceiling($f.Count/$Cols)
$b=New-Object System.Drawing.Bitmap ($W*$Cols),($H*$rows); $g=[System.Drawing.Graphics]::FromImage($b); $g.InterpolationMode='HighQualityBicubic'
$font=New-Object System.Drawing.Font 'Segoe UI',13
for($k=0;$k -lt $f.Count;$k++){
  $i=[System.Drawing.Image]::FromFile($f[$k]); $x=($k%$Cols)*$W; $y=[math]::Floor($k/$Cols)*$H
  if($Crop){ $c=$Crop.Split(','); $src=New-Object System.Drawing.Rectangle ([int]$c[0]),([int]$c[1]),([int]$c[2]),([int]$c[3]) } else { $src=New-Object System.Drawing.Rectangle 0,0,$i.Width,$i.Height }
  $g.DrawImage($i,(New-Object System.Drawing.Rectangle $x,$y,$W,$H),$src,[System.Drawing.GraphicsUnit]::Pixel); $i.Dispose()
  if($k -lt $l.Count -and $l[$k]){ $sz=$g.MeasureString($l[$k],$font); $g.FillRectangle([System.Drawing.Brushes]::Black,$x,$y,$sz.Width,$sz.Height); $g.DrawString($l[$k],$font,[System.Drawing.Brushes]::White,$x,$y) }
}
$b.Save($Out); $g.Dispose(); $b.Dispose()
