[CmdletBinding()]
param([string]$EngineRoot = $env:UE58_ROOT)
$ErrorActionPreference = 'Stop'
if (!$EngineRoot) { $EngineRoot = Join-Path $env:ProgramFiles 'Epic Games\UE_5.8' }
$root = Split-Path -Parent $PSScriptRoot
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project = Join-Path $root 'PhysiologyLab.uproject'
$run = Join-Path $root ('Saved\Benchmarks\' + [guid]::NewGuid().ToString('N'))
New-Item -Path $run -ItemType Directory -Force | Out-Null
Write-Host "Running 12 pairs in $run"
& $editor $project -game -RenderOffscreen -windowed -ResX=1280 -ResY=800 -ForceRes -benchmark -fps=60 -NoVSync -seconds=190 -unattended -nop4 -nosound -NoLiveCoding -NoSplash '-ExecCmds=r.ScreenPercentage 90,r.ShadowQuality 2,r.AntiAliasingMethod 2,r.Streaming.PoolSize 384' "-UserDir=$run" "-AbsLog=$run\run.log" -FallSmoke | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Unreal failed. Review $run\run.log" }
$records = @(Get-ChildItem -LiteralPath "$run\Saved\Trials\Sandbox" -Recurse -File -Filter record.json | Sort-Object LastWriteTimeUtc)
if ($records.Count -ne 12) { throw "Expected 12 reports, found $($records.Count)" }
$number = 0
$rows = foreach ($file in $records) {
    $number++
    $record = Get-Content -LiteralPath $file.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($record.status -ne 'Completed' -or $record.tracks.Count -ne 2) { throw "Incomplete pair $number" }
    foreach ($i in 0,1) {
        $t = $record.tracks[$i]
        $f = $t.fall
        $first = $f.contacts[0]
        $body = $t.final
        $lost = 0.0
        foreach ($site in $body.injuries) { $lost += $site.bloodLostLitres }
        $balance = $body.normalBloodLitres + $body.bloodReplacedLitres + $body.plasmaReplenishedLitres + $body.regeneratedLitres - $lost - $body.bloodLitres
        if ([math]::Abs($balance) -gt 1e-8 -or [math]::Abs($lost - $body.totalBloodLostLitres) -gt 1e-8 -or
            [math]::Abs($lost - $body.externalLossLitres - $body.internalLossLitres) -gt 1e-8 -or
            $t.floorLitres -gt ($body.externalLossLitres + 1e-8)) { throw "Loss mismatch in pair $number" }
        $a = $record.tracks[0]
        if ($a.fall.launchMps -ne $f.launchMps -or $a.fall.spinDegS -ne $f.spinDegS -or
            $t.profile.massKg -ne $a.profile.massKg -or $t.name -notlike 'Quinn*' -or
            $a.fall.heightM -ne $f.heightM -or $a.fall.requested -ne $f.requested) { throw "Unmatched start in pair $number" }
        [pscustomobject][ordered]@{
            Pair = $number
            Lane = @('A','B')[$i]
            ID = $record.id
            Mode = $f.mode
            HeightM = $f.heightM
            Surface = $f.surface
            Requested = $f.requested
            FirstBone = $first.bone
            Match = $f.match
            Fallback = $f.fallback
            Omitted = $f.omitted
            Contacts = $f.contacts.Count
            Frames = $f.poses.Count
            FirstAfterReleaseS = [math]::Round($first.sceneS - $f.releaseS,5)
            ClosingMps = [math]::Round($first.approachMps,4)
            PeakNs = [math]::Round($t.peakImpulseNs,4)
            TravelCm = [math]::Round($f.peakTravelCm,4)
            Findings = $body.injuries.Count
            InitialMl = [math]::Round($body.initialLossLitres * 1000,4)
            LostMl = [math]::Round($lost * 1000,4)
        }
    }
}
$rows | Export-Csv -NoTypeInformation -Encoding UTF8 -LiteralPath "$run\drops.csv"
$rows | Format-Table Pair,Lane,Surface,Requested,FirstBone,Match,PeakNs,TravelCm,Findings,LostMl
$matrix = @($rows | Where-Object { $_.Mode -eq 'Physics' -and $_.Requested -eq 'Left side' -and $_.HeightM -eq 2.5 -and $_.Lane -eq 'B' })
$spread = foreach ($name in 'Concrete','Mat 10 cm','Mat 30 cm') {
    $group = @($matrix | Where-Object Surface -eq $name)
    if ($group.Count -ne 3) { throw "Missing repeats for $name" }
    $impulses = $group | Measure-Object PeakNs -Minimum -Maximum -Average
    $travel = $group | Measure-Object TravelCm -Minimum -Maximum -Average
    [pscustomobject][ordered]@{Surface=$name; Repeats=$group.Count; MinNs=$impulses.Minimum; MeanNs=$impulses.Average; MaxNs=$impulses.Maximum; MinCm=$travel.Minimum; MeanCm=$travel.Average; MaxCm=$travel.Maximum}
}
$spread | Export-Csv -NoTypeInformation -Encoding UTF8 -LiteralPath "$run\variation.csv"
$spread | Format-Table
Write-Host "Reports and measured variation in $run"
if (@($rows | Where-Object { $_.Fallback -or $_.Omitted -or !$_.Contacts -or !$_.Frames }).Count) { throw 'Contact coverage incomplete. Review the CSV.' }
if (@($rows | Where-Object { $_.Mode -eq 'Authored case' -and $_.Findings -eq 0 }).Count -ne 2) { throw 'No-injury control failed.' }
if (!($rows | Where-Object Match -eq 'Mismatch')) { throw 'No mismatch observed on this solver run. Inspect the recorded landings.' }
