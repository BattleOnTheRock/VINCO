# VINCO setup and build: checks the PC, finds (or offers to install) the build tools, builds the mod, runs the
# tests and copies the finished files into <repository>\mods.
#
# Started by SETUP-AND-BUILD.bat. Options (also accepted by the .bat):
#   /check      only check the PC and the tools; install nothing, build nothing
#   /noinstall  never offer installs; stop if a required tool is missing
#
# Nothing is installed without the user typing Y. Installs use winget (Windows Package Manager) with the official
# package ids below; winget shows the publisher's licence terms itself.

$ErrorActionPreference = 'Stop'
$CheckOnly = $args -contains '/check' -or $args -contains '-check' -or $args -contains '--check'
$NoInstall = $args -contains '/noinstall' -or $args -contains '-noinstall' -or $args -contains '--noinstall'

$Root = Split-Path -Parent $PSScriptRoot
$LogDir = Join-Path $Root 'logs'
try { New-Item -ItemType Directory -Force -Path $LogDir | Out-Null } catch { }  # Write-Line says so when the log cannot be written
$LogFile = Join-Path $LogDir ("setup-{0}.log" -f (Get-Date -Format 'yyyyMMdd-HHmmss'))
$script:Problems = New-Object System.Collections.Generic.List[string]

$script:LogWorks = $true

function Write-Line([string]$text = '', [string]$colour = 'Gray') {
    # To the window, and with the time in front to the log file (UTF-8). A log that cannot be written stops nothing.
    Write-Host $text -ForegroundColor $colour
    if (-not $script:LogWorks) { return }
    try { [IO.File]::AppendAllText($LogFile, "$(Get-Date -Format 'HH:mm:ss')  $text`r`n", (New-Object System.Text.UTF8Encoding($false))) }
    catch {
        $script:LogWorks = $false
        Write-Host "The log $LogFile cannot be written ($($_.Exception.GetBaseException().Message)). Going on without it." -ForegroundColor Yellow
    }
}

# Plain words as marks: the window of an old PowerShell shows symbols as boxes.
function Write-Good([string]$text) { Write-Line "  ok    $text" 'Green' }
function Write-Hint([string]$text) { Write-Line "  note  $text" 'Yellow' }
function Write-Fault([string]$text) { Write-Line "  FAIL  $text" 'Red'; $script:Problems.Add($text) }
function Write-Head([string]$text) { Write-Line; Write-Line $text 'Cyan' }

function Update-SessionPath {
    # After an install the new folders are in the registry PATH, not yet in this window's PATH.
    $machine = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    $user = [Environment]::GetEnvironmentVariable('Path', 'User')
    $env:Path = ($machine, $user | Where-Object { $_ }) -join ';'
}

function Ask-Yes([string]$question) {
    if ($CheckOnly -or $NoInstall) { return $false }
    try { $answer = Read-Host ($question + ' [Y/N]') } catch { return $false }
    return $answer -match '^(y|yes|j|ja)$'
}

function Install-WithWinget([string]$name, [string]$id, [string[]]$extra = @()) {
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
        Write-Hint "winget is not available. Install $name by hand (see README, 'Building by hand')."
        return $false
    }
    if (-not (Ask-Yes "Install $name now with winget (package $id)?")) { return $false }
    # --source winget: only the community list the ids above are from. Without it winget looks in every source that is set up on this PC, also
    # one that somebody added, and the Microsoft Store, where another publisher may hold the same id.
    Write-Line "  winget install --id $id -e --source winget $($extra -join ' ')"
    & winget install --id $id -e --source winget @extra
    Update-SessionPath
    return $LASTEXITCODE -eq 0
}

function Find-VisualStudio {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { return $null }
    $path = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($path) { return ($path | Select-Object -First 1) }
    return $null
}

function Find-CMake([string]$vsPath) {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    if ($vsPath) {
        # Visual Studio ships its own CMake; use it for this window.
        $bundled = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin'
        if (Test-Path (Join-Path $bundled 'cmake.exe')) {
            $env:Path = "$bundled;$env:Path"
            return (Join-Path $bundled 'cmake.exe')
        }
    }
    return $null
}

function Find-Python {
    foreach ($candidate in @('py', 'python')) {
        $cmd = Get-Command $candidate -ErrorAction SilentlyContinue
        if (-not $cmd) { continue }
        if ($cmd.Source -like '*WindowsApps*') { continue }  # the Microsoft Store stub, not a real Python
        try {
            $v = if ($candidate -eq 'py') { & py -3 --version 2>&1 } else { & python --version 2>&1 }
            if ("$v" -match 'Python 3\.(\d+)') { return @{ Cmd = $candidate; Version = "$v".Trim() } }
        } catch { }
    }
    return $null
}

Write-Line '============================================================' 'Cyan'
Write-Line ' VINCO - setup and build' 'Cyan'
Write-Line (" Repository: {0}" -f $Root) 'Cyan'
if ($CheckOnly) { Write-Line ' Mode: check only (nothing is installed or built)' 'Cyan' }
Write-Line '============================================================' 'Cyan'

# ---- 1. PC ---------------------------------------------------------------------------------------------------
Write-Head '1/5  PC'
$os = Get-CimInstance Win32_OperatingSystem
if ([Environment]::Is64BitOperatingSystem) { Write-Good ("{0} (build {1}, 64-bit)" -f $os.Caption, $os.BuildNumber) }
else { Write-Fault 'Windows is 32-bit: the mod needs 64-bit Windows 10 or 11' }
if ([int]$os.BuildNumber -lt 17763) { Write-Hint 'Windows older than 10 (1809): winget and the build tools may not install' }
Write-Good ("PowerShell {0}" -f $PSVersionTable.PSVersion)
$drive = (Get-Item $Root).PSDrive
$freeGb = [math]::Round($drive.Free / 1GB, 1)
if ($freeGb -lt 2) { Write-Fault "only $freeGb GB free on drive $($drive.Name): the build needs about 2 GB" }
elseif ($freeGb -lt 12) { Write-Hint "$freeGb GB free on drive $($drive.Name): enough to build, not enough to install Visual Studio Build Tools (about 8-10 GB)" }
else { Write-Good "$freeGb GB free on drive $($drive.Name)" }
try { [void][System.Net.Dns]::GetHostAddresses('github.com'); Write-Good 'internet reachable (the build downloads MinHook and Lua)' }
catch { Write-Hint 'github.com not reachable: the first build downloads MinHook and Lua and will fail offline' }

# ---- 2. Repository folders -----------------------------------------------------------------------------------
Write-Head '2/5  Repository folders'
foreach ($need in @('CMakeLists.txt', 'cmake', 'hook', 'menu', 'sdk\vinco', 'mods-builtin', 'lang', 'tests', 'tools\build-windows.ps1', 'assets\brand\VINCO_Logo.png')) {
    if (Test-Path (Join-Path $Root $need)) { Write-Good $need } else { Write-Fault "missing in the repository: $need (download the repository again)" }
}
foreach ($optional in @('VINCO_BaseCatalog.tsv', 'VINCO_ModelNames.tsv', 'VINCO_Thumbs.tsv', 'thumbs')) {
    if (Test-Path (Join-Path $Root $optional)) { Write-Good "$optional (picture and name library, will be installed)" }
    else { Write-Hint "$optional not present: the menu works without it, but shows no names or pictures (README, 'Picture and name library')" }
}

if (Test-Path (Join-Path $Root 'mapnames')) { Write-Good 'mapnames (names for the world map, will be installed)' }
else { Write-Hint "mapnames not present: the menu works without it, but 'Names on the world map' has no names" }

# ---- 3. Build tools ------------------------------------------------------------------------------------------
Write-Head '3/5  Build tools'
if (Get-Command git -ErrorAction SilentlyContinue) { Write-Good ("Git: " + (& git --version)) }
elseif ((Install-WithWinget 'Git' 'Git.Git') -and (Get-Command git -ErrorAction SilentlyContinue)) { Write-Good 'Git installed' }
else { Write-Fault 'Git (https://git-scm.com) - needed to fetch MinHook' }

$vs = Find-VisualStudio
if ($vs) { Write-Good "Visual Studio C++ tools: $vs" }
else {
    $vsArgs = @('--override', '--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended')
    if ((Install-WithWinget 'Visual Studio 2022 Build Tools (C++ workload, about 8 GB)' 'Microsoft.VisualStudio.2022.BuildTools' $vsArgs) -and ($vs = Find-VisualStudio)) {
        Write-Good "Visual Studio C++ tools installed: $vs"
    } else { Write-Fault 'Visual Studio 2022 or Build Tools 2022 with "Desktop development with C++"' }
}

$cmake = Find-CMake $vs
if ($cmake) {
    $cv = (& $cmake --version | Select-Object -First 1)
    if ($cv -match '(\d+)\.(\d+)' -and ([int]$Matches[1] -gt 3 -or ([int]$Matches[1] -eq 3 -and [int]$Matches[2] -ge 21))) { Write-Good "$cv ($cmake)" }
    else { Write-Fault "$cv is too old: CMake 3.21 or newer is needed" }
} elseif ((Install-WithWinget 'CMake' 'Kitware.CMake') -and ($cmake = Find-CMake $vs)) { Write-Good "CMake installed: $cmake" }
else { Write-Fault 'CMake 3.21+ (https://cmake.org/download)' }

$py = Find-Python
if ($py) { Write-Good ("{0} (for the Python tests)" -f $py.Version) }
elseif ((Install-WithWinget 'Python 3.12 (optional, for the Python tests)' 'Python.Python.3.12') -and ($py = Find-Python)) { Write-Good "Python installed: $($py.Version)" }
else { Write-Hint 'Python 3 not found: the build works, the Python tests are skipped' }

if ($script:Problems.Count -gt 0) {
    Write-Line ''
    Write-Line 'Missing before the mod can be built:' 'Red'
    $script:Problems | ForEach-Object { Write-Line "  - $_" 'Red' }
    Write-Line "Log: $LogFile"
    exit 1
}
if ($CheckOnly) {
    Write-Line ''
    Write-Line 'Check finished: everything needed for the build is there.' 'Green'
    Write-Line "Log: $LogFile"
    exit 0
}

# ---- 4. Build and tests --------------------------------------------------------------------------------------
Write-Head '4/5  Build and tests'
& powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Root 'tools\build-windows.ps1')
if ($LASTEXITCODE -ne 0) {
    Write-Line "Build FAILED (exit code $LASTEXITCODE). The newest logs\build-*.log says why (OPEN-LATEST-LOG.bat)." 'Red'
    exit $LASTEXITCODE
}
Write-Good 'build, CTest and package'
if ($py) {
    # Every Python test there is, but for those CTest has just run (tools/release_gate.py takes the same list).
    $ran = [IO.File]::ReadAllText((Join-Path $Root 'build\CTestTestfile.cmake'))
    $tests = @(Get-ChildItem (Join-Path $Root 'tests') -Filter '*_test.py') + @(Get-Item (Join-Path $Root 'tests\source_sanity.py')) | Where-Object { -not $ran.Contains($_.Name) }
    Push-Location $Root
    try {
        foreach ($t in $tests) {
            # A program that writes to its error output must not stop this script: its exit code counts.
            $ErrorActionPreference = 'Continue'
            $with = @("tests\$($t.Name)")
            if ([IO.File]::ReadAllText($t.FullName).Contains('argv[1]')) { $with += '.' }  # the source folder, for those that ask for it (as in CMakeLists.txt)
            $out = if ($py.Cmd -eq 'py') { & py -3 -I @with 2>&1 } else { & python -I @with 2>&1 }
            $code = $LASTEXITCODE
            $ErrorActionPreference = 'Stop'
            $skipped = "$($out | Where-Object { "$_" -match 'SKIPPED' } | Select-Object -First 1)"
            if ($code -eq 0 -and $skipped) { Write-Hint $skipped } elseif ($code -eq 0) { Write-Good $t.BaseName } else { Write-Line ($out | Out-String) 'Red'; Write-Fault "Python test $($t.BaseName) failed" }
        }
    } finally { Pop-Location; $ErrorActionPreference = 'Stop' }
    if ($script:Problems.Count -gt 0) { Write-Line "Log: $LogFile"; exit 1 }
}

# ---- 5. Copy into <repository>\mods --------------------------------------------------------------------------
Write-Head '5/5  Copy into the mods folder of the repository'
$bin = Join-Path $Root 'package\bin'
$mods = Join-Path $Root 'mods'
if (Test-Path $mods) {
    # What an earlier run left goes aside: files of two versions must not lie in one folder.
    $aside = Join-Path $Root 'build\mods-before'
    if (Test-Path $aside) { [IO.Directory]::Delete($aside, $true) }  # a link inside goes, not what it leads to
    Move-Item $mods $aside
    Write-Good 'the last result is in build\mods-before'
}
New-Item -ItemType Directory -Force -Path $mods | Out-Null
Copy-Item -Path (Join-Path $bin '*') -Destination $mods -Recurse -Force
foreach ($page in @('LICENSE.md', 'LICENSE-EXPLAINED.md', 'NOTICE.md', 'CREDITS.md')) {
    Copy-Item -Path (Join-Path $Root $page) -Destination (Join-Path $mods 'VINCO') -Force
}
# The version and the list of files, as tools/make_release.py writes them: tools\install-vinco.ps1 needs both.
$version = if ([IO.File]::ReadAllText((Join-Path $Root 'CMakeLists.txt')) -match 'project\s*\(\s*VINCO\s+VERSION\s+([\d.]+)') { $Matches[1] } else { '0.0.0' }
[IO.File]::WriteAllText((Join-Path $mods 'VINCO\VINCO-VERSION.txt'), "$version`r`n")
$sha = [Security.Cryptography.SHA256]::Create()
$pages = 0
$rows = foreach ($f in Get-ChildItem $mods -File -Recurse | Sort-Object FullName) {
    $rel = $f.FullName.Substring($mods.Length + 1).Replace('\', '/')
    if ($rel -like 'VINCO/thumbs/*') { $pages++; continue }
    $stream = [IO.File]::OpenRead($f.FullName)
    try { ([BitConverter]::ToString($sha.ComputeHash($stream)) -replace '-', '').ToLowerInvariant() + '  ' + $rel } finally { $stream.Dispose() }
}
$first = "# VINCO ${version}: the files of this version with their SHA-256, without the pages in VINCO/thumbs ($pages picture pages)."
[IO.File]::WriteAllLines((Join-Path $mods 'VINCO\VINCO-FILES.txt'), [string[]](@($first) + $rows), (New-Object System.Text.UTF8Encoding($false)))
foreach ($f in Get-ChildItem $mods -File -Recurse | Where-Object { $_.Extension -in '.dll', '.asi' }) { Write-Good ("mods\{0}  ({1:N0} KB)" -f $f.FullName.Substring($mods.Length + 1), ($f.Length / 1KB)) }
Write-Good ("{0} files, {1} picture pages, {2} Lua mods" -f $rows.Count, $pages, @(Get-ChildItem (Join-Path $mods 'scripts') -Directory).Count)

Write-Line ''
Write-Line '============================================================' 'Green'
Write-Line " Done: VINCO $version. Copy everything in this folder into your layer's mods folder:" 'Green'
Write-Line ("   {0}" -f $mods) 'Green'
Write-Line ' VODKA: the "mods" folder beside vodka.exe. Other layers: docs\INSTALL.md' 'Green'
Write-Line ' Or, with a backup of the version you have there (game closed):' 'Green'
Write-Line '   powershell -ExecutionPolicy Bypass -File tools\install-vinco.ps1 -Mods "<your layer>\mods"' 'Green'
Write-Line ' Then start the game and press F4.' 'Green'
Write-Line '============================================================' 'Green'
Write-Line "Log: $LogFile"
exit 0
