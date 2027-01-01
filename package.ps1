# Builds Glutkern and packs app and VST3 into dist: an installer (needs Inno Setup 6) and a .zip. Installs nothing. Files are not signed.
$ErrorActionPreference = 'Stop'; Set-Location $PSScriptRoot
$v = [regex]::Match((Get-Content glutkern/CMakeLists.txt -Raw), '(?m)^project\(Glutkern VERSION ([0-9.]+)').Groups[1].Value; if (-not $v) { throw 'No version found in glutkern/CMakeLists.txt' }
./build.ps1 Glutkern_Standalone Glutkern_VST3
$r = 'glutkern/build/Glutkern_artefacts/Release'; $s = 'glutkern/build/win'; Remove-Item $s -Recurse -Force -ErrorAction Ignore; New-Item -ItemType Directory -Force "$s/Licences", dist | Out-Null
Copy-Item "$r/Standalone/Glutkern.exe" $s; Copy-Item "$r/VST3/Glutkern.vst3" $s -Recurse; Get-ChildItem $s -Recurse -Include *.lib, *.exp, *.pdb, *.ilk | Remove-Item
Copy-Item (Get-ChildItem glutkern/build -Recurse -Filter icon.ico | Select-Object -First 1).FullName "$s/Glutkern.ico"
$l = "$s/Licences"; $n = 'glutkern/libs/NeuralAmpModelerCore'; $m = (Resolve-Path glutkern/libs/JUCE/modules).Path
Copy-Item LICENSE "$l/Glutkern.txt"; Copy-Item THIRD_PARTY.md "$l/THIRD_PARTY.txt"; Copy-Item docs/licences/*.txt $l; Copy-Item glutkern/libs/JUCE/LICENSE.md "$l/JUCE.txt"; Copy-Item "$n/LICENSE" "$l/NeuralAmpModelerCore.txt"; Copy-Item "$n/Dependencies/AudioDSPTools/LICENSE" "$l/AudioDSPTools.txt"
Copy-Item (Get-ChildItem glutkern/build/packages/Microsoft.Web.WebView2.* | Select-Object -First 1 | Join-Path -ChildPath LICENSE.txt) "$l/WebView2.txt"
Get-ChildItem "$n/Dependencies/eigen/COPYING.*" | ForEach-Object { Copy-Item $_ "$l/eigen-$($_.Extension.TrimStart('.')).txt" }
Get-ChildItem $m -Recurse -File | Where-Object { $_.Name -match '^(LICENSE|COPYING)|Licen[cs]e\.txt$' -and $_.FullName -notmatch '[\\/](AAX|oboe)[\\/]' } | ForEach-Object { Copy-Item $_ "$l/JUCE-$($_.DirectoryName.Substring($m.Length + 1) -replace '[\\/]', '_').txt" }
(Get-Content docs/windows-readme.txt -Raw -Encoding utf8).Replace('@VERSION@', $v) | Set-Content "$s/Read me - Lies mich.txt" -Encoding utf8BOM
$zip = "dist/Glutkern-$v-Windows-x64.zip"; Remove-Item $zip -ErrorAction Ignore; Compress-Archive (Get-ChildItem $s -Exclude Glutkern.ico) $zip
$iscc = @((Get-Command iscc -ErrorAction Ignore).Source, "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if ($iscc) { & $iscc /Q "/DVersion=$v" windows/glutkern.iss; if ($LASTEXITCODE) { throw 'Inno Setup failed' } } else { Write-Warning 'Inno Setup 6 not found, only the .zip was made.' }
Get-ChildItem dist/*Windows* -Exclude *.sha256 | ForEach-Object { "$((Get-FileHash $_).Hash.ToLower())  $($_.Name)" | Set-Content "$_.sha256"; Write-Host "Done: $_" }
