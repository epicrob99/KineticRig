param([Parameter(Mandatory)][string]$Archive)
$ErrorActionPreference='Stop'
$schema=Join-Path $PSScriptRoot '../external/XmlScript5.0.xsd'
if(!(Test-Path -LiteralPath $schema)){
    Invoke-WebRequest 'https://raw.githubusercontent.com/Nexus-Mods/fomod-installer/master/src/InstallScripting/XmlScript/Schemas/XmlScript5.0.xsd' -OutFile $schema
}
if((Get-FileHash -LiteralPath $schema).Hash -ne 'E239A907E4FDB74ED7956C6CE4CB3BAE4B8A31C6427A4765B4D2F0A530836E71'){
    throw 'Unexpected Nexus XmlScript5.0.xsd'
}
$zip=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Archive).Path)
try {
    $reader=[IO.StreamReader]::new($zip.GetEntry('fomod/ModuleConfig.xml').Open(),[Text.UTF8Encoding]::new($false,$true))
    try {$source=$reader.ReadToEnd()} finally {$reader.Dispose()}
}finally{$zip.Dispose()}

# Match Nexus-Mods/fomod-installer XmlScriptType.StringStream and Validate.
# A single-quoted encoding survives the substitution and conflicts with UTF-16BE.
$source=[regex]::Replace($source,'^([^>]*)encoding="[^"]+"','$1')
$stream=[IO.MemoryStream]::new()
$writer=[IO.StreamWriter]::new($stream,[Text.UnicodeEncoding]::new($true,$true))
try {
    $writer.Write($source)
    $writer.Flush()
    $stream.Position=0
    $settings=[Xml.XmlReaderSettings]::new()
    $settings.XmlResolver=$null
    $settings.ValidationType=[Xml.ValidationType]::Schema
    [void]$settings.Schemas.Add($null,$schema)
    $settings.Schemas.Compile()
    $xml=[Xml.XmlReader]::Create($stream,$settings)
    try {while($xml.Read()){}} finally {$xml.Dispose()}
}finally{$writer.Dispose();$stream.Dispose()}
Write-Output 'PASS packaged ModuleConfig.xml via Nexus UTF-16 conversion and XmlScript 5 schema'
