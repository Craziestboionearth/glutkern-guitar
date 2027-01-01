# Builds Glutkern on Windows. Without arguments: app, VST3 and tests. With arguments: only those targets.
# Usage: ./build.ps1 [Glutkern_Standalone|Glutkern_VST3|GlutkernTests|HostCheck ...]
# Needs Visual Studio 2022 (or its Build Tools) with "Desktop development with C++" and the "C++ Clang tools", which include CMake and Ninja.
param([Parameter(ValueFromRemainingArguments)][string[]]$Targets)
$ErrorActionPreference = 'Stop'; Set-Location $PSScriptRoot
function Run { $exe, $rest = $args; & $exe @rest; if ($LASTEXITCODE) { throw "$exe failed ($LASTEXITCODE)" } }
if (-not $Targets) { $Targets = 'Glutkern_Standalone', 'Glutkern_VST3', 'GlutkernTests' }
if (-not (Test-Path glutkern/libs/JUCE/CMakeLists.txt) -or -not (Test-Path glutkern/libs/NeuralAmpModelerCore/Dependencies/eigen/CMakeLists.txt)) { Run git submodule update --init --recursive --depth 1 }

if (-not $env:VSCMD_VER) {
  $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  if (-not $vs) { throw 'Visual Studio with the C++ tools was not found.' }
  cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item -LiteralPath "env:$($Matches[1])" $Matches[2] } }
}
foreach ($d in "$env:VCINSTALLDIR\Tools\Llvm\x64\bin", "$env:ProgramFiles\LLVM\bin") { if (Test-Path "$d\clang-cl.exe") { $llvm = $d; break } }
if (-not $llvm) { throw 'clang-cl was not found. Add "C++ Clang tools for Windows" in the Visual Studio Installer.' }
$env:PATH = "$llvm;$env:PATH"

# WebView2 from Microsoft's NuGet feed, for the TONE3000 page
$version = '1.0.4443.33'; $hash = '88D0CE91B8921CD79F29564649972CEA032EC8220077CEF84CBFCE223910574061E345590DED3C78117F0CD0350C05A7BE742AA55C876E3D8B19D3F834AA7039'
$packages = "$PSScriptRoot/glutkern/build/packages"; $web = "$packages/Microsoft.Web.WebView2.$version"
if (-not (Test-Path "$web/build/native/include/WebView2.h")) {
  New-Item -ItemType Directory -Force $packages | Out-Null; $zip = "$packages/webview2.zip"; $ProgressPreference = 'SilentlyContinue'
  Invoke-WebRequest "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$version/microsoft.web.webview2.$version.nupkg" -OutFile $zip
  $got = (Get-FileHash $zip -Algorithm SHA512).Hash; if ($got -ne $hash) { Remove-Item $zip; throw "WebView2 package has an unexpected checksum: $got" }
  Expand-Archive $zip $web -Force; Remove-Item $zip
}
$cache = if (Get-Command sccache -ErrorAction Ignore) { '-DCMAKE_C_COMPILER_LAUNCHER=sccache', '-DCMAKE_CXX_COMPILER_LAUNCHER=sccache' } else { @() }      # optional, makes repeated builds faster
Run cmake -S glutkern -B glutkern/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_LINKER_TYPE=LLD "-DJUCE_WEBVIEW2_PACKAGE_LOCATION=$packages" @cache
$more = if ($env:CI) { '--', '-k', '0' } else { @() }      # the build machine shows all errors at once
Run cmake --build glutkern/build --parallel --target @Targets @more
Write-Host 'Done: glutkern/build/Glutkern_artefacts/Release'
