# Windows build entry point. No downloads during validation, no game launch.
[CmdletBinding()]
param([switch]$CheckOnly,[switch]$BridgeOnly,[ValidateRange(1,64)][int]$MaxParallel=3)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\Tools\Common.ps1"
function Assert-RequiredFile([string]$File){
    if(!(Test-Path -LiteralPath $File -PathType Leaf) -or (Get-Item -LiteralPath $File).Length -eq 0){
        throw "Missing or empty file: $File"
    }
}
if(!$env:JAVA_HOME){throw 'Install JDK 17 or set CRB_JDK17 to its root folder.'}
Write-Host "JDK 17: $env:JAVA_HOME"
foreach($file in 'Bridge/gradlew.bat','Bridge/gradle/wrapper/gradle-wrapper.jar','Bridge/gradle/wrapper/gradle-wrapper.properties',
    'Bridge/src/main/resources/assets/crb/textures/gui/forge.png','Bridge/src/main/resources/assets/crb/textures/gui/sanctum.png'){
    Assert-RequiredFile (Join-Path $Root $file)
}
if(!$BridgeOnly){
    if(!$UE){throw 'Set CRB_UE_ROOT to the UE_5.9 folder containing Engine.'}
    foreach($file in 'Build/BatchFiles/Build.bat','Build/BatchFiles/RunUAT.bat','Binaries/Win64/UnrealEditor-Cmd.exe','Build/Build.version'){
        Assert-RequiredFile "$UE\Engine\$file"
    }
    $v=Get-Content "$UE\Engine\Build\Build.version" -Raw | ConvertFrom-Json
    if($v.MajorVersion -ne 5 -or $v.MinorVersion -ne 9){throw 'This checkout targets Unreal Engine 5.9.'}
    Write-Host "Unreal 5.9: $UE"
    $content=Join-Path $Root 'Unreal\Content'
    foreach($file in 'Crb/HostWorld.umap','Frontier/Buttons.png','Frontier/Hearth.png','Frontier/Loading.png',
        'Frontier/Vale.png','Lapidary/blocks.bin','Lapidary/blocks.txt'){
        Assert-RequiredFile "$content\$file"
    }
    foreach($mat in 'Atmosphere','Block','BlockTranslucent','Cloud','Crystal','Emissive','Entity','EntityTranslucent',
        'Fire','Gate','Hydro','Mist','Outline','Particle','Passage','Sky','Snow','Tonemap','VertexColor','Water'){
        Assert-RequiredFile "$content\Crb\M_Crb$mat.uasset"
    }
    $ids=@(Get-Content "$content\Lapidary\blocks.txt")
    if($ids.Count -ne 150){throw 'Expected 150 block names.'}
    $reader=[IO.BinaryReader]::new([IO.File]::OpenRead("$content\Lapidary\blocks.bin"))
    try {
        foreach($id in $ids){
            $count=$reader.ReadInt32()
            if($count -le 0 -or $count -gt 18000){throw "Invalid geometry for $id"}
            $reader.BaseStream.Position+=40*$count
        }
        if($reader.BaseStream.Position -ne $reader.BaseStream.Length){throw 'Block geometry length mismatch.'}
    } finally {$reader.Dispose()}
    Write-Host 'Host map, 20 materials, menu art and 150 block records checked.'
}
if($CheckOnly){return}
foreach($target in 'Bridge','Unreal'){
    if($target -eq 'Unreal' -and $BridgeOnly){break}
    $options=@()
    if($target -eq 'Unreal'){$options=@('-MaxParallel',"$MaxParallel")}
    & powershell.exe -NoProfile -File "$Root\Tools\Build$target.ps1" @options
    if($LASTEXITCODE -ne 0){throw "$target build failed ($LASTEXITCODE)."}
}
if(!$BridgeOnly){Write-Host 'Build complete. Launch with .\Play-Woodland.cmd'}
