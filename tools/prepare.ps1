param([string]$Cache='')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dep=Join-Path $root 'external'
New-Item -ItemType Directory -Force $dep | Out-Null
foreach($item in (Get-Content "$PSScriptRoot/dependencies.json" -Raw | ConvertFrom-Json)){
    $file=Join-Path $dep $item.file
    if(!(Test-Path $file)){
        if($Cache -and (Test-Path (Join-Path $Cache $item.file))){Copy-Item -LiteralPath (Join-Path $Cache $item.file) -Destination $file}
        else {Invoke-WebRequest $item.url -OutFile $file}
    }
    if((Get-FileHash $file).Hash -ne $item.sha256){throw "Bad dependency $file"}
    if(!(Test-Path "$dep/$($item.marker)")){Expand-Archive -LiteralPath $file -DestinationPath "$dep/$($item.extractTo)" -Force}
}
