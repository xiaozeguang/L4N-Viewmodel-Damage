param(
    [Parameter(Mandatory=$true)][string]$GameDirectory,
    [switch]$Verify
)
$ErrorActionPreference='Stop'
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install MSVC x86 first.' }
$version = (Get-Content -LiteralPath "$vs\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt" -Raw).Trim()
$vc = "$vs\VC\Tools\MSVC\$version"
$tools = "$vc\bin\Hostx64\x86"
$sdk = Join-Path $GameDirectory 'bin\neko\plugins'
$out = (New-Item -ItemType Directory -Force -Path "$PSScriptRoot\obj").FullName
if (!(Test-Path -LiteralPath "$sdk\l4n_plugin.h")) { throw 'L4N SDK header not found.' }
function New-ViewmodelImport([string]$Module,[string[]]$Names) {
    $path = "$out\$Module"
    @("LIBRARY $Module.dll",'EXPORTS')+$Names | Set-Content -LiteralPath "$path.def" -Encoding ascii
    & "$tools\lib.exe" /nologo /machine:x86 "/def:$path.def" "/out:$path.lib"
    if ($LASTEXITCODE) {throw "Library failed: $Module"}
    # MSVC x86 import objects for Win32 stdcall need IMPORT_OBJECT_NAME_UNDECORATE.
    $b=[IO.File]::ReadAllBytes("$path.lib")
    $n=0
    for ($i=8; $i+60 -le $b.Length; $i=$s+$size+($size%2)) {
        $size=[int][Text.Encoding]::ASCII.GetString($b,$i+48,10).Trim()
        $s=$i+60
        if ($size -lt 20 -or [BitConverter]::ToUInt32($b,$s) -ne 4294901760 -or
            [BitConverter]::ToUInt16($b,$s+6) -ne 0x14c) {continue}
        $sym=[Text.Encoding]::ASCII.GetString($b,$s+20,$size-20).Split([char]0)[0]
        if ($sym -match '@\d+$') {
            $b[$s+18]=($b[$s+18] -band 3) -bor 12
            $n++
        }
    }
    if ($n -ne @($Names -match '@\d+$').Count) {throw "Import mismatch: $Module"}
    [IO.File]::WriteAllBytes("$path.lib",$b)
}
New-ViewmodelImport kernel32 @('GetModuleHandleW@4','GetProcAddress@8','GetModuleFileNameW@12','GetCurrentThreadId@0',
    'GetTickCount@0','GetLocalTime@4','CreateFileW@28','CloseHandle@4','WriteFile@20','ExitProcess@4','LoadLibraryW@4','Sleep@4')
New-ViewmodelImport user32 @('SetTimer@16','KillTimer@8','wsprintfA','PeekMessageW@20','DispatchMessageW@4')
New-ViewmodelImport msvcrt @('_except_handler3','strcmp','memset','memcpy')
$common=@('/nologo','/std:c++20','/W4','/Brepro','/O2','/utf-8','/GR-','/GS-','/Zl','/Zc:threadSafeInit-',"/I$vc\include","/I$sdk")
$libs=@('/NODEFAULTLIB','/include:__load_config_used',"$out\kernel32.lib","$out\user32.lib","$out\msvcrt.lib","$vc\lib\x86\libvcruntime.lib","$vc\lib\x86\libcmt.lib")
& "$tools\cl.exe" @common /LD "$PSScriptRoot\L4NViewmodelDamage.cpp" "/Fo$out\plugin.obj" /link /ENTRY:Entry "/OUT:$out\L4NViewmodelDamage.dll" "/IMPLIB:$out\plugin.lib" @libs
if ($LASTEXITCODE) {throw 'Plugin build failed'}
if ($Verify) {
    # Tie the verified interface layout (notably IClientNetworkable) to these builds.
    $versions=@{
        'left4dead2\bin\client.dll'='4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d'
        'bin\engine.dll'='d451800729322f25bfc65d58a408edb4f4243a8ea8c26fabccbba4bc7ecc1db3'
        'bin\materialsystem.dll'='09fd324cd977d5d4e2a216ee831c07ff8b882efd024137c27de4155fbdfcf0ba'
    }
    foreach($item in $versions.GetEnumerator()) {
        $actual=(Get-FileHash -LiteralPath (Join-Path $GameDirectory $item.Key) -Algorithm SHA256).Hash
        if($actual -ne $item.Value) {throw "Recheck SDK layout: $($item.Key)"}
    }
    & "$tools\cl.exe" @common "$PSScriptRoot\Test.cpp" "/Fo$out\test.obj" /link /ENTRY:Tests /SUBSYSTEM:CONSOLE "/OUT:$out\Test.exe" @libs
    if ($LASTEXITCODE) {throw 'Test build failed'}
    Push-Location -LiteralPath $out
    try {
        & "$out\Test.exe"
        if ($LASTEXITCODE) {throw "Test failed: $LASTEXITCODE"}
        $tail=(Get-Content -LiteralPath "$out\L4NViewmodelDamage.log" -Tail 7) -join ' '
        if($tail -notmatch '0.6.0-test loaded.*TIMER_ARMED.*TICK_OK.*WAIT_MODULES') {throw 'Missing plugin callback in test log'}
        Write-Output 'Local player, thresholds, map changes, VMT readback, missing assets and x86 timer passed.'
    } finally {Pop-Location}
}
