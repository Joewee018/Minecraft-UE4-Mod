# Shared paths for Crossover-Rebuilt jobs. Nothing here touches outputs\Crossover.
$Root=Split-Path $PSScriptRoot -Parent
$Logs=Join-Path $Root 'Logs'
$Work=Join-Path $Root 'Work'
# Explicit overrides take precedence over installed tools.
$jdk=@($env:CRB_JDK17)
if(!$env:CRB_JDK17){
  $jdk+=$env:JAVA_HOME
  foreach($vendor in 'Microsoft','Eclipse Adoptium','Java','Amazon Corretto'){
    $jdk+=@(Get-ChildItem -LiteralPath "$env:ProgramFiles\$vendor" -Directory -Filter 'jdk*17*' -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName })
  }
}
$env:JAVA_HOME=$jdk | Where-Object {
  $_ -and (Test-Path -LiteralPath "$_\bin\javac.exe") -and
    (Select-String -LiteralPath "$_\release" -Pattern '^JAVA_VERSION="17[."]' -Quiet -ErrorAction SilentlyContinue)
} | Select-Object -First 1
$env:GRADLE_USER_HOME=if($env:CRB_GRADLE_HOME){$env:CRB_GRADLE_HOME}else{Join-Path $Work 'gh'}
if($env:JAVA_HOME){ $env:Path="$env:JAVA_HOME\bin;$env:Path" }
$UE=$env:CRB_UE_ROOT
if(!$UE){
  $UE=@("$env:USERPROFILE\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9") |
    Where-Object {Test-Path -LiteralPath "$_\Engine\Build\BatchFiles\Build.bat"} | Select-Object -First 1
}
New-Item -ItemType Directory -Force -Path $Logs,$Work | Out-Null
function Assert-NotOld([string]$p){ $full=[IO.Path]::GetFullPath($p); $old=[IO.Path]::GetFullPath((Join-Path (Split-Path $Root -Parent) 'Crossover')); if($full.StartsWith($old+'\',[StringComparison]::OrdinalIgnoreCase) -or $full -ieq $old){ throw "Refusing to write into the reference project: $full" } }
function Get-McClients { @(Get-CimInstance Win32_Process -Filter "Name='java.exe'" | ? { $_.CommandLine -and $_.CommandLine.Contains((Join-Path $Root 'Bridge')) -and $_.CommandLine -match 'devlaunchinjector|KnotClient' }) }
function Stop-McClients { foreach($p in Get-McClients){ "stopping Crossover-Rebuilt Minecraft client pid $($p.ProcessId)"; Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue }; Start-Sleep 2; $e=Join-Path $Work 'bridge-endpoint.json'; if(Test-Path $e){ Remove-Item $e -Force } }

$LocalSDK=Join-Path (Split-Path $Root -Parent) 'sdk'
if(Test-Path "$LocalSDK\HostWin64\Win64"){ $env:UE_SDKS_ROOT=$LocalSDK }
