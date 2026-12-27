param([string]$BinaryDir='build/roadmap/Release',[string]$Python='python')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    $bin=(Resolve-Path $BinaryDir).Path
    $stage=Join-Path $root ('build/package-'+[guid]::NewGuid().ToString('N'))
    foreach($dir in @('core/SKSE/Plugins','core/KineticRig','core/Scripts','fomod')){
        New-Item -ItemType Directory -Force "$stage/$dir" | Out-Null
    }
    $out=Join-Path $root 'dist/0.9.15-Bundle'
    New-Item -ItemType Directory -Force $out | Out-Null
    Copy-Item "$bin/KineticRig.dll" "$stage/core/SKSE/Plugins"
    & $Python tests/loader.py "$stage/core/SKSE/Plugins/KineticRig.dll"
    if($LASTEXITCODE){throw 'Plugin version or runtime query failed'}
    & $Python tests/startup.py "$bin/loader_fixture.dll"
    if($LASTEXITCODE){throw 'Startup test failed'}
    & "$bin/vr_checks.exe"
    if($LASTEXITCODE){throw 'VR panel test failed'}
    & "$bin/vr_checks.exe" --native
    if($LASTEXITCODE){throw 'VR panel with Native 3BA test failed'}
    if((Get-Item build/KineticRigNative.pex).LastWriteTimeUtc -lt (Get-Item papyrus/KineticRigNative.psc).LastWriteTimeUtc){throw 'Recompile KineticRigNative before packaging'}
    Copy-Item build/KineticRigNative.pex "$stage/core/Scripts"
    New-Item -ItemType Directory -Force "$stage/native/Scripts" | Out-Null
    foreach($src in (Get-ChildItem papyrus/3BA/*.psc)){
        $pex=Get-Item "build/3ba-scripts/$($src.BaseName).pex"
        if($pex.LastWriteTimeUtc -lt $src.LastWriteTimeUtc){throw "Recompile $src before packaging"}
        Copy-Item -LiteralPath $pex.FullName -Destination "$stage/native/Scripts"
    }
    & "$bin/bridge_tests.exe"
    if($LASTEXITCODE){throw "Native bridge tests failed"}
    & "$bin/checks.exe" --import
    if($LASTEXITCODE){throw "CBPC import tests failed"}
    & "$bin/checks.exe" --regional
    if($LASTEXITCODE){throw "Regional assignments and co-save tests failed"}
    & "$bin/checks.exe" --maintenance
    if($LASTEXITCODE){throw "Shortcuts, reset scheduling, backups or SMP tests failed"}
    & $Python tests/smp_lab.py
    if($LASTEXITCODE){throw "SMP lab fixtures failed"}
    Copy-Item tools/himbo.py,tools/smp_lab.py,migration/SmpStock.json "$stage/core/KineticRig"
    Copy-Item licenses "$stage/core/KineticRig" -Recurse
    Copy-Item examples "$stage/core/KineticRig/Examples" -Recurse
    Copy-Item LICENSE,PRESETS.txt "$stage/core/KineticRig"
    New-Item -ItemType Directory -Force "$stage/core/KineticRig/benchmarks" | Out-Null
    Copy-Item benchmarks/CROWD-0.9.15.md,benchmarks/CROWD-0.9.15.csv "$stage/core/KineticRig/benchmarks"
    Copy-Item README.md,REFERENCE.md,PHYSICS-099.md,ROADMAP-0913.md,REGIONAL-PRESETS.md,CBPC-IMPORT.md,VALIDATION.md,PROFILES.md,NATIVE-3BA.md,SCRIPT-AUDIT.md,MOTION-PREVIEW.md,SOS-TNG.md "$stage/core/KineticRig"
    New-Item -ItemType Directory -Force "$stage/core/SKSE/Plugins/KineticRig/Rigs" | Out-Null
    Copy-Item presets "$stage/core/SKSE/Plugins/KineticRig/Presets" -Recurse
    Copy-Item profiles/* "$stage/core/SKSE/Plugins/KineticRig/Rigs"
    Copy-Item assignments "$stage/core/SKSE/Plugins/KineticRig/Assignments" -Recurse
    Copy-Item migration "$stage/core/SKSE/Plugins/KineticRig/Migration" -Recurse
    Copy-Item settings/KineticRig.ini "$stage/core/SKSE/Plugins/KineticRig/Defaults.ini"
    @"
<config xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:noNamespaceSchemaLocation="http://qconsulting.ca/fo3/ModConfig5.0.xsd">
<moduleName>Kinetic Rig 0.9.15</moduleName>
</config>
"@ | Set-Content "$stage/fomod/ModuleConfig.xml" -Encoding utf8
    '<fomod><Name>Kinetic Rig</Name><Author>Kinetic Rig contributors</Author><Version>0.9.15</Version><Description>CPU secondary motion and contacts for Skyrim SKSE</Description></fomod>' | Set-Content "$stage/fomod/info.xml"
    & $Python tools/tune_3ba.py $stage
    if($LASTEXITCODE){throw 'Motion installer generation failed'}
    $schema=Join-Path $root 'external/ModConfig5.0-base.xsd'
    if(!(Test-Path $schema)){Invoke-WebRequest 'https://qconsulting.ca/gemm/ModConfig5.0.xsd' -OutFile $schema}
    if((Get-FileHash $schema).Hash -ne '2E57ED50807EC7C26A249091E94172E703E8FA4801C1FBFD77C370FD5F7DDA85'){throw 'Invalid schema'}
    $xml=[xml](Get-Content "$stage/fomod/ModuleConfig.xml" -Raw)
    $xml.XmlResolver=$null
    [void]$xml.Schemas.Add($null,$schema)
    $xml.Validate($null)
    $archive=Join-Path $out 'KineticRig-0.9.15-FOMOD.zip'
    Compress-Archive "$stage/*" $archive -Force
    & ./tests/fomod.ps1 -Archive $archive
    $zip=[IO.Compression.ZipFile]::OpenRead($archive)
    try {
        $payload=@{}
        foreach($e in $zip.Entries){$payload[$e.FullName.Replace('\','/')]=$e}
        if(!$payload['core/SKSE/Plugins/KineticRig.dll'] -or ($payload.Keys | Where-Object {$_ -match 'cbp.*\.pex|cbp\.dll|\.psc$|\.esp$'})){throw 'Bad plugin layout'}
        if($xml.SelectNodes('//plugin').Count -ne 79){throw 'Unexpected installer choices'}
        if($xml.config.requiredInstallFiles){throw 'All files must be scoped to an install mode'}
        if($payload.Keys | Where-Object {$_ -match 'SKSE/Plugins/(KineticRig\.ini|KineticRig/User\.ini)$'}){throw 'Personal settings must never ship'}
        foreach($name in @('SKSE/Plugins/KineticRig/Migration/Stock.txt','Scripts/KineticRigNative.pex','SKSE/Plugins/KineticRig/Rigs/12-SOS-TNG.ini','SKSE/Plugins/KineticRig/Rigs/10-3BA.ini','SKSE/Plugins/KineticRig/Rigs/10-UBE.ini','SKSE/Plugins/KineticRig/Rigs/10-Generic.ini','SKSE/Plugins/KineticRig/Rigs/10-BHUNP.ini','SKSE/Plugins/KineticRig/Rigs/10-HIMBO.ini','SKSE/Plugins/KineticRig/Rigs/00-Contact.ini','SKSE/Plugins/KineticRig/Presets/Medium.ini','SKSE/Plugins/KineticRig/Assignments/00-Armor.ini','SKSE/Plugins/KineticRig/Presets/Gentle.ini','SKSE/Plugins/KineticRig/Presets/Firm.ini','SKSE/Plugins/KineticRig/Assignments/10-Examples.ini')){
            if(!$payload["core/$name"]){throw "Missing required $name"}
        }
        $r=[IO.StreamReader]::new($payload['core/SKSE/Plugins/KineticRig/Defaults.ini'].Open())
        try {$ini=$r.ReadToEnd()} finally {$r.Dispose()}
        if($ini -ne (Get-Content settings/KineticRig.ini -Raw) -or !$ini.Contains('[Physics]') -or !$ini.Contains('[Population]')){throw 'Invalid CPU configuration'}
        foreach($key in @('Actors=256','CombatActors=256','Asynchronous=1','DynamicBudget=1','BatchBranches=1','SleepIdle=1','MediumHz=30','FarHz=15','BehindHz=10','ClothMediumHz=30','ClothFarHz=15','ClothBehindHz=10','FarContacts=0','AttachmentBudget=1536','InspectionUs=200','MeshMultiplier=3','SBPAuto=1','SBPNPCs=0','RotateHistory=1','LengthTolerancePercent=12','MaxRotationDegrees=12','ResetRotationDegrees=75','ResetDistance=32','RecoveryMs=100','AsyncRotationDegrees=30')){
            if($key -notin ($ini -split '\r?\n')){throw "Bad default $key"}
        }
        foreach($pair in @(@('core/Scripts/KineticRigNative.pex','build/KineticRigNative.pex'),@('core/SKSE/Plugins/KineticRig.dll',"$bin/KineticRig.dll"))){
            $stream=$payload[$pair[0]].Open()
            try {if((Get-FileHash -InputStream $stream).Hash -ne (Get-FileHash $pair[1]).Hash){throw "Binary mismatch $pair"}}
            finally {$stream.Dispose()}
        }
        if($payload.Keys | Where-Object {$_ -match '/Rigs/40-(Clothes|Heavy|Light)\.ini$'}){throw 'Legacy armor tuning would overwrite presets'}
        foreach($file in @('Assignments/00-Armor.ini','Presets/Firm.ini','Presets/Medium.ini','Presets/Gentle.ini','Presets/Responsive.ini')){
            $src=Join-Path $root $file
            $stream=$payload["core/SKSE/Plugins/KineticRig/$file"].Open()
            try {if((Get-FileHash -InputStream $stream).Hash -ne (Get-FileHash $src).Hash){throw "Preset mismatch $file"}}
            finally {$stream.Dispose()}
        }
        Write-Output 'PASS CPU installer, armor matrix, presets, binaries and scheduling defaults'
    }finally{$zip.Dispose()}
    & $Python tests/tuning.py $archive "$bin/tuning.exe" "$bin/turns.exe"
    if($LASTEXITCODE){throw 'Motion preset replay failed'}
    $replay=Join-Path $stage 'replay'
    Expand-Archive $archive $replay
    # Exercise the example only in the disposable replay installation.
    Copy-Item "$replay/core/KineticRig/Examples/Steady/SKSE/*" "$replay/core/SKSE" -Force -Recurse
    Push-Location "$replay/core"
    try {
        & "$bin/turns.exe" > "$stage/turns.csv"
        if($LASTEXITCODE){throw 'Packaged preset or turn regression failed'}
        Copy-Item "$stage/turns.csv" "$root/build/turns-0915.csv"
    } finally {Pop-Location}
    $source="$stage/source"
    New-Item -ItemType Directory -Force $source | Out-Null
    Copy-Item LICENSE,CMakeLists.txt,PRESETS.txt,README.md,REFERENCE.md,PHYSICS-099.md,ROADMAP-0913.md,REGIONAL-PRESETS.md,CBPC-IMPORT.md,VALIDATION.md,PROFILES.md,NATIVE-3BA.md,SCRIPT-AUDIT.md,MOTION-PREVIEW.md,SOS-TNG.md,src,papyrus,licenses,migration,profiles,presets,settings,assignments,examples $source -Recurse
    Copy-Item "$stage/core/KineticRig/benchmarks" $source -Recurse
    foreach($folder in 'tests','tools'){
        New-Item -ItemType Directory -Force "$source/$folder" | Out-Null
        Get-ChildItem -LiteralPath $folder -File | Copy-Item -Destination "$source/$folder"
    }
    Compress-Archive "$source/*" "$out/KineticRig-0.9.15-Source.zip" -Force
    Get-FileHash "$out/KineticRig-0.9.15-*.zip" | Select-Object Hash,Path
}finally{Pop-Location}
