# Draws the recoil tables saved by the game (-OPRecoilDump, and once more with -OPRecoilOld for the grey "before" line).
# powershell -File Scripts/recoil_plot.ps1 -In <folder with the csv files> -Out <folder for the pictures>
param([string]$In, [string]$Out)
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force $Out | Out-Null
$inv = [Globalization.CultureInfo]::InvariantCulture
function Read-Table($f) { if (Test-Path $f) { Import-Csv $f | ForEach-Object { [pscustomobject]@{ W=$_.weapon; N=[int]$_.shot; X=[double]::Parse($_.yaw,$inv); Y=[double]::Parse($_.pitch,$inv); S=[double]::Parse($_.spread,$inv) } } } }
$new = Read-Table (Join-Path $In 'wzory_po.csv'); $old = Read-Table (Join-Path $In 'wzory_przed.csv')
$names = [ordered]@{ pistolet='Pistolet'; ciezki_pistolet="Ci$([char]0x119)$([char]0x17C)ki pistolet"; pm='Pistolet maszynowy'; karabin_cichy='Karabin cichy'; karabin_ciezki="Karabin ci$([char]0x119)$([char]0x17C)ki"; snajperka='Snajperka' }
foreach ($k in $names.Keys) {
	$P = @($new | Where-Object W -eq $k); $O = @($old | Where-Object W -eq $k | Select-Object -First $P.Count)
	$W = 1000; $H = 1300; $bmp = New-Object Drawing.Bitmap $W, $H; $g = [Drawing.Graphics]::FromImage($bmp); $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'
	$g.Clear([Drawing.Color]::FromArgb(250,250,252))
	$top = [Math]::Max(4, [Math]::Ceiling((@($P.Y) + @($O.Y) | Measure-Object -Maximum).Maximum + 0.6)); $sc = [Math]::Min(1090 / ($top + 0.8), 880 / 7.0); $x0 = 500; $y0 = 1200 - 0.6 * $sc
	$grid = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(222,224,232)), 1; $f = New-Object Drawing.Font 'Segoe UI', 13; $fb = New-Object Drawing.Font 'Segoe UI', 24, ([Drawing.FontStyle]::Bold); $fs = New-Object Drawing.Font 'Segoe UI', 11, ([Drawing.FontStyle]::Bold)
	$mut = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(110,112,130)); $ink = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(30,30,48))
	for ($d = 0; $d -le $top; $d++) { $y = $y0 - $d * $sc; $g.DrawLine($grid, 60, $y, 940, $y); $g.DrawString("$d$([char]0xB0)", $f, $mut, 18, $y - 12) }
	for ($d = -3; $d -le 3; $d++) { $x = $x0 + $d * $sc; if ($x -gt 60 -and $x -lt 940) { $g.DrawLine($grid, $x, 110, $x, 1200); $g.DrawString("$d$([char]0xB0)", $f, $mut, $x - 12, 1204) } }
	if ($O.Count) { $po = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(170,172,184)), 3; $po.DashStyle = 'Dash'; $pts = [Drawing.PointF[]]@($O | ForEach-Object { New-Object Drawing.PointF ($x0 + $_.X * $sc), ($y0 - $_.Y * $sc) }); $g.DrawLines($po, $pts) }
	$pts = [Drawing.PointF[]]@($P | ForEach-Object { New-Object Drawing.PointF ($x0 + $_.X * $sc), ($y0 - $_.Y * $sc) })
	$cone = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(26,214,120,20))
	for ($i = 0; $i -lt $P.Count - 1; $i++) { $r = $P[$i].S * $sc; $g.FillEllipse($cone, $pts[$i].X - $r, $pts[$i].Y - $r, 2 * $r, 2 * $r) }
	$g.DrawLines((New-Object Drawing.Pen ([Drawing.Color]::FromArgb(200,110,20)), 3), $pts)
	for ($i = 0; $i -lt $P.Count - 1; $i++) {
		$g.FillEllipse((New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(200,110,20))), $pts[$i].X - 6, $pts[$i].Y - 6, 12, 12)
		if ($P.Count -lt 16 -or $i -lt 9 -or ($i + 1) % 3 -eq 0) { $g.DrawString("$($i + 1)", $fs, $ink, $pts[$i].X + 8, $pts[$i].Y - 9) }
	}
	$g.DrawString($names[$k], $fb, $ink, 56, 18)
	$g.DrawString("numer = kolejny strza$([char]0x142); jasne ko$([char]0x142)a = rozrzut losowy; szara linia = v0.7.0", $f, $mut, 60, 68)
	$bmp.Save((Join-Path $Out "wzor_$k.png")); $g.Dispose(); $bmp.Dispose()
}
