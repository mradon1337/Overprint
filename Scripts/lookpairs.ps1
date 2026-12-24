# before | after pairs at full size plus the separate pictures: Scripts/lookpairs.ps1 -Old base -New v11 -Out D:\...\wyglad2 [-Names a,b] [-Pre enemy_]
param([string]$Old,[string]$New,[string]$Out,[string]$Names='a,b,c,na_spawn_a,na_targ_n,v_siteB_def,na_along_e,c_plac',[string]$Pre='')
Add-Type -AssemblyName System.Drawing
$L=Join-Path $PSScriptRoot '..\Saved\Look'; New-Item -ItemType Directory -Force $Out | Out-Null
foreach($n in $Names.Split(',')){
  $A=[System.Drawing.Image]::FromFile((Resolve-Path "$L\$Old\$n.png")); $B=[System.Drawing.Image]::FromFile((Resolve-Path "$L\$New\$n.png"))
  $S=New-Object System.Drawing.Bitmap ($A.Width+$B.Width+16),$A.Height; $G=[System.Drawing.Graphics]::FromImage($S)
  $G.DrawImage($A,0,0,$A.Width,$A.Height); $G.DrawImage($B,$A.Width+16,0,$B.Width,$B.Height)
  $S.Save("$Out\$Pre${n}_para.png"); $G.Dispose(); $S.Dispose(); $A.Dispose(); $B.Dispose()
  Copy-Item "$L\$Old\$n.png" "$Out\$Pre${n}_przed.png"; Copy-Item "$L\$New\$n.png" "$Out\$Pre${n}_po.png"
}
