[CmdletBinding()]
param(
    [string]$EngineRoot = $env:UE58_ROOT,
    [switch]$Test
)
$ErrorActionPreference = 'Stop'
if (!$EngineRoot) { $EngineRoot = Join-Path $env:ProgramFiles 'Epic Games\UE_5.8' }
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'PhysiologyLab.uproject'
$build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$templates = Join-Path $EngineRoot 'Templates\TemplateResources\High\Characters\Content'
$files = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'Mannequins.txt')
foreach ($file in @($project,$build,$editor)) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file. Check UE58_ROOT." }
}
foreach ($rel in $files) {
    if ($rel -notmatch '^Mannequins/([A-Za-z0-9_]+/)+[A-Za-z0-9_]+\.uasset$') { throw "Invalid template entry $rel" }
    if (!(Test-Path -LiteralPath (Join-Path $templates $rel) -PathType Leaf)) {
        throw "Install the UE 5.8 Templates and Feature Packs component. Missing $rel"
    }
}
foreach ($rel in $files) {
    $from = Join-Path $templates $rel
    $to = Join-Path $root "Content\Characters\$rel"
    if (Test-Path -LiteralPath $to) {
        if ((Get-FileHash -LiteralPath $from).Hash -ne (Get-FileHash -LiteralPath $to).Hash) {
            throw "Existing local asset differs. Back it up before retrying. $to"
        }
    } else {
        New-Item -ItemType Directory -Path (Split-Path -Parent $to) -Force | Out-Null
        Copy-Item -LiteralPath $from -Destination $to
    }
}
Write-Host "Verified $($files.Count) local mannequin assets."
$maps = Join-Path $root 'Config\DefaultEngine.ini'
if (!(Test-Path -LiteralPath $maps)) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'DefaultEngine.ini.example') -Destination $maps
}
$logs = Join-Path $root 'Saved\Logs'
New-Item -ItemType Directory -Path $logs -Force | Out-Null
Push-Location -LiteralPath $root
try {
    & $build PhysiologyLabEditor Win64 Development "-Project=$project" -NoUBTMakefiles -NoHotReloadFromIDE -NoHotReload -NoUBA -NoXGE -MaxParallelActions=4 "-UBARootDir=$root\Saved\LocalBuild" "-Log=$logs\LabBuild.log"
    if ($LASTEXITCODE -ne 0) { throw 'Editor build failed. Check Saved\Logs\LabBuild.log.' }
    $flags = @('-nullrhi','-unattended','-nop4','-nosound','-nosplash','-NoLiveCoding')
    & $editor $project '-run=pythonscript' "-script=$PSScriptRoot\materials.py" '-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities' @flags "-AbsLog=$logs\LabMaterials.log"
    if ($LASTEXITCODE -ne 0) { throw 'Material creation failed. Check Saved\Logs\LabMaterials.log.' }
    foreach ($name in @('M_LabFinish','M_InjuryOverlay')) {
        if (!(Test-Path -LiteralPath (Join-Path $root "Content\Lab\$name.uasset") -PathType Leaf)) { throw "Missing $name" }
    }
    if ($Test) {
        $log = Join-Path $logs 'LabTests.log'
        & $editor $project @flags '-ExecCmds=Automation RunTests HumanPhysiology.Incidents+HumanPhysiology.Portable+PhysiologyLab.Comparison+PhysiologyLab.Monitor+PhysiologyLab.Trial+PhysiologyLab.Physics+PhysiologyLab.Release' '-TestExit=Automation Test Queue Empty' "-AbsLog=$log"
        if ($LASTEXITCODE -ne 0) { throw "Unreal test runner failed. See $log" }
        $results = Select-String -LiteralPath $log -SimpleMatch 'Test Completed. Result='
        if (@($results).Count -lt 32 -or @($results | Where-Object { $_.Line -match 'PhysiologyLab\.Release\.' }).Count -lt 3 -or @($results | Where-Object { $_.Line -match 'HumanPhysiology\.Portable\.' }).Count -lt 6 -or @($results | Where-Object { $_.Line -match 'PhysiologyLab\.Physics\.' }).Count -lt 6 -or @($results | Where-Object { $_.Line -match 'PhysiologyLab\.Monitor\.' }).Count -lt 5 -or @($results | Where-Object { $_.Line -match 'PhysiologyLab\.Trial\.' }).Count -lt 5 -or ($results | Where-Object { $_.Line -notmatch 'Result=\{Success\}' }) -or !(Select-String -LiteralPath $log -SimpleMatch 'Automation Test Queue Empty')) {
            throw "Incomplete or failed test suite. See $log"
        }
        Write-Host "$(@($results).Count) automation tests passed."
    }
    Write-Host 'Ready. Launch Run PhysiologyLab.cmd.'
} finally { Pop-Location }
