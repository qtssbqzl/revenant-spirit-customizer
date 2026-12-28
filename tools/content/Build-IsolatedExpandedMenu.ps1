param([switch]$CleanRoster,[string]$BaseMod,[switch]$NativeSummonProbe,[int]$ProbeEffect=270001,[switch]$TrainingChoice,[string]$StageName,[switch]$NativeFamilyFlags,[switch]$NameGroups,[switch]$RebuildFromGenerated)

$ErrorActionPreference='Stop'
. (Join-Path (Split-Path $PSScriptRoot) 'GameParams.ps1')
[void][Runtime.InteropServices.NativeLibrary]::Load("$smith\oo2core_9_win64.dll")
[SoulsFormats.PARAM].Assembly.GetType('SoulsFormats.Oodle').GetField('Oodle9Exists',[Reflection.BindingFlags]'Static,Public,NonPublic').SetValue($null,$true)
$stageName=if($StageName){$StageName}elseif($TrainingChoice -and $BaseMod){'combo-native-training-choice'}elseif($TrainingChoice){'native-summon-training-choice'}elseif($NativeSummonProbe){
 if($ProbeEffect -eq 270001){'native-summon-probe'}else{'native-summon-independent-probe'}
}elseif($BaseMod){'combo-clean-roster'}elseif($CleanRoster){'isolated-clean-roster'}else{'isolated-expanded-roster'}
$stage=Join-Path $PSScriptRoot $stageName
$mod=Join-Path $stage 'mod'
New-Item "$mod\script\talk","$mod\msg\zhocn" -ItemType Directory -Force|Out-Null
$source=if($BaseMod){Join-Path $BaseMod 'script\talk\m10_00_00_00.talkesdbnd.dcx'}else{Join-Path $PSScriptRoot 'vanilla-assets\script\talk\m10_00_00_00.talkesdbnd.dcx'}
$talkBundle=[SoulsFormats.BND4]::Read($source)
$talkFile=$talkBundle.Files|Where-Object Name -like '*\t601001000.esd'
$talk=[SoulsFormats.ESD]::Read($talkFile.Bytes.ToArray())
$group=$talk.StateGroups[[long]2147483644]
if($RebuildFromGenerated){
 if($group[4].Conditions[0].TargetState -ne 1000 -or $group[1003].Conditions[0].TargetState -ne 1){throw 'Expected generated menu'}
 $group[4].Conditions[0].TargetState=1
 foreach($id in @($group.Keys)){
  if($id -in (1000..1003) -or $id -in (1010..1013) -or
     $id -in (2000..2510) -or $id -in (2600..3110) -or $id -in (3200..3710) -or
     ($id -ge 5000 -and $id -lt 6200) -or ($id -ge 7000 -and $id -lt 7768)){
   [void]$group.Remove($id)
  }
 }
}
if($group[4].Conditions.Count -ne 1 -or $group[4].Conditions[0].TargetState -ne 1 -or $group[1].EntryCommands[0].CommandID -ne 152){throw 'Unexpected character prompt flow'}
[byte[]]$always=0x41,0xa1
[byte[]]$menuClosed=[Convert]::FromHexString('7B4C4086A64195A67A4085A64095984095A1')
function New-Expression([int]$value){
    if($value -ge -64 -and $value -lt 64){return ,([byte[]]@((64+$value),0xa1))}
    return ,([byte[]](@(0x82)+[BitConverter]::GetBytes($value)+@(0xa1)))
}
function Add-Command($state,[int]$id,[byte[][]]$arguments){
    $state.EntryCommands.Add([SoulsFormats.ESD+CommandCall]::new(1,$id,$arguments))
}
function Add-Branch($state,[long]$target,[byte[]]$test){
    $state.Conditions.Add([SoulsFormats.ESD+Condition]::new($target,$test))
}
function Add-TalkMenu([long]$id,$options,[long]$back){
    for($offset=0;$offset -lt 4;$offset++){
        if($group.ContainsKey($id+$offset)){throw "State ID overlap $($id+$offset)"}
        $group.Add($id+$offset,[SoulsFormats.ESD+State]::new())
    }
    Add-Command $group[$id] 110 @()
    Add-Command $group[$id] 20 @()
    Add-Branch $group[$id] ($id+1) $always
    for($i=0;$i -lt $options.Count;$i++){
        [byte[][]]$commandArguments=@((New-Expression ($i+1)),(New-Expression $options[$i].Text),(New-Expression -1),(New-Expression 0),(New-Expression 0))
        Add-Command $group[$id+1] 149 $commandArguments
        Add-Branch $group[$id+3] $options[$i].Next ([byte[]]@(0x57,0x84,0xa6,(0x41+$i),0x95,0xa1))
    }
    Add-Branch $group[$id+1] ($id+2) $always
    Add-Command $group[$id+2] 76 @((New-Expression 0))
    Add-Branch $group[$id+2] ($id+3) $menuClosed
    Add-Branch $group[$id+3] $back $always
}
function Option([int]$textId,[long]$target){@{Text=$textId;Next=$target}}

if($TrainingChoice){
 $messages=@{97876100='角色选择';97876101='海伦槽位自定义';97876102='返回';
             97876106='选择原版海伦';97876107='选择镰刀尊腐骑士';
             97876108='当前选择：原版海伦';97876109='当前选择：镰刀尊腐骑士'}
 Add-TalkMenu 1000 @((Option 97876100 1),(Option 97876101 1009),(Option 97876102 2)) 2
 Add-TalkMenu 1010 @((Option 97876108 2),(Option 97876107 1021),(Option 97876102 1000)) 1000
 Add-TalkMenu 1030 @((Option 97876109 2),(Option 97876106 1020),(Option 97876102 1000)) 1000
 $route=[SoulsFormats.ESD+State]::new()
 $group.Add([long]1009,$route)
 [byte[]]$hasChoice=@(0x4f,0x82)+[BitConverter]::GetBytes([int]10007950)+@(0x85,0xa6,0x41,0x95,0xa1)
 Add-Branch $route 1030 $hasChoice
 Add-Branch $route 1010 $always
 foreach($choice in 0,1){
  $state=[SoulsFormats.ESD+State]::new()
  $group.Add([long](1020+$choice),$state)
  Add-Command $state 11 @((New-Expression 10007950),(New-Expression $choice))
  $nextMenu=if($choice -eq 0){1010}else{1030}
  Add-Branch $state $nextMenu $always
 }
}elseif($NativeSummonProbe){
 $messages=@{97876100='角色选择';97876101='纯内容召唤测试';97876102='返回';
             97876106='对照：原版海伦';97876107='实验：镰刀尊腐骑士';
             97876108='当前选择：原版海伦（确认召唤）';
             97876109='当前选择：镰刀尊腐骑士（确认召唤）'}
 Add-TalkMenu 1000 @((Option 97876100 1),(Option 97876101 1010),(Option 97876102 2)) 2
 Add-TalkMenu 1010 @((Option 97876106 1030),(Option 97876107 1040),(Option 97876102 1000)) 1000
 Add-TalkMenu 1030 @((Option 97876108 1020),(Option 97876102 1010)) 1010
 Add-TalkMenu 1040 @((Option 97876109 1021),(Option 97876102 1010)) 1010
 foreach($index in 0,1){
  $state=[SoulsFormats.ESD+State]::new()
  $group.Add([long](1020+$index),$state)
  $effect=if($index -eq 0){270000}else{$ProbeEffect}
  [byte[][]]$arguments=,(New-Expression $effect)
  Add-Command $state 62 $arguments
  Add-Branch $state 2 $always
 }
}else{
$catalog=Get-Content "$stage\variants.json" -Raw|ConvertFrom-Json
$choices=@('原版家人')+@(foreach($entry in $catalog){if($entry.hidden){'原版家人'}else{$entry.label}})
if($CleanRoster){
 for($index=1;$index -lt $choices.Count;$index++){
  $choices[$index]=$choices[$index] -replace ' · (?:行为编号|变体) \d+$',''
  if($choices[$index] -eq '山妖 · 仿身泪滴 （大教堂·组合头目）'){
   $choices[$index]='仿身泪滴 · 山妖 （大教堂·组合头目）'
  }
 }
}
# Saved selections and the summon DLL use the original indices.
$seen=[System.Collections.Generic.HashSet[string]]::new()
$visible=@(for($index=0;$index -lt $choices.Count;$index++){
 if(($index -eq 0 -or -not $catalog[$index-1].hidden) -and $seen.Add($choices[$index])){$index}
})
$labels=@('海伦','弗雷德里克','塞巴斯蒂安')
$flagStart=if($NativeFamilyFlags){10007950}else{11007950}
$messages=@{97876100='角色选择';97876101='复仇者家人自定义';97876102='返回';97876103='离开';97876104='上一页';97876105='下一页'}
foreach($index in 0..($choices.Count-1)){$messages[(97877000+$index)]=$choices[$index]}
function Create-State([long]$id){
 if($group.ContainsKey($id)){throw "State ID overlap $id"}
 $state=[SoulsFormats.ESD+State]::new()
 $group.Add($id,$state)
 $state
}
function Add-MenuLine($state,[int]$position,[int]$textId){
 [byte[][]]$parameters=@((New-Expression $position),(New-Expression $textId),(New-Expression -1),(New-Expression 0),(New-Expression 0))
 Add-Command $state 149 $parameters
}
function Flag-Condition([int]$flag){
 ,([byte[]](@(0x4f,0x82)+[BitConverter]::GetBytes($flag)+@(0x85,0xa6,0x41,0x95,0xa1)))
}
Add-TalkMenu 1000 @((Option 97876100 1),(Option 97876101 1010),(Option 97876103 2)) 2
$start=Create-State 1010
Add-Command $start 110 @()
Add-Command $start 20 @()
Add-Branch $start 2000 $always
$show=Create-State 1011
$wait=Create-State 1012
$result=Create-State 1013
Add-MenuLine $show 4 97876102
Add-Command $show 76 @((New-Expression 0))
Add-Branch $show 1012 $always
Add-Branch $wait 1013 $menuClosed
$sections=@(@{Indices=$visible;Text=0})
if($NameGroups){
 $pinyin=[Globalization.CultureInfo]::GetCultureInfo('zh-CN').CompareInfo
 $ranges='A–D','E–H','I–L','M–Q','R–S','T–Z'
 $boundaries='蛾','击','妈','然','他'
 $buckets=0..5 | ForEach-Object {,[Collections.Generic.List[int]]::new()}
 $sortNames=@{}
 foreach($index in $visible | Where-Object {$_ -ne 0}){
  $sortNames[$index]=$choices[$index] -replace '^[\p{P}\p{Z}\s]+',''
  if(-not $sortNames[$index]){throw "Missing sortable name for choice $index"}
  $bucket=0
  while($bucket -lt $boundaries.Count -and $pinyin.Compare($sortNames[$index].Substring(0,1),$boundaries[$bucket]) -ge 0){$bucket++}
  $buckets[$bucket].Add($index)
 }
 $sections=@(for($bucket=0;$bucket -lt $ranges.Count;$bucket++){
  $ids=$buckets[$bucket]
  if(-not $ids.Count){continue}
  $ids.Sort([Comparison[int]]{param($a,$b)$pinyin.Compare($sortNames[$a],$sortNames[$b])})
  $textId=97876120+$bucket
  $messages[$textId]="$($ranges[$bucket])（$($ids.Count) 项）"
  @{Indices=$ids.ToArray();Text=$textId}
 })
}
$pageCount=0
foreach($section in $sections){
 $section.Offset=$pageCount*4
 $section.Pages=[int][Math]::Ceiling($section.Indices.Count/5)
 $pageCount+=$section.Pages
}
$pageOffset=if($NameGroups){4}else{0}
for($slot=0;$slot -lt 3;$slot++){
 $tree=2000+600*$slot
 $next=if($slot -lt 2){$tree+600}else{1011}
 $listStart=5000+400*$slot
 Add-Branch $result $listStart ([byte[]]@(0x57,0x84,0xa6,(0x41+$slot),0x95,0xa1))
 for($node=1;$node -le 511;$node++){
  $state=Create-State ($tree+$node-1)
  if($node -lt 256){
    $depth=[int][math]::Floor([math]::Log2($node))
    Add-Branch $state ($tree+2*$node) (Flag-Condition ($flagStart+8*$slot+7-$depth))
    Add-Branch $state ($tree+2*$node-1) $always
  }else{
    $index=$node-256
    if($index -ge $choices.Count){$index=0}
    $textId=97878000+256*$slot+$index
    $messages[$textId]="$($labels[$slot])：$($choices[$index])"
    Add-MenuLine $state ($slot+1) $textId
    Add-Branch $state $next $always
  }
 }
 foreach($index in $visible){
    $select=7000+256*$slot+$index
    $setter=Create-State $select
    if($NativeFamilyFlags){
     for($bit=0;$bit -lt 8;$bit++){
      [byte[][]]$parameters=@((New-Expression ($flagStart+8*$slot+$bit)),(New-Expression (($index -shr $bit) -band 1)))
      Add-Command $setter 11 $parameters
     }
    }else{
     [byte[][]]$parameters=@((New-Expression (11008000+256*$slot+$index)),(New-Expression 1))
     Add-Command $setter 11 $parameters
    }
    Add-Branch $setter 1010 $always
 }
 if($NameGroups){
  $options=@(Option 97877000 (7000+256*$slot))
  $options+=@(foreach($section in $sections){Option $section.Text ($listStart+$pageOffset+$section.Offset)})
  $options+=Option 97876102 1010
  Add-TalkMenu $listStart $options 1010
 }
 $back=if($NameGroups){$listStart}else{1010}
 foreach($section in $sections){
  for($page=0;$page -lt $section.Pages;$page++){
   $menuId=$listStart+$pageOffset+$section.Offset+4*$page
   $lo=5*$page
   $hi=[math]::Min($lo+4,$section.Indices.Count-1)
   $options=@(foreach($index in $section.Indices[$lo..$hi]){
    Option (97877000+$index) (7000+256*$slot+$index)
   })
   if($page -gt 0){$options+=Option 97876104 ($menuId-4)}
   if($page+1 -lt $section.Pages){$options+=Option 97876105 ($menuId+4)}
   $options+=Option 97876102 $back
   Add-TalkMenu $menuId $options $back
  }
 }
}
Add-Branch $result 1000 $always
}
$group[4].Conditions[0].TargetState=1000
$talkFile.Bytes=[Memory[byte]]::new($talk.Write())
$talkPath="$mod\script\talk\m10_00_00_00.talkesdbnd.dcx"
$talkBundle.Write($talkPath)
$checkBinder=[SoulsFormats.BND4]::Read($talkPath)
$checkFile=$checkBinder.Files|Where-Object Name -like '*\t601001000.esd'
$check=[SoulsFormats.ESD]::Read($checkFile.Bytes.ToArray())
$states=$check.StateGroups[[long]2147483644]
if($states[4].Conditions[0].TargetState -ne 1000 -or
   $states[1003].Conditions[0].TargetState -ne 1 -or
   $states[1].EntryCommands[0].CommandID -ne 152){throw 'Round-trip validation failed'}
foreach($state in $states.Values){foreach($branch in $state.Conditions){if($null -ne $branch.TargetState -and -not $states.ContainsKey($branch.TargetState)){throw 'Broken menu transition'}}}
if($NativeSummonProbe){
 foreach($index in 0,1){
  $command=$states[[long](1020+$index)].EntryCommands[0]
  $expectedEffect=if($index -eq 0){270000}else{$ProbeEffect}
  $confirmation=1030+10*$index
  $label=$states[[long]($confirmation+1)].EntryCommands[0]
  if($states[[long]1013].Conditions[$index].TargetState -ne $confirmation -or
     $states[[long]($confirmation+3)].Conditions[0].TargetState -ne 1020+$index -or
     [BitConverter]::ToInt32($label.Arguments[1],1) -ne 97876108+$index -or
     $command.CommandID -ne 62 -or [BitConverter]::ToInt32($command.Arguments[0],1) -ne $expectedEffect){
   throw 'Unexpected native summon probe command'
  }
 }
}
$menuBase=if($BaseMod){$BaseMod}else{"$root\game-copy"}
$menu=[SoulsFormats.BND4]::Read("$menuBase\msg\zhocn\menu_dlc01.msgbnd.dcx")
$msg=$menu.Files|Where-Object Name -like '*\EventTextForTalk.fmg'
$fmg=[SoulsFormats.FMG]::Read($msg.Bytes.ToArray())
if($RebuildFromGenerated){
 foreach($entry in @($fmg.Entries)){
  if($entry.ID -in (97876100..97876105) -or $entry.ID -in (97876120..97876125) -or
     ($entry.ID -ge 97877000 -and $entry.ID -lt 97877256) -or
     ($entry.ID -ge 97878000 -and $entry.ID -lt 97878768)){
   [void]$fmg.Entries.Remove($entry)
  }
 }
}
foreach($id in $messages.Keys){
 if($fmg.Entries.ID -contains $id){throw "Menu text collision $id"}
 $fmg.Entries.Add([SoulsFormats.FMG+Entry]::new($fmg,$id,$messages[$id]))
}
$msg.Bytes=[Memory[byte]]::new($fmg.Write())
$menu.Write("$mod\msg\zhocn\menu_dlc01.msgbnd.dcx")
if($CleanRoster){
 $checkMenu=[SoulsFormats.BND4]::Read("$mod\msg\zhocn\menu_dlc01.msgbnd.dcx")
 $checkMsg=$checkMenu.Files|Where-Object Name -like '*\EventTextForTalk.fmg'
 $checkFmg=[SoulsFormats.FMG]::Read($checkMsg.Bytes.ToArray())
 $textById=@{}
 foreach($entry in $checkFmg.Entries){$textById[$entry.ID]=$entry.Text}
 for($slot=0;$slot -lt 3;$slot++){
  $listed=@(for($page=0;$page -lt $pageCount;$page++){
   $state=$states[[long](5001+400*$slot+$pageOffset+4*$page)]
   foreach($command in $state.EntryCommands){
    $id=[BitConverter]::ToInt32($command.Arguments[1],1)
    if($id -ge 97877000){$id-97877000}
   }
  })
  $expected=@($sections | ForEach-Object {$_.Indices})
  if(($listed -join ',') -ne ($expected -join ',') -or
     (@($listed | Sort-Object) -join ',') -ne (@($visible | Where-Object {$_ -ne 0 -or -not $NameGroups} | Sort-Object) -join ',')){
   throw 'Unexpected choice order or coverage'
  }
  if($NameGroups){
   $rootState=$states[[long](5003+400*$slot)]
   if($rootState.Conditions[0].TargetState -ne 7000+256*$slot){throw 'Missing original family option'}
   for($i=0;$i -lt $sections.Count;$i++){
    if($rootState.Conditions[$i+1].TargetState -ne 5000+400*$slot+$pageOffset+$sections[$i].Offset -or
       $textById[$sections[$i].Text] -cne $messages[$sections[$i].Text]){
     throw 'Invalid name group'
    }
   }
  }
  for($index=0;$index -lt $choices.Count;$index++){
   $stateId=7000+256*$slot+$index
   if($states.ContainsKey([long]$stateId) -ne ($index -in $visible)){throw 'Unexpected choice setter'}
   if($index -in $visible){
    $commands=$states[[long]$stateId].EntryCommands
    if($NativeFamilyFlags){
     if($commands.Count -ne 8){throw 'Incomplete family flag assignment'}
     for($bit=0;$bit -lt 8;$bit++){
      $flag=[BitConverter]::ToInt32($commands[$bit].Arguments[0],1)
      $value=$commands[$bit].Arguments[1][0]-64
      if($flag -ne $flagStart+8*$slot+$bit -or $value -ne (($index -shr $bit) -band 1)){
       throw 'Family flag assignment changed'
      }
     }
    }else{
     $flag=[BitConverter]::ToInt32($commands[0].Arguments[0],1)
     if($flag -ne 11008000+256*$slot+$index){throw 'Selection ID changed'}
    }
   }
   if($textById[97877000+$index] -cne $choices[$index] -or
      $textById[97878000+256*$slot+$index] -cne "$($labels[$slot])：$($choices[$index])"){
     throw 'Menu text round-trip failed'
   }
  }
 }
 @('复仇者家人自定义 · 头目与变体', "共 $($visible.Count-1) 个可选头目变体，另可恢复原版家人。", '') +
  @(foreach($index in $visible | Where-Object {$_ -ne 0}){$choices[$index]}) |
  Set-Content "$stage\头目与变体.txt" -Encoding utf8BOM
 "$($visible.Count-1) visible boss choices; $($choices.Count-$visible.Count) duplicate entries merged"
}
"$($states.Count) states; $($messages.Count) localized rows; original selector command remains reachable"







