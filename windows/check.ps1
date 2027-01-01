# For the build machine only: installs the finished package, starts the app, takes a picture, loads the VST3 in a small host and removes everything again.
$ErrorActionPreference = 'Stop'; Set-Location "$PSScriptRoot/.."; $bad = @()
if (-not $env:CI) { throw 'This script installs and removes Glutkern. It is meant for the build machine.' }
$pics = "$PWD/.test/pictures"; New-Item -ItemType Directory -Force $pics | Out-Null
$setup = Get-ChildItem dist/*Setup.exe | Select-Object -First 1; if (-not $setup) { throw 'No installer in dist' }
$p = Start-Process $setup.FullName '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait -PassThru; Write-Host "Installer: exit $($p.ExitCode)"
$app = "$env:ProgramFiles\Glutkern\Glutkern.exe"; $vst = "$env:CommonProgramFiles\VST3\Glutkern.vst3"
foreach ($f in $app, $vst) { if (Test-Path $f) { Write-Host "Installed: $f" } else { $bad += "missing $f" } }

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$p = Start-Process $app -PassThru; Start-Sleep 20; $p.Refresh()
if ($p.HasExited) { $bad += "app ended by itself, exit $($p.ExitCode)" } else {
  Write-Host ("App runs: window '{0}', {1:N0} MB, {2:N1} s processor time in 20 s" -f $p.MainWindowTitle, ($p.WorkingSet64 / 1MB), $p.TotalProcessorTime.TotalSeconds)
  if ($p.MainWindowHandle -eq 0) { $bad += 'app shows no window' }
  $b = [Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = [Drawing.Bitmap]::new($b.Width, $b.Height); $g = [Drawing.Graphics]::FromImage($i); $g.CopyFromScreen($b.Location, [Drawing.Point]::Empty, $b.Size); $i.Save("$pics/app.png")
  $null = $p.CloseMainWindow(); if (-not $p.WaitForExit(15000)) { $bad += 'app does not close'; $p.Kill() } else { Write-Host "App closed: exit $($p.ExitCode)" }
}
$env:GK_EDITOR = 1; $out = & glutkern/build/HostCheck_artefacts/Release/HostCheck.exe $vst 2>&1 | Out-String; Write-Host "VST3: $out"; if ($out -notmatch 'endlich ja' -or $out -notmatch 'Fenster [1-9]') { $bad += 'VST3 did not run' }
$t = "$PWD/glutkern/build/GlutkernTests_artefacts/Release/GlutkernTests.exe"
& $t bench "$PWD/.test/models" | Tee-Object "$PWD/.test/log/bench.txt" | Out-Host; if ($LASTEXITCODE) { $bad += "bench ended with $LASTEXITCODE" }
& $t boardbild "$PWD/.test/models" $pics de | Out-Null; & $t songbild "$PWD/.test/models" $pics de | Out-Null; & $t auftrittbild "$PWD/.test/models" $pics en | Out-Null
$un = Get-ChildItem "$env:ProgramFiles\Glutkern\unins*.exe" | Select-Object -First 1; Start-Process $un.FullName '/VERYSILENT' -Wait; Start-Sleep 3; if (Test-Path $app) { $bad += 'uninstall left the app' }
if ($bad) { $bad | ForEach-Object { Write-Host "FAILED: $_" }; exit 1 }; Write-Host 'Package works.'; exit 0
