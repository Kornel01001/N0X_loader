param([string]$OutDir="$PSScriptRoot\build", [string]$SdkCache="$PSScriptRoot\.sdk", [switch]$Tests)
$ErrorActionPreference='Stop'
$OutDir=[IO.Path]::GetFullPath($OutDir)
$SdkCache=[IO.Path]::GetFullPath($SdkCache)
$vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$vs){ throw 'Install Visual Studio with MSVC C++ x64.' }
$vc=Join-Path $vs 'VC\Tools\MSVC'
$compiler=Get-ChildItem $vc -Directory | Sort-Object {[version]$_.Name} -Descending | Select-Object -First 1
$vc=$compiler.FullName
$kits=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Windows Kits\10'
$ver=Get-ChildItem "$kits\Include" -Directory -ErrorAction SilentlyContinue | Where-Object { (Test-Path "$($_.FullName)\um\dcomp.h") -and (Test-Path "$kits\Lib\$($_.Name)\um\x64\dcomp.lib") } | Sort-Object {[version]$_.Name} -Descending | Select-Object -First 1 -ExpandProperty Name
if($ver){
    $lib="$kits\Lib\$ver"
}else{
    $ProgressPreference='SilentlyContinue'
    $versions=@{
      'microsoft.windows.sdk.cpp'='1C8B332ABBA402808880DDBA4D70E663F834DED44CF4771A2C191E9485E7CDCD'
      'microsoft.windows.sdk.cpp.x64'='52BD17C63D3B6D268F385C358F34D0EB595B9C1DEB3273855ABD2EC5C095D132'
    }
    New-Item -ItemType Directory -Force $SdkCache | Out-Null
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    foreach($pkg in $versions.Keys){
        if(Test-Path "$SdkCache\$pkg\c"){continue}
        $zip="$SdkCache\$pkg.zip"
        $release="10.0.26100.9457"
        Invoke-WebRequest -UseBasicParsing "https://api.nuget.org/v3-flatcontainer/$pkg/$release/$pkg.$release.nupkg" -OutFile $zip
        if((Get-FileHash $zip).Hash -ne $versions[$pkg]){throw 'SDK archive checksum mismatch'}
        [IO.Compression.ZipFile]::ExtractToDirectory($zip,"$SdkCache\$pkg")
    }
    $ver='10.0.26100.0'
    $kits="$SdkCache\microsoft.windows.sdk.cpp\c"
    $lib="$SdkCache\microsoft.windows.sdk.cpp.x64\c"
}
$inc="$kits\Include\$ver"
New-Item $OutDir -ItemType Directory -Force | Out-Null
$oldPath,$oldInclude,$oldLib=$env:Path,$env:INCLUDE,$env:LIB
Push-Location $PSScriptRoot
try {
    $env:Path="$vc\bin\Hostx64\x64;$kits\bin\$ver\x64;$env:Path"
    $env:INCLUDE="$vc\include;$inc\ucrt;$inc\um;$inc\shared;$inc\winrt"
    $env:LIB="$vc\lib\x64;$lib\um\x64;$lib\ucrt\x64"
    & rc.exe /nologo /fo "$OutDir\app.res" app.rc
    if($LASTEXITCODE){throw 'Resource compilation failed'}
    $sources=@('main.cpp','ui.cpp','imgui\imgui.cpp','imgui\imgui_widgets.cpp','imgui\imgui_draw.cpp','imgui\imgui_tables.cpp','imgui\backends\imgui_impl_win32.cpp','imgui\backends\imgui_impl_dx11.cpp')
    $flags=@('/nologo','/std:c++20','/O2','/MT','/EHsc','/utf-8','/MP','/DNDEBUG','/DNOMINMAX','/DWIN32_LEAN_AND_MEAN','/DUNICODE','/D_UNICODE','/Iimgui','/Iimgui\backends')
    if($Tests){$flags+='/DNOX_TEST'}
    & cl.exe @flags "/Fo$OutDir\\" "/Fe$OutDir\N0X_loader.exe" @sources "$OutDir\app.res" /link /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF user32.lib gdi32.lib ole32.lib windowscodecs.lib d3d11.lib dxgi.lib dcomp.lib dwmapi.lib d3dcompiler.lib imm32.lib
    if($LASTEXITCODE){throw 'Build failed'}
}finally{
    Pop-Location
    $env:Path,$env:INCLUDE,$env:LIB=$oldPath,$oldInclude,$oldLib
}
