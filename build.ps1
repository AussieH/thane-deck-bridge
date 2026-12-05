$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $here

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'Visual Studio is not installed (no vswhere.exe).' }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'No Visual Studio with the MSVC x64 tools. In the Visual Studio Installer, add "Desktop development with C++".' }

$missing = @()
$sdk = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\Include'
if (-not (Test-Path $sdk)) { $missing += 'Windows 11 SDK' }
$cmakeDir = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin'
$ninjaDir = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja'
if (-not (Get-Command cmake -ErrorAction SilentlyContinue) -and -not (Test-Path (Join-Path $cmakeDir 'cmake.exe'))) { $missing += 'C++ CMake tools for Windows' }
$vcpkg = if ($env:VCPKG_ROOT -and (Test-Path (Join-Path $env:VCPKG_ROOT 'vcpkg.exe'))) { $env:VCPKG_ROOT } else { Join-Path $vs 'VC\vcpkg' }
if (-not (Test-Path (Join-Path $vcpkg 'scripts\buildsystems\vcpkg.cmake'))) { $missing += 'vcpkg package manager' }
if ($missing.Count) {
  Write-Host "Missing from Visual Studio ($vs):" -ForegroundColor Yellow
  $missing | ForEach-Object { Write-Host "  - $_" }
  Write-Host 'Open the Visual Studio Installer, Modify, tick "Desktop development with C++" and the items above, then run this again.'
  exit 1
}

$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
cmd /c "`"$vcvars`" >nul && set" | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($matches[1], $matches[2]) } }
$env:PATH = "$cmakeDir;$ninjaDir;$env:PATH"
$env:VCPKG_ROOT = $vcpkg

cmake --preset release
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build --preset release
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& (Join-Path $here 'build\release\core_tests.exe')
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$dll = Join-Path $here 'build\release\ThaneDeckBridge.dll'
if (-not (Test-Path $dll)) { throw "The build finished but $dll is not there." }
Write-Host "Built $dll"
Write-Host 'Next: npm run bridge:pack (from the repo root) for the Vortex zip in dist\.'
