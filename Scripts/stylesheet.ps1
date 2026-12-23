# Contact sheet: powershell -File Scripts/stylesheet.ps1 -Files a.png,b.png -Out s.png [-Cols 2] [-W 960] [-Title "..."] [-Swatches "R;G;B;label|..."]
param([string]$Files, [string]$Out, [int]$Cols = 2, [int]$W = 960, [string]$Title = '', [string]$Swatches = '')
Add-Type -AssemblyName System.Drawing
$list = $Files -split ','
$h = [int]($W * 9 / 16); $top = 0; if ($Title) { $top = 56 }; $bot = 0; if ($Swatches) { $bot = 90 }
$rows = [math]::Ceiling($list.Count / $Cols)
$bmp = New-Object System.Drawing.Bitmap ([int]($W * $Cols)), ([int]($top + $h * $rows + $bot))
$g = [System.Drawing.Graphics]::FromImage($bmp); $g.InterpolationMode = 'HighQualityBicubic'; $g.TextRenderingHint = 'AntiAlias'
$g.Clear([System.Drawing.Color]::FromArgb(18, 20, 26))
$f = New-Object System.Drawing.Font 'Segoe UI', 24; $fs = New-Object System.Drawing.Font 'Segoe UI', 12
if ($Title) { $g.DrawString($Title, $f, [System.Drawing.Brushes]::White, 14, 6) }
for ($i = 0; $i -lt $list.Count; $i++) {
  $img = [System.Drawing.Image]::FromFile((Resolve-Path $list[$i]).Path)
  $g.DrawImage($img, [int](($i % $Cols) * $W), [int]($top + [math]::Floor($i / $Cols) * $h), $W, $h); $img.Dispose()
}
if ($Swatches) {
  $x = 14; $y = $top + $h * $rows + 10
  foreach ($s in ($Swatches -split '\|')) {
    $p = $s -split ';'
    $c = [System.Drawing.Color]::FromArgb([int]([double]$p[0] * 255), [int]([double]$p[1] * 255), [int]([double]$p[2] * 255))
    $g.FillRectangle((New-Object System.Drawing.SolidBrush $c), $x, $y, 150, 46)
    $g.DrawString($p[3], $fs, [System.Drawing.Brushes]::White, $x, $y + 50); $x += 164
  }
}
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose()
