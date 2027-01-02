# The True 3D shaders compiled for the copies that go out (data\mod\shaders\*.cso; GitHub Sync and the releases send data\mod as a whole): the game reads them from there and compiles nothing itself -
# on a Steam Deck that took minutes of every first start after an update.  Made by the drawing dll itself (RR_MakeShaders: same names, same checksum); only the changed ones are compiled (about 15 s), else a second or two.
. "$PSScriptRoot\common.ps1"
$dir = "$PSScriptRoot\..\data\mod\shaders"; New-Item -ItemType Directory -Force $dir | Out-Null; $dir = (Resolve-Path $dir).Path
# (in a 32-bit PowerShell of its own: the dll is 32-bit; rundll32 did not run it)
$code = @'
param($sdl, $dir)
Set-Location $sdl
Add-Type -Namespace RR -Name Dll -MemberDefinition '[DllImport("kernel32",CharSet=CharSet.Ansi)] public static extern IntPtr LoadLibrary(string p); [DllImport("kernel32",CharSet=CharSet.Ansi)] public static extern IntPtr GetProcAddress(IntPtr h,string n); [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate void Make(IntPtr a,IntPtr b,[MarshalAs(UnmanagedType.LPStr)] string d,int s);'
[void][RR.Dll]::LoadLibrary("$sdl\SDL3.dll"); $h = [RR.Dll]::LoadLibrary("$sdl\rrddraw.dll")
$f = [Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer([RR.Dll]::GetProcAddress($h, "RR_MakeShaders"), [type]"RR.Dll+Make")
$f.Invoke([IntPtr]::Zero, [IntPtr]::Zero, $dir, 0)
'@
$tmp = "$Build\gen\make_shaders.ps1"; [IO.File]::WriteAllText($tmp, $code)
& "$env:WINDIR\SysWOW64\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File $tmp "$Build\sdl" $dir
$n = (Get-ChildItem $dir -Filter *.cso).Count; "shaders: $n of 15 in data\mod\shaders"; if ($n -lt 15) { Write-Warning "compiled shaders are missing: the Steam Deck would compile them itself" }
