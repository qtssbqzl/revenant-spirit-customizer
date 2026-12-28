param([Parameter(Mandatory)][string]$BaseMod,[string]$StageName='combo-clean-roster',[object[]]$AdditionalVariants=@())

$ErrorActionPreference='Stop'
. (Join-Path (Split-Path $PSScriptRoot) 'GameParams.ps1')
$stage=Join-Path $PSScriptRoot $StageName
$tested=Join-Path $PSScriptRoot 'isolated-clean-roster'
New-Item "$stage/mod" -ItemType Directory -Force | Out-Null
Copy-Item "$tested/variants.json" $stage
$catalog=@(Get-Content "$stage/variants.json" -Raw | ConvertFrom-Json)

$regulation=[SoulsFormats.SFUtil]::DecryptNightreignRegulation("$BaseMod/regulation.bin")
$npc=Read-GameParam NpcParam
$effects=Read-GameParam SpEffectParam
$thinkIds=[Collections.Generic.HashSet[int]]::new()
foreach($row in (Read-GameParam NpcThinkParam).Rows){[void]$thinkIds.Add($row.ID)}
$byId=@{}
foreach($row in $npc.Rows){$byId[[int]$row.ID]=$row}
$reserved=[Collections.Generic.HashSet[int]]::new()
foreach($variant in $catalog){foreach($id in $variant.spawnIds){[void]$reserved.Add($id)}}
foreach($variant in $AdditionalVariants){
 $first=[int]($variant.npc-$variant.npc%10000)+9600
 $spawnIds=@($first..($first+390) | Where-Object {-not $byId.ContainsKey($_) -and -not $reserved.Contains($_)} | Select-Object -First 3)
 if($spawnIds.Count -ne 3){throw "No summon IDs for $($variant.label)"}
 foreach($id in $spawnIds){[void]$reserved.Add($id)}
 $catalog+=[pscustomobject]@{label=$variant.label;npc=$variant.npc;ai=$variant.ai;spawnIds=$spawnIds;hidden=[bool]$variant.hidden}
}
if($catalog.Count -gt 255){throw 'Selection encoding supports up to 255 choices'}
ConvertTo-Json -InputObject $catalog -Depth 8 | Set-Content "$stage/variants.json"
$originalIds=137030000,143400000,149610000
$slotEffects=296200,296210,296229
$attackFields='physicsAttackRate','magicAttackRate','fireAttackRate','thunderAttackRate','darkAttackRate'
$damage=[SoulsFormats.PARAM+Row]::new($effects.Rows.Where({$_.ID -eq 296220})[0])
$damage.ID=296229
if($effects.Rows.ID -contains $damage.ID){throw 'Reserved slot effect already exists'}
foreach($field in $attackFields){$damage[$field].Value=[single]0.15}
$effects.Rows.Add($damage)
foreach($variant in $catalog){
 $source=$byId[[int]$variant.npc]
 if($null -eq $source -or -not $thinkIds.Contains($variant.ai)){throw "Missing source for $($variant.label)"}
 for($slot=0;$slot -lt 3;$slot++){
  $original=$byId[$originalIds[$slot]]
  $id=[int]$variant.spawnIds[$slot]
  if($byId.ContainsKey($id)){throw "Reserved NPC ID already exists: $id"}
  $row=[SoulsFormats.PARAM+Row]::new($source)
  $row.ID=$id
  foreach($field in 'teamType','getSoul','itemLotId_enemy','itemLotId_map','rewardItemLot_1','rewardItemLot_2','chaosMatchingRewardLotId','chaosMatchingItemLotId','chaosMatchingSpEffectSetParamId','day2SpEffectID'){
   $row[$field].Value=$original[$field].Value
  }
  $row['spEffectID3'].Value=[int]0
  foreach($effectIndex in 6,7,8,10,19,23,25,27,28,29,30){
   $effect=$original["spEffectID$effectIndex"].Value
   if($slot -eq 2 -and $effect -eq 296220){$effect=$damage.ID}
   if($effect -le 0 -or $row.Cells.Where({$_.Def.InternalName -match '^spEffectID\d+$' -and $_.Value -eq $effect}).Count){continue}
   $free=31..0 | Where-Object {$row["spEffectID$_"].Value -le 0} | Select-Object -First 1
   if($null -eq $free){throw "No effect slot for NPC $id"}
   $row["spEffectID$free"].Value=$effect
  }
  $npc.Rows.Add($row)
  $byId[$id]=$row
 }
}
foreach($pair in @(@{Name='NpcParam';Table=$npc},@{Name='SpEffectParam';Table=$effects})){
 $pair.Table.Rows.Sort([Comparison[SoulsFormats.PARAM+Row]]{param($a,$b)$a.ID.CompareTo($b.ID)})
 ($regulation.Files | Where-Object Name -like "*\$($pair.Name).param").Bytes=[Memory[byte]]::new($pair.Table.Write())
}
$output="$stage/mod/regulation.bin"
[SoulsFormats.SFUtil]::EncryptNightreignRegulation($output,$regulation,$regulation.Compression)
$regulation=[SoulsFormats.SFUtil]::DecryptNightreignRegulation($output)
$byId=@{}
foreach($row in (Read-GameParam NpcParam).Rows){$byId[[int]$row.ID]=$row}
foreach($variant in $catalog){
 for($slot=0;$slot -lt 3;$slot++){
  $row=$byId[[int]$variant.spawnIds[$slot]]
  if($row['teamType'].Value -ne 47 -or $row['getSoul'].Value -ne 0 -or
     $slotEffects[$slot] -notin $row.Cells.Where({$_.Def.InternalName -match '^spEffectID\d+$'}).Value){
   throw "Invalid friendly summon $($row.ID)"
  }
 }
}
$written=(Read-GameParam SpEffectParam).Rows.Where({$_.ID -eq 296229})[0]
foreach($field in $attackFields){
 if($written[$field].Value -ne [single]0.15){throw "Incorrect Sebastian rate: $field"}
}
& "$PSScriptRoot/Build-IsolatedExpandedMenu.ps1" -CleanRoster -BaseMod $BaseMod -StageName $StageName -NativeFamilyFlags:($AdditionalVariants.Count -gt 0)
