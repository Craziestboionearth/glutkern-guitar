# Runs test groups on Windows. Every run uses its own temporary library, so your real one stays untouched.
# Usage: ./test.ps1 [group ...]     $env:JOBS = 4 sets how many run at once
# Not here: video and mund. Camera features do not exist on Windows yet.
param([Parameter(ValueFromRemainingArguments)][string[]]$Groups)
$ErrorActionPreference = 'Stop'; Set-Location $PSScriptRoot
$exe = "$PSScriptRoot/glutkern/build/GlutkernTests_artefacts/Release/GlutkernTests.exe"; if (-not (Test-Path $exe)) { throw 'Run ./build.ps1 GlutkernTests first.' }
if (-not $Groups) { $Groups = -split 'core midi bestand ab auftritt bewegung board boost brummen drums effekte factory finder freeze gate griffbrett handy harmonizer kette langsam live looper messung midiaus morph nachklang pedale pegel poly ruhe saiten setlist sicherung song sustain synth talkbox tonmatch tuning umbau verlauf wechsel wege zusammen' }
$log = "$PSScriptRoot/.test/log"; Remove-Item .test -Recurse -Force -ErrorAction Ignore; New-Item -ItemType Directory -Force $log, .test/models | Out-Null
Copy-Item glutkern/libs/NeuralAmpModelerCore/example_models/wavenet_a1_standard.nam .test/models
$queue = [Collections.Queue]::new($Groups); $running = @(); $failed = $false; $jobs = if ($env:JOBS) { [int]$env:JOBS } else { 4 }
while ($queue.Count -or $running) {
  while ($queue.Count -and $running.Count -lt $jobs) {
    $g = $queue.Dequeue(); $p = Start-Process $exe -ArgumentList $g, "`"$PSScriptRoot/.test/models`"" -RedirectStandardOutput "$log/$g.txt" -RedirectStandardError "$log/$g.err.txt" -PassThru -NoNewWindow
    $null = $p.Handle; $running += [pscustomobject]@{ Name = $g; Process = $p; Start = Get-Date }
  }
  Start-Sleep -Milliseconds 300
  foreach ($r in @($running)) {
    $late = ((Get-Date) - $r.Start).TotalSeconds -gt 540; if (-not $r.Process.HasExited -and -not $late) { continue }
    if ($late -and -not $r.Process.HasExited) { $r.Process.Kill(); $r.Process.WaitForExit(); $code = 'timeout' } else { $r.Process.WaitForExit(); $code = $r.Process.ExitCode }
    $lines = @(Get-Content "$log/$($r.Name).txt" -Encoding utf8); $ok = @($lines -match '^ok').Count; $bad = @($lines -match '^FEHLER')
    Write-Host "$($r.Name): exit $code, $ok passed, $($bad.Count) failed"; $bad | ForEach-Object { Write-Host $_.Substring(0, [Math]::Min(260, $_.Length)) }
    if ($code -ne 0 -or $bad.Count -or $ok -eq 0) { $failed = $true }; $running = @($running | Where-Object { $_ -ne $r })
  }
}
if ($failed) { Write-Host 'FAILED, logs in .test/log'; exit 1 }; Write-Host 'All groups passed.'
