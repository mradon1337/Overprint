# Before/after sheets: powershell -File Scripts/lookcompose.ps1 -Before <dir> -After <dir> -Out <dir>
param([string]$Before, [string]$After, [string]$Out)
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force $Out | Out-Null
function Tile($g, $path, $x, $y, $w, $h, $label) {
  $img = [System.Drawing.Image]::FromFile($path)
  $g.DrawImage($img, $x, $y, $w, $h); $img.Dispose()
  $f = New-Object System.Drawing.Font('Segoe UI', 26, [System.Drawing.FontStyle]::Bold)
  $g.FillRectangle((New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(170,0,0,0))), $x + 10, $y + 10, 160, 54)
  $g.DrawString($label, $f, [System.Drawing.Brushes]::White, $x + 24, $y + 14)
}
$sheet = New-Object System.Drawing.Bitmap(3212, 2724)
$g = [System.Drawing.Graphics]::FromImage($sheet); $g.InterpolationMode = 'HighQualityBicubic'; $g.Clear([System.Drawing.Color]::Black)
$row = 0
foreach ($n in 'a','b','c') {
  Copy-Item "$Before/$n.png" "$Out/${n}_przed.png" -Force
  Copy-Item "$After/$n.png" "$Out/${n}_po.png" -Force
  Tile $g "$Before/$n.png" 0 ($row * 912) 1600 900 'PRZED'
  Tile $g "$After/$n.png" 1612 ($row * 912) 1600 900 'PO'
  $row++
}
$sheet.Save("$Out/przed_po.png", [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $sheet.Dispose()
