param(
    [Parameter(Mandatory)][string]$BaseMod,
    [Parameter(Mandatory)][string]$GameRegulation,
    [Parameter(Mandatory)][string]$Smithbox
)
$ErrorActionPreference='Stop'
$BaseMod=(Resolve-Path -LiteralPath $BaseMod).Path
$env:KIMI_GAME_REGULATION=(Resolve-Path -LiteralPath $GameRegulation).Path
$env:KIMI_SMITHBOX_DIR=(Resolve-Path -LiteralPath $Smithbox).Path
$repo=Split-Path $PSScriptRoot
$content=Join-Path $PSScriptRoot 'content'
$expected=@(Get-Content (Join-Path $repo 'data/variants.json') -Raw -Encoding utf8 | ConvertFrom-Json)
if ($expected.Count -ne 211 -or @($expected | Where-Object hidden).Count -ne 2) { throw 'Wrong release catalog' }
$stage='../../out/kimi-content'
& (Join-Path $content 'Build-ComboCleanRoster.ps1') -BaseMod $BaseMod -StageName $stage -AdditionalVariants @($expected | Select-Object -Skip 133)
$v=@(Get-Content (Join-Path $repo 'out/kimi-content/variants.json') -Raw -Encoding utf8 | ConvertFrom-Json)
if ($v.Count -ne $expected.Count) { throw 'Wrong generated catalog size' }
for ($i=0;$i -lt $expected.Count;$i++) {
    if ($v[$i].label -cne $expected[$i].label -or $v[$i].ai -ne $expected[$i].ai -or ($v[$i].spawnIds -join ',') -ne ($expected[$i].spawnIds -join ',')) { throw "Existing selection changed: $i" }
}
& (Join-Path $content 'Build-IsolatedExpandedMenu.ps1') -CleanRoster -BaseMod $BaseMod -StageName $stage -NativeFamilyFlags -NameGroups
