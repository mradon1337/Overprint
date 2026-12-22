param([string]$Dir,[string]$Idx,[string]$Out,[int]$W=800,[int]$H=450,[int]$Cols=2)
Add-Type -AssemblyName System.Drawing
$ids=$Idx.Split(','); $rows=[math]::Ceiling($ids.Count/$Cols)
$b=New-Object System.Drawing.Bitmap ($W*$Cols),($H*$rows); $g=[System.Drawing.Graphics]::FromImage($b); $g.InterpolationMode='HighQualityBicubic'
for($k=0;$k -lt $ids.Count;$k++){ $p=Join-Path $Dir ("host_{0:d3}.png" -f [int]$ids[$k]); if(Test-Path $p){ $i=[System.Drawing.Image]::FromFile($p); $g.DrawImage($i,($k%$Cols)*$W,[math]::Floor($k/$Cols)*$H,$W,$H); $i.Dispose() } }
$b.Save($Out); $g.Dispose(); $b.Dispose()
