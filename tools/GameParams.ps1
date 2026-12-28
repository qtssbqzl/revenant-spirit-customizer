$ErrorActionPreference='Stop'
$smith=$env:KIMI_SMITHBOX_DIR
$regPath=$env:KIMI_GAME_REGULATION
if (-not $smith -or -not $regPath) { throw 'Run tools/Build-KimiContent.ps1 with required inputs.' }
$smith=(Resolve-Path -LiteralPath $smith).Path
$regPath=(Resolve-Path -LiteralPath $regPath).Path
$root=Split-Path (Split-Path $regPath)
$env:PATH="$smith;$(Split-Path $regPath);$env:PATH"
[void][Reflection.Assembly]::LoadFrom((Join-Path $smith 'Andre.SoulsFormats.dll'))
[Text.Encoding]::RegisterProvider([Text.CodePagesEncodingProvider]::Instance)
$regulation=[SoulsFormats.SFUtil]::DecryptNightreignRegulation($regPath)
function Read-GameParam($name) {
    $file=$regulation.Files | Where-Object Name -like "*\$name.param"
    $param=[SoulsFormats.PARAM]::Read($file.Bytes.ToArray())
    $def=[SoulsFormats.PARAMDEF]::XmlDeserialize("$smith\Assets\PARAM\NR\Defs\$name.xml")
    $param.ApplyParamdef($def)
    $param
}
