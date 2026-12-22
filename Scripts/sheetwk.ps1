# powershell -File Scripts/sheetwk.ps1 -Out sheet.png -W 960 -Files a.png,b.png,c.png,d.png   (2 columns)
param([string]$Out, [int]$W = 960, [string]$Files)
Add-Type -AssemblyName System.Drawing
$ims = ($Files -split ",") | ForEach-Object { [System.Drawing.Image]::FromFile((Resolve-Path $_).Path) }
$h = [int]($ims[0].Height * $W / $ims[0].Width); $rows = [math]::Ceiling($ims.Count / 2)
$bmp = New-Object System.Drawing.Bitmap (2 * $W), ($rows * $h)
$g = [System.Drawing.Graphics]::FromImage($bmp); $g.InterpolationMode = 'HighQualityBicubic'
for ($i = 0; $i -lt $ims.Count; $i++) { $g.DrawImage($ims[$i], ($i % 2) * $W, [math]::Floor($i / 2) * $h, $W, $h) }
$bmp.Save((Join-Path (Get-Location) $Out), [System.Drawing.Imaging.ImageFormat]::Png)
