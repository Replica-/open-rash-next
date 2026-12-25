# The FSR 1 shaders (src\platform\world3d\fsr1\upscale.hlsl) -> upscale_cso.h: compiled here, not when the game starts.  Run it after changing the .hlsl.
. "$PSScriptRoot\common.ps1"
$d = "$Src\platform\world3d\fsr1"; $fxc = (Get-ChildItem "C:\Program Files (x86)\Windows Kits\10\bin\*\x86\fxc.exe" | Select-Object -Last 1).FullName
$out = "/* made by scripts\make_fsr.ps1 from upscale.hlsl - do not edit */`n"
foreach ($s in @(@("vsup", "vs_5_0"), @("pseasu", "ps_5_0"), @("psrcas", "ps_5_0"))) {
    $t = "$env:TEMP\rr_$($s[0]).h"; & $fxc /nologo /O3 /Qstrip_debug /Qstrip_reflect /T $s[1] /E $s[0] /Vn "fsr_$($s[0])" /Fh $t "$d\upscale.hlsl" | Select-String "error"
    if ($LASTEXITCODE) { throw "fxc failed: $($s[0])" }
    $x = [IO.File]::ReadAllText($t); $out += "static " + ($x.Substring($x.IndexOf("const BYTE")) -replace "`r", "") + "`n" }
[IO.File]::WriteAllText("$d\upscale_cso.h", $out); "upscale_cso.h: $($out.Length) characters"
