param([string]$Skyrim='D:\SteamLibrary\steamapps\common\Skyrim Special Edition',[string]$MeshMods='',[string]$Python='python')
$ErrorActionPreference='Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    & ./tools/prepare.ps1
    & ./tools/papyrus.ps1 -Skyrim $Skyrim
    $vs=& 'C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe' -latest -prerelease -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $cmake=Join-Path $vs 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
    # Isolate native objects from previous project locations and Papyrus staging.
    $native='build/native096'
    & $cmake -S . -B $native -G 'Visual Studio 18 2026' '-DCMAKE_SUPPRESS_REGENERATION=ON' '-DCMAKE_HAVE_LIBC_PTHREAD=0' '-DCMAKE_HAVE_PTHREADS_CREATE=0' '-DCMAKE_HAVE_PTHREAD_CREATE=0'
    if($LASTEXITCODE){throw 'Configuration failed'}
    & $cmake --build $native --config Release -- /m:1 /nr:false
    if($LASTEXITCODE){throw 'Build failed'}
    & "$native/Release/checks.exe"
    if($LASTEXITCODE){throw 'Solver tests failed'}
    & "$native/Release/checks.exe" --walk
    if($LASTEXITCODE){throw 'Walking tests failed'}
    if($MeshMods){
        & "$native/Release/checks.exe" --meshes $MeshMods
        if($LASTEXITCODE){throw 'Body mesh checks failed'}
    }
    & ./tools/package.ps1 -Python $Python -BinaryDir "$native/Release"
} finally { Pop-Location }
