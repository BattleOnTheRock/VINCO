# VINCO test version: the normal version and the Release test, for testers (tests-in-game/README.md). PowerShell 5.1 compatible.
#   powershell -ExecutionPolicy Bypass -File tools\build-test-version.ps1
# Run tools\build-windows.ps1 first: that one builds everything, runs the tests and makes the folder package. This one builds the same source once
# more with -DVINCO_TEST_VERSION=ON, in folders of its own (build-test, package-test), so neither gets into the way of the other. Like the other
# it takes no parameters and never reuses object files. It installs nothing and changes nothing outside these two folders.
$ErrorActionPreference = 'Stop'
$Root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$Code = 1

function Invoke-Step([string]$what, [string]$program, [string[]]$with) {
    Write-Output ''
    Write-Output "=== $what ==="
    if (-not (Get-Command $program -ErrorAction SilentlyContinue)) { $script:Code = 2; throw "Required command not found: $program" }
    $ErrorActionPreference = 'Continue'  # 5.1 takes every line on the error output for an error; only the exit code counts
    $global:LASTEXITCODE = 0
    & $program @with 2>&1 | ForEach-Object { [string]$_ }
    if ($global:LASTEXITCODE -ne 0) { $script:Code = $global:LASTEXITCODE; throw "Step failed: $what (exit code $($global:LASTEXITCODE))" }
}

Push-Location -LiteralPath $Root
try {
    $configure = @('-S', '.', '-B', 'build-test', '-DVINCO_TEST_VERSION=ON')
    # The libraries by others that the normal build has fetched: the same files, and no second download.
    foreach ($name in 'minhook', 'lua') {
        $there = Join-Path $Root "build\_deps\$name-src"
        if (Test-Path -LiteralPath $there -PathType Container) { $configure += "-DFETCHCONTENT_SOURCE_DIR_$($name.ToUpperInvariant())=$there" }
    }
    Invoke-Step 'CMake configure (test version)' 'cmake' $configure
    Invoke-Step 'Build (test version, Release)' 'cmake' @('--build', 'build-test', '--config', 'Release', '--parallel', '--clean-first', '--target', 'VINCO', 'VINCOHook', 'VINCOForeign')
    foreach ($old in 'package-test\bin', 'package-test\SDK') {  # made anew, as in build-windows.ps1
        $old = Join-Path $Root $old
        if (Test-Path -LiteralPath $old) { [IO.Directory]::Delete($old, $true) }
    }
    Invoke-Step 'Install package-test' 'cmake' @('--install', 'build-test', '--config', 'Release', '--prefix', 'package-test')
    $module = Join-Path $Root 'package\bin\VINCO\VincoStudio.dll'  # the 3D module is the same in both
    if (Test-Path -LiteralPath $module -PathType Leaf) { [IO.File]::Copy($module, (Join-Path $Root 'package-test\bin\VINCO\VincoStudio.dll'), $true) }
    else { Write-Output 'NOTE: no VincoStudio.dll in package: the test version comes without the 3D module too' }
    Invoke-Step 'The mods of package-test are the ones its menu was built with' 'python' @('-I', '-B', 'tests\own_mods_test.py', '.', '--bin', 'package-test\bin')
    Write-Output ''
    Write-Output "SUCCESS: the test version is in $(Join-Path $Root 'package-test')"
    $Code = 0
} catch {
    Write-Output "ERROR: $($_.Exception.Message)"
    if ($Code -eq 0) { $Code = 1 }
} finally { Pop-Location }
exit $Code
