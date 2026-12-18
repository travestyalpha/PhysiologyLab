[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string] $Destination,
    [string] $EngineRoot=$env:UE58_ROOT
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$EngineRoot) { $EngineRoot=Join-Path $env:ProgramFiles 'Epic Games\UE_5.8' }
$build=Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
$uat=Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
$dst=[IO.Path]::GetFullPath($Destination)
if (Test-Path -LiteralPath $dst) {throw 'Choose a new output directory.'}
if (!(Test-Path -LiteralPath $uat)) {throw 'Set UE58_ROOT to the installed engine directory.'}
if (!(Test-Path -LiteralPath "$root\Content\Lab\M_InjuryOverlay.uasset")) {throw 'Run Setup PhysiologyLab first.'}
# Separate the local engine settings, receipts, saves and unlisted project content from the package.
function Copy-LabInput([string]$Relative) {
    $target=Join-Path $dst $Relative
    New-Item -ItemType Directory -Path (Split-Path $target) -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $root $Relative) -Destination $target -ErrorAction Stop
}
foreach ($f in 'PhysiologyLab.uproject','Config\DefaultInput.ini','Plugins\HumanPhysiology\HumanPhysiology.uplugin',
    'Content\Lab\M_InjuryOverlay.uasset','Content\Lab\M_LabFinish.uasset') {Copy-LabInput $f}
foreach ($f in Get-Content -LiteralPath "$PSScriptRoot\Mannequins.txt") {
    if (!$f.Trim()) {continue}
    if ($f -notmatch '^Mannequins/[a-zA-Z0-9/_-]+\.uasset$') {throw 'Unexpected asset path.'}
    Copy-LabInput "Content\Characters\$f"
}
foreach ($src in 'Source','Plugins\HumanPhysiology\Source') {
    foreach ($f in Get-ChildItem -LiteralPath "$root\$src" -File -Recurse) {
        if ($f.Extension -in '.cs','.h','.cpp','.inl') {Copy-LabInput $f.FullName.Substring($root.Length+1)}
    }
}
Copy-Item -LiteralPath "$PSScriptRoot\DefaultEngine.ini.example" -Destination "$dst\Config\DefaultEngine.ini"
Add-Content -LiteralPath "$dst\Config\DefaultEngine.ini" -Encoding Ascii -Value @'

[/Script/WindowsTargetPlatform.WindowsTargetSettings]
DefaultGraphicsRHI=DefaultGraphicsRHI_DX11
[/Script/Engine.RendererSettings]
r.DefaultFeature.MotionBlur=False
'@
Set-Content -LiteralPath "$dst\Config\DefaultGame.ini" -Encoding Ascii -Value @'
[/Script/UnrealEd.ProjectPackagingSettings]
+DirectoriesToAlwaysCook=(Path="/Game/Characters")
+DirectoriesToAlwaysCook=(Path="/Game/Lab")
+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")
'@
$project=Join-Path $dst 'PhysiologyLab.uproject'
$oldTemp=$env:TEMP
$oldTmp=$env:TMP
try {
    $env:TEMP=$env:TMP="$dst\Saved\Temp"
    New-Item -ItemType Directory -Path $env:TEMP -Force|Out-Null
    & $build PhysiologyLabEditor Win64 Development "-Project=$project" -WaitMutex -NoUBTMakefiles -NoUBA -NoXGE -NoHotReloadFromIDE -NoHotReload -MaxParallelActions=4 "-UBARootDir=$dst\Saved\LocalBuild" "-Log=$dst\Saved\Logs\LabBuild.log"
    if ($LASTEXITCODE) {throw 'Editor build failed.'}
    & $uat BuildCookRun "-project=$project" -noP4 -unattended -platform=Win64 -clientconfig=Development -skipbuildeditor -build -cook '-map=/Engine/Maps/Entry' -stage -pak -archive "-archivedirectory=$dst\Playable" -utf8output '-ubtargs=-NoUBA -NoXGE -MaxParallelActions=4'
    if ($LASTEXITCODE -or !(Test-Path -LiteralPath "$dst\Playable\Windows\PhysiologyLab.exe")) {throw 'Packaging failed.'}
    Write-Output "Play $dst\Playable\Windows\PhysiologyLab.exe"
} finally {
    $env:TEMP=$oldTemp
    $env:TMP=$oldTmp
}
