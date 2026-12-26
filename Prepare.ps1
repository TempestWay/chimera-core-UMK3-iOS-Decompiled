param([string]$Source='D:\DOWNLOAD\UMK3-PC-0.8.6',[string]$IPA)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if(!$IPA){$IPA=Join-Path $Source 'Ultimate_Mortal_Kombat__3_1.2.59_ios_3.0.ipa'}
$IPA=(Resolve-Path -LiteralPath $IPA).Path
$hash=(Get-FileHash -LiteralPath $IPA).Hash
if($hash -ne '1EB978370EC912A9EF937B371FA6D41617CB5A838284D1522617BDFD1D134E0A'){throw 'Expected the verified UMK3 iOS 1.2.59 IPA'}
$key=(Get-FileHash bridge.h).Hash.Substring(0,12)+(Get-FileHash $PSCommandPath).Hash.Substring(0,6)
$cache="$PSScriptRoot\work\$key"
$runtime="$cache\UMK3-PC-0.8.6"
if(!(Test-Path "$cache\ready") -or !(Test-Path "$runtime\umk3-game64.exe")){
    $zip=Join-Path $Source 'UMK3-PC-0.8.6.zip'
    if((Get-FileHash $zip).Hash -ne 'B9EE53DC5106CE331893DD4BA63577C34624F755B6F9FB786040067BCF075FCC'){throw 'Unexpected PC 0.8.6 archive'}
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $stage="$cache-$([guid]::NewGuid().ToString('N').Substring(0,6))"
    [IO.Compression.ZipFile]::ExtractToDirectory($zip,$stage)
    $root="$stage\UMK3-PC-0.8.6"
    foreach($base in $root,"$root\launcher\bin\resources"){
        $main="$base\src\runtime\game_main.c"
        $code=[IO.File]::ReadAllText($main)
        if(!$code.Contains("acc += dt * fight_speed();")){throw "Unexpected game loop"}
        [IO.File]::WriteAllText($main,$code.Replace("acc += dt * fight_speed();","acc = 1.0 / 60.0;"))
        $file="$base\src\runtime\platform\win32_gl.c"
        $s=[IO.File]::ReadAllText($file)
        $s=$s.Replace('bool plat_poll(void)',([IO.File]::ReadAllText("$PSScriptRoot\bridge.h") + [Environment]::NewLine + 'bool plat_poll(void)'))
        $s=$s.Replace('rgl_present();','publish_frame(); rgl_present();')
        $s=$s.Replace('ok = SwapBuffers(g_dc) != FALSE;', 'publish_frame(); ok = SwapBuffers(g_dc) != FALSE;')
        $s=$s.Replace('return !g_quit;','if(!pad) next_input(); return !g_quit;')
        $s=$s.Replace('ShowWindow(g_wnd, SW_SHOW);','ShowWindow(g_wnd, SW_HIDE);')
        $s=$s.Replace('return g_focused;', 'return true;')
        [IO.File]::WriteAllText($file,$s)
    }
    Push-Location $root
    try {
        & .\build-game.cmd $IPA --arch x64 | Out-Host
        if($LASTEXITCODE -or !(Test-Path umk3-game64.exe)){throw 'x64 build failed'}
    } finally {Pop-Location}
    Set-Content "$stage\ready" $hash
    Move-Item -LiteralPath $stage -Destination $cache
}
$runtime


