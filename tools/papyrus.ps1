param([string]$Skyrim='D:\SteamLibrary\steamapps\common\Skyrim Special Edition')
$root=Split-Path $PSScriptRoot -Parent
$source=Join-Path $Skyrim 'Data\Source\Scripts'
$localCompiler=Join-Path $root 'build/compiler'
New-Item -ItemType Directory -Force $localCompiler | Out-Null
Copy-Item -Path "$Skyrim\Papyrus Compiler\*" -Destination $localCompiler
Set-Content -LiteralPath "$localCompiler/PapyrusCompiler.exe.config" -Value '<configuration><startup useLegacyV2RuntimeActivationPolicy="true"><supportedRuntime version="v4.0"/></startup></configuration>'
foreach($scriptName in @('KineticRigNative')){
    & "$localCompiler\PapyrusCompiler.exe" "$root\papyrus\$scriptName.psc" "-i=$root\papyrus;$source" "-o=$root\build" "-f=$source\TESV_Papyrus_Flags.flg" -op
    if($LASTEXITCODE){throw "Papyrus compilation failed for $scriptName"}
}

# Add declarations for two SKSE methods to a private copy of the CK import.
# No game script is edited, compiled or shipped with the integration.
$compat="$root/build/3ba-scripts"
$imports="$root/build/3ba-imports"
New-Item -ItemType Directory -Force $compat,$imports | Out-Null
$form=Get-Content "$source/Form.psc" -Raw
foreach($method in @('UnregisterForAllKeys','UnregisterForCrosshairRef')){
    if($form -notmatch "Function\s+$method\s*\("){$form+=[Environment]::NewLine+"Function $method() Native"+[Environment]::NewLine}
}
Set-Content -Encoding ascii "$imports/Form.psc" $form
foreach($item in (Get-ChildItem "$root/papyrus/3BA" -Filter '*.psc')){
    & "$localCompiler/PapyrusCompiler.exe" $item.FullName "-i=$root/papyrus/3BA;$imports;$source" "-o=$compat" "-f=$source/TESV_Papyrus_Flags.flg" -op
    if($LASTEXITCODE){throw "Compilation failed for $item"}
}
