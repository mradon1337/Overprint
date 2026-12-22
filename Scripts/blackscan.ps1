# Classifies every host_*.png: loading screen (flat dark blue background), black world (>40% of pixels black) or game.
param([string]$Dir="$PSScriptRoot\..\Saved\Shots",[string]$Prefix="host")
Add-Type -AssemblyName System.Drawing
Get-ChildItem $Dir -Filter "${Prefix}_*.png" | Sort-Object Name | ForEach-Object {
  $b = New-Object System.Drawing.Bitmap $_.FullName
  $n=0;$black=0;$load=0
  for($y=4;$y -lt $b.Height;$y+=24){ for($x=4;$x -lt $b.Width;$x+=24){ $c=$b.GetPixel($x,$y); $n++
    if($c.R -lt 4 -and $c.G -lt 4 -and $c.B -lt 4){$black++}
    if([math]::Abs($c.R-9) -le 4 -and [math]::Abs($c.G-12) -le 4 -and [math]::Abs($c.B-17) -le 5 -or ($c.R -le 16 -and $c.G -le 20 -and $c.B -le 28 -and $c.B -gt $c.R)){$load++} } }
  $b.Dispose()
  $k = if($load/$n -gt 0.6){"LOADING"} elseif($black/$n -gt 0.4){"BLACK-WORLD"} else {"game"}
  "{0} {1} black={2:P0} loadbg={3:P0}" -f $_.Name,$k,($black/$n),($load/$n)
}
