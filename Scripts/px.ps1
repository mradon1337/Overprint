param([string]$File,[string]$Pts)   # "x,y;x,y" -> mean linear luminance of a 21x21 patch
Add-Type -AssemblyName System.Drawing
$b=[System.Drawing.Bitmap]::FromFile((Resolve-Path $File))
foreach($p in $Pts.Split(';')){ $xy=$p.Split(','); $x=[int]$xy[0]; $y=[int]$xy[1]; $s=0;$n=0
 for($i=-10;$i -le 10;$i+=2){for($j=-10;$j -le 10;$j+=2){ $c=$b.GetPixel($x+$i,$y+$j); $l=0.2126*[math]::Pow($c.R/255,2.2)+0.7152*[math]::Pow($c.G/255,2.2)+0.0722*[math]::Pow($c.B/255,2.2); $s+=$l;$n++ }}
 "{0},{1}: {2:N3}" -f $x,$y,($s/$n) }
$b.Dispose()
