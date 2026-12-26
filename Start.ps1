param([switch]$Test,[ValidateSet("vulkan","opengl","d3d12")][string]$Renderer="opengl",[ValidateSet("original","enhanced")][string]$Graphics="original",[ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Project='UMK3',[string]$Source='D:\DOWNLOAD\UMK3-PC-0.8.6',[string]$IPA)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$ch='H:\EMULADORES\chimera Nightly 2026-12-12 (414da0c9)'
if(!(Select-String -LiteralPath "$ch\BUILD.txt" -SimpleMatch '414da0c9bec8a994f3ed41e0c2044f04c3d8afdb')){throw 'Chimera 414da0c9 required'}
if(!$IPA){$IPA=Join-Path $Source 'Ultimate_Mortal_Kombat__3_1.2.59_ios_3.0.ipa'}
$IPA=(Resolve-Path -LiteralPath $IPA).Path
$core='UMK3-iOS-Decompiled.chimeraCore'
$lock=New-Object Threading.Mutex($false,'Local\UMK3IOS086')
if(!$lock.WaitOne(0)){throw 'UMK3 already running'}
try {
    $runtime= & .\Prepare.ps1 -Source $Source -IPA $IPA
    $localIPA=Join-Path $PSScriptRoot (Split-Path $IPA -Leaf)
    if(!(Test-Path -LiteralPath $localIPA)){Copy-Item -LiteralPath $IPA -Destination $localIPA}
    if((Get-FileHash -LiteralPath $localIPA).Hash -ne (Get-FileHash -LiteralPath $IPA).Hash){throw "Local IPA differs"}
    $file="$Project.chimeraProject"
    if(!(Test-Path $file)){
        & "$ch\bin\chimera-run.exe" --new-project $file $core --file "rom=$localIPA"
        if($LASTEXITCODE){throw 'Cannot create project'}
    }
    $env:UMK_SESSION=[guid]::NewGuid().ToString('N')
    $env:UMK_TEST=$null
    $opts="--project $file --core $core --play --lua UMK3.lua --config UMKSettings.json"
    if($Test){
        $env:UMK_TEST="$PSScriptRoot\frames.log"
        $opts+=' --measure 100 --screenshot test.png'
    }
    @"
width=960
height=540
fullscreen=0
borderless=0
aspect=16:9
widescreen=1
renderer=$Renderer
vsync=0
discord=0
skip_intro=1
buttons=6
hide_controls=1
graphics_preset=$Graphics
account_asked=1
seen_version=0.8.6
pad=off
p2pad=off
arch=x64
music_volume=0
sfx_volume=100
"@ | Set-Content "$runtime\umk3.ini" -Encoding ascii
    $prefix="Local\UMK3_$($env:UMK_SESSION)_"
    $pad=[IO.MemoryMappedFiles.MemoryMappedFile]::CreateNew($prefix+"pad",8)
    $video=[IO.MemoryMappedFiles.MemoryMappedFile]::CreateNew($prefix+"video",2073604)
    $game=Start-Process "$runtime\umk3-game64.exe" -WorkingDirectory $runtime -WindowStyle Hidden -PassThru -RedirectStandardOutput "$PSScriptRoot\game.log" -RedirectStandardError "$PSScriptRoot\err.log"
    $app=Start-Process "$ch\chimera.exe" -WorkingDirectory $PSScriptRoot -ArgumentList $opts -PassThru -RedirectStandardOutput "$PSScriptRoot\app.log" -RedirectStandardError "$PSScriptRoot\app-err.log"
    $timer=[Diagnostics.Stopwatch]::StartNew()
    $reader=$video.CreateViewAccessor(0,4)
    $first=$false
    Write-Host "UMK3 | Aguardando video do jogo x64..."
    while(!$app.WaitForExit(250)){
        if(!$first -and $reader.ReadUInt32(0) -gt 0){
            $first=$true
            Write-Host "UMK3 | Video conectado."
        }
        if($game.HasExited){throw "UMK3 exited $($game.ExitCode)"}
        if($Test -and $timer.Elapsed.TotalSeconds -gt 240){throw 'Test timeout'}
    }
    if($app.ExitCode){throw "Chimera exited $($app.ExitCode)"}
    if($Test){
        $trace=Get-Content -LiteralPath "$PSScriptRoot\frames.log"
        if($trace -notcontains "buttons 8192" -or $trace -notcontains "buttons 524288" -or !($trace -match " 480$")){
            throw "Test incomplete. Check frames.log and game.log."
        }
    }
} finally {
    if($Test -and $app -and !$app.HasExited){$app.Kill()}
    if($game -and !$game.HasExited){$game.Kill()}
    if($reader){$reader.Dispose()}
    if($pad){$pad.Dispose()}
    if($video){$video.Dispose()}
    $lock.ReleaseMutex()
    $lock.Dispose()
}
