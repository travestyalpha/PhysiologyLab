[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string] $Windows,
    [Parameter(Mandatory=$true)][string] $Destination,
    [ValidateSet('All','CoreCheck','LabHeadless','LabProfile','LabPair')][string] $Mode='All'
)
$ErrorActionPreference='Stop'
$game=Join-Path $Windows 'PhysiologyLab\Binaries\Win64\PhysiologyLab.exe'
if (!(Test-Path -LiteralPath $game)) {throw 'Point Windows at the packaged Windows directory.'}
$output=[IO.Path]::GetFullPath($Destination)
if (Test-Path -LiteralPath $output) {throw 'Choose a new output directory for this check.'}
$gpu=Get-Command nvidia-smi -ErrorAction SilentlyContinue
$jobs=[ordered]@{LabHeadless='Headless.csv'; LabProfile='Visible.csv'; LabPair='Pair.csv'; CoreCheck='Cases.png'}
foreach ($name in $jobs.Keys) {
    if ($Mode -ne 'All' -and $Mode -ne $name) {continue}
    $dir=Join-Path $output $name
    New-Item -ItemType Directory -Path $dir -Force|Out-Null
    $log=Join-Path $dir 'run.log'
    $argsList=@("-$name",'-unattended','-nop4','-nosound','-NoSplash','-NoVSync','-NoScreenMessages',
        ('-UserDir="'+$dir+'"'),('-AbsLog="'+$log+'"'))
    if ($name -eq 'LabHeadless') {$argsList+='-nullrhi'}
    else {
        $argsList+=@('-dx11','-RenderOffscreen','-windowed','-ForceRes','-ResX=1920','-ResY=1080','-ExecCmds="r.ScreenPercentage 100,t.MaxFPS 0"')
    }
    $start=Get-Date
    Write-Output "Running $name"
    $process=Start-Process -FilePath $game -WindowStyle Hidden -ArgumentList $argsList -PassThru
    $peak=0
    while (!$process.WaitForExit(500)) {
        $process.Refresh()
        if (!$process.HasExited) {$peak=[math]::Max([long]$peak,[long]$process.PeakWorkingSet64)}
        if ($gpu) {
            & $gpu.Source '--query-gpu=timestamp,name,driver_version,memory.used,memory.total,utilization.gpu' '--format=csv,noheader,nounits' |
                Add-Content -LiteralPath "$dir\gpu-device.csv" -Encoding ascii
        }
        if (((Get-Date)-$start).TotalMinutes -gt 10) {
            if (!$process.HasExited) {$process.Kill()}
            throw "Timeout in $name"
        }
    }
    $summary=[pscustomobject]@{mode=$name; elapsed_s=[math]::Round(((Get-Date)-$start).TotalSeconds,2); process_peak_mib=[math]::Round($peak/1MB,1); exit_code=$process.ExitCode}
    $summary|Export-Csv -LiteralPath "$output\process.csv" -NoTypeInformation -Append
    $file=Join-Path "$dir\Saved" $jobs[$name]
    if ($process.ExitCode -ne 0 -or !(Test-Path -LiteralPath $file) -or
        (Select-String -LiteralPath $log -Pattern 'Fatal error|Error:|ensure condition failed' -Quiet)) {
        throw "Check $name output and $log"
    }
    if ($name -eq 'CoreCheck') {
        if (!(Select-String -LiteralPath $log -SimpleMatch 'All six core checks passed' -Quiet)) {throw 'Incomplete guided check.'}
        $records=@(Get-ChildItem -LiteralPath "$dir\Saved\Trials" -Recurse -Filter record.json)
        if ($records.Count -ne 6) {throw 'Expected six trial bundles.'}
        $counts=@{}
        foreach ($record in $records) {
            $trial=Get-Content -LiteralPath $record.FullName -Raw -Encoding utf8 | ConvertFrom-Json
            if ($trial.status -ne 'Completed' -or $trial.tracks.Count -ne 2) {throw 'Incomplete trial.'}
            $counts[$trial.referenceId]++
            foreach ($f in 'report.html','samples.csv','complete.txt') {
                if (!(Test-Path -LiteralPath (Join-Path $record.DirectoryName $f))) {throw "Missing $f"}
            }
        }
        foreach ($id in 'fall','cold','external') {if ($counts[$id] -ne 2) {throw "Check $id"}}
    } else {
        $rows=@(Import-Csv -LiteralPath $file)
        $expected=if ($name -eq 'LabPair') {1} else {9}
        if ($rows.Count -ne $expected -or ($rows|Where-Object {[double]$_.wall_s -le 0 -or
            ($name -ne 'LabHeadless' -and ($_.width -ne 1920 -or $_.height -ne 1080))})) {throw "Unexpected measurements in $file"}
        Get-Content $file
    }
}
Get-Content "$output\process.csv"
