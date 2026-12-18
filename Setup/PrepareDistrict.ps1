[CmdletBinding()]
param(
    [string] $Destination,
    [string] $EngineRoot=$env:UE58_ROOT,
    [switch] $Package
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Destination) { $Destination=Join-Path $root 'Saved\DistrictHost' }
if (!$EngineRoot) { $EngineRoot=Join-Path $env:ProgramFiles 'Epic Games\UE_5.8' }
$build=Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
$uat=Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
if (!(Test-Path -LiteralPath $build)) { throw "Set UE58_ROOT to your Unreal 5.8 installation." }
if (Test-Path -LiteralPath $Destination) { throw "Choose a new empty path. Already exists: $Destination" }
$dst=(New-Item -ItemType Directory -Path $Destination).FullName
$project=Join-Path $dst 'DistrictDemo.uproject'
$source=Join-Path $root 'Examples\DistrictDemo'
Copy-Item -LiteralPath "$source\DistrictDemo.uproject" -Destination $project
foreach($dir in 'Config','Content','Saved\Logs','Saved\Temp') {New-Item -ItemType Directory -Path "$dst\$dir" -Force|Out-Null}
Copy-Item -LiteralPath "$source\DefaultEngine.ini.example" -Destination "$dst\Config\DefaultEngine.ini"
function Copy-ModuleSources([string] $From, [string] $To) {
    foreach($file in Get-ChildItem -LiteralPath "$From\Source" -File -Recurse) {
        if ($file.Extension -notin @('.h','.cs','.cpp')) { continue }
        $target=Join-Path $To $file.FullName.Substring($From.Length+1)
        New-Item -ItemType Directory -Path (Split-Path $target) -Force|Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $target
    }
}
Copy-ModuleSources $source $dst
foreach($name in 'HumanPhysiology','HumanMonitor') {
    $folder="Plugins\$name"
    Copy-ModuleSources "$root\$folder" "$dst\$folder"
    Copy-Item -LiteralPath "$root\$folder\$name.uplugin" -Destination "$dst\$folder"
}
$priorTemp=$env:TEMP
$priorTmp=$env:TMP
try {
    $env:TEMP=$env:TMP="$dst\Saved\Temp"
    & $build DistrictDemoEditor Win64 Development "-Project=$project" -NoUBTMakefiles -NoUBA -NoXGE -NoHotReloadFromIDE -NoHotReload -MaxParallelActions=4 "-UBARootDir=$dst\Saved\LocalBuild" "-Log=$dst\Saved\Logs\HostBuild.log"
    if ($LASTEXITCODE) {throw 'DistrictDemo editor build failed'}
    if ($Package) {
        & $uat BuildCookRun "-project=$project" -noP4 -unattended -platform=Win64 -clientconfig=Development -build -cook '-map=/Engine/Maps/Entry' -stage -pak -archive "-archivedirectory=$dst\Saved\Package" -utf8output '-ubtargs=-NoUBA -NoXGE -MaxParallelActions=4'
        if ($LASTEXITCODE) {throw 'DistrictDemo packaging failed'}
        $game="$dst\Saved\Package\Windows\DistrictDemo.exe"
        & $game -DistrictCheck -unattended -nosound -RenderOffscreen -windowed -ResX=1280 -ResY=760 -ForceRes -benchmark -fps=30 -seconds=15 "-AbsLog=$dst\Saved\Logs\PackagedCheck.log" | Out-Null
        if ($LASTEXITCODE -or !(Select-String -LiteralPath "$dst\Saved\Logs\PackagedCheck.log" -SimpleMatch 'DISTRICT_CHECK PASS' -Quiet)){throw 'Packaged test failed'}
        Write-Host "Packaged check passed. Launch $game"
    }
} finally { $env:TEMP=$priorTemp; $env:TMP=$priorTmp }
