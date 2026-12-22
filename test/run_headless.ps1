# Builds and runs test/headless: regression checks inside libobs, without starting OBS Studio.
# Needs the plugin built in build/ and a portable OBS (only its DLLs and shaders are used, nothing is written there).
param([string]$Portable = (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) "obs-portable"),
      [string]$ObsSource, [ValidateSet("libobs-d3d11", "libobs-opengl")][string]$Renderer = "libobs-d3d11")
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$build = Join-Path $root "build\headless"
if (-not $ObsSource) { $ObsSource = Join-Path $root ".deps\obs-studio" }
cmake -S "$PSScriptRoot\headless" -B $build -A x64 "-DOBS_SOURCE_DIR=$ObsSource" | Out-Null
if ($LASTEXITCODE) { throw "configure failed" }
cmake --build $build --config Release | Select-String "error|warning C" | ForEach-Object { $_.Line }
if ($LASTEXITCODE) { throw "build failed" }
$env:PATH = "$Portable\bin\64bit;$env:PATH"
& "$build\Release\kagee-headless.exe" "$root\build\Release\kagee.dll" "$root\data" "$Portable\data\libobs" $Renderer
exit $LASTEXITCODE
