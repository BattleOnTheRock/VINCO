# ViceHook Windows build runner (PowerShell 5.1 compatible)
# Intentionally has NO parameters: this prevents interactive prompts caused by
# a stale/incorrect caller and avoids cmd.exe quoting of paths with spaces/umlauts.
$ErrorActionPreference = 'Stop'

# PSScriptRoot is ...\tools; the project root is its parent.
$ProjectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if (-not (Test-Path -LiteralPath $ProjectRoot -PathType Container)) {
    [Console]::Error.WriteLine("Project directory not found: $ProjectRoot")
    exit 2
}

$LogDirectory = Join-Path $ProjectRoot 'logs'
try {
    [System.IO.Directory]::CreateDirectory($LogDirectory) | Out-Null
} catch {
    [Console]::Error.WriteLine("Cannot create log directory '$LogDirectory': $($_.Exception.Message)")
    exit 3
}

# Include PID as well as timestamp so two launches in the same second never
# overwrite each other's logs.
$LogStamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$LogPath = Join-Path $LogDirectory ("build-{0}-{1}.log" -f $LogStamp, $PID)
$script:Utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$script:LogWritable = $true
$script:FailureExitCode = 1

try {
    [System.IO.File]::WriteAllText($LogPath, "ViceHook build log`r`n", $script:Utf8NoBom)
} catch {
    [Console]::Error.WriteLine("Cannot create log file '$LogPath': $($_.Exception.Message)")
    exit 3
}

function Write-BuildLog {
    param(
        [AllowEmptyString()]
        [string]$Message = ''
    )

    $entry = "[{0}] {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'), $Message
    [Console]::WriteLine($entry)

    if ($script:LogWritable) {
        try {
            [System.IO.File]::AppendAllText(
                $script:LogPath,
                $entry + [Environment]::NewLine,
                $script:Utf8NoBom
            )
        } catch {
            # Do not recurse into Write-BuildLog if the disk/log becomes unavailable.
            $script:LogWritable = $false
            [Console]::Error.WriteLine("WARNING: logging stopped: $($_.Exception.Message)")
        }
    }
}

function Invoke-LoggedCommand {
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [Parameter(Mandatory = $true)][string[]]$ArgumentList,
        [Parameter(Mandatory = $true)][string]$Description
    )

    Write-BuildLog ''
    Write-BuildLog "=== $Description ==="
    Write-BuildLog ("COMMAND: {0} {1}" -f $FilePath, ($ArgumentList -join ' '))

    $resolved = Get-Command -Name $FilePath -ErrorAction SilentlyContinue
    if ($null -eq $resolved -and -not (Test-Path -LiteralPath $FilePath -PathType Leaf)) {
        $script:FailureExitCode = 2
        throw "Required command not found: $FilePath"
    }

    # Reset first so a command that fails to launch cannot inherit an old code.
    $global:LASTEXITCODE = 0

    # Native stdout and stderr are merged and streamed line-by-line to both
    # console and logfile. Argument splatting preserves spaces in individual args.
    & $FilePath @ArgumentList 2>&1 | ForEach-Object {
        $line = [string]$_
        [Console]::WriteLine($line)
        if ($script:LogWritable) {
            try {
                [System.IO.File]::AppendAllText(
                    $script:LogPath,
                    $line + [Environment]::NewLine,
                    $script:Utf8NoBom
                )
            } catch {
                $script:LogWritable = $false
                [Console]::Error.WriteLine("WARNING: logging stopped: $($_.Exception.Message)")
            }
        }
    }

    $commandExitCode = $global:LASTEXITCODE
    if ($null -eq $commandExitCode) { $commandExitCode = 0 }
    Write-BuildLog "EXIT CODE: $commandExitCode"

    if ([int]$commandExitCode -ne 0) {
        $script:FailureExitCode = [int]$commandExitCode
        throw "Step failed: $Description (exit code $commandExitCode)"
    }
}

$started = Get-Date
$success = $false
$locationPushed = $false
try {
    Push-Location -LiteralPath $ProjectRoot -ErrorAction Stop
    $locationPushed = $true

    Write-BuildLog 'ViceHook Windows build started'
    Write-BuildLog "Project: $ProjectRoot"
    Write-BuildLog "Log file: $LogPath"
    Write-BuildLog "PowerShell: $($PSVersionTable.PSVersion)"
    Write-BuildLog "OS: $([Environment]::OSVersion.VersionString)"

    Invoke-LoggedCommand -FilePath 'cmake' -ArgumentList @('-S', '.', '-B', 'build') -Description 'CMake configure'
    Invoke-LoggedCommand -FilePath 'cmake' -ArgumentList @('--build', 'build', '--config', 'Release', '--parallel') -Description 'Build all targets (Release)'

    $reloadTest = Join-Path $ProjectRoot 'build\Release\reloadtest.exe'
    $testPlugin = Join-Path $ProjectRoot 'build\Release\testplugin.asi'
    if (-not (Test-Path -LiteralPath $reloadTest -PathType Leaf)) {
        $script:FailureExitCode = 4
        throw "Expected reload test executable not found: $reloadTest"
    }
    if (-not (Test-Path -LiteralPath $testPlugin -PathType Leaf)) {
        $script:FailureExitCode = 4
        throw "Expected test plugin not found: $testPlugin"
    }
    Invoke-LoggedCommand -FilePath $reloadTest -ArgumentList @($testPlugin) -Description 'Plugin reload / shutdown test'

    Invoke-LoggedCommand -FilePath 'ctest' -ArgumentList @('--test-dir', 'build', '-C', 'Release', '--output-on-failure') -Description 'CTest suite'
    Invoke-LoggedCommand -FilePath 'cmake' -ArgumentList @('--install', 'build', '--config', 'Release', '--prefix', 'package') -Description 'Install package'

    Write-BuildLog ''
    Write-BuildLog 'SUCCESS: build, reload test, CTest and install completed.'
    Write-BuildLog ("Package directory: {0}" -f (Join-Path $ProjectRoot 'package'))
    $success = $true
}
catch {
    Write-BuildLog ''
    Write-BuildLog ("ERROR: {0}" -f $_.Exception.Message)
    Write-BuildLog 'FAILED: build stopped. See the command output above for the first failing step.'
    if ($script:FailureExitCode -eq 0) { $script:FailureExitCode = 1 }
}
finally {
    $elapsed = (Get-Date) - $started
    Write-BuildLog ("Duration: {0:hh\:mm\:ss}" -f $elapsed)
    Write-BuildLog "Log file: $LogPath"
    if ($locationPushed) { Pop-Location }
}

if ($success) { exit 0 }
exit $script:FailureExitCode
