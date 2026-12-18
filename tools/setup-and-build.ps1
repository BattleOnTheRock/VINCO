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
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$LogFile = Join-Path $LogDir ("setup-{0}.log" -f (Get-Date -Format 'yyyyMMdd-HHmmss'))
$script:Problems = New-Object System.Collections.Generic.List[string]

function Say([string]$text, [string]$color = 'Gray') {
    Write-Host $text -ForegroundColor $color
    Add-Content -Path $LogFile -Value ("[{0}] {1}" -f (Get-Date -Format 'HH:mm:ss'), $text)
}
function Ok([string]$t) { Say ("  [OK]   " + $t) 'Green' }
function Warn([string]$t) { Say ("  [WARN] " + $t) 'Yellow' }
function Bad([string]$t) { Say ("  [MISS] " + $t) 'Red'; $script:Problems.Add($t) }
function Step([string]$t) { Say ''; Say ("== " + $t) 'Cyan' }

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
        Warn "winget is not available. Install $name by hand (see README, 'Building by hand')."
        return $false
    }
    if (-not (Ask-Yes "Install $name now with winget (package $id)?")) { return $false }
    Say "  winget install --id $id -e $($extra -join ' ')"
    & winget install --id $id -e @extra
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

Say '============================================================' 'Cyan'
Say ' VINCO - setup and build' 'Cyan'
Say (" Repository: {0}" -f $Root) 'Cyan'
if ($CheckOnly) { Say ' Mode: check only (nothing is installed or built)' 'Cyan' }
Say '============================================================' 'Cyan'

# ---- 1. PC ---------------------------------------------------------------------------------------------------
Step '1/5  PC'
$os = Get-CimInstance Win32_OperatingSystem
if ([Environment]::Is64BitOperatingSystem) { Ok ("{0} (build {1}, 64-bit)" -f $os.Caption, $os.BuildNumber) }
else { Bad 'Windows is 32-bit: the mod needs 64-bit Windows 10 or 11' }
if ([int]$os.BuildNumber -lt 17763) { Warn 'Windows older than 10 (1809): winget and the build tools may not install' }
Ok ("PowerShell {0}" -f $PSVersionTable.PSVersion)
$drive = (Get-Item $Root).PSDrive
$freeGb = [math]::Round($drive.Free / 1GB, 1)
if ($freeGb -lt 2) { Bad "only $freeGb GB free on drive $($drive.Name): the build needs about 2 GB" }
elseif ($freeGb -lt 12) { Warn "$freeGb GB free on drive $($drive.Name): enough to build, not enough to install Visual Studio Build Tools (about 8-10 GB)" }
else { Ok "$freeGb GB free on drive $($drive.Name)" }
try { [void][System.Net.Dns]::GetHostAddresses('github.com'); Ok 'internet reachable (the build downloads MinHook and Lua)' }
catch { Warn 'github.com not reachable: the first build downloads MinHook and Lua and will fail offline' }

# ---- 2. Repository folders -----------------------------------------------------------------------------------
Step '2/5  Repository folders'
foreach ($need in @('CMakeLists.txt', 'src', 'menu', 'sdk\inc', 'tests', 'tools\build-windows.ps1', 'assets\brand\VINCO_Logo.png')) {
    if (Test-Path (Join-Path $Root $need)) { Ok $need } else { Bad "missing in the repository: $need (download the repository again)" }
}
foreach ($optional in @('ViceHook_ModelNames.tsv', 'ViceHook_Clothing.tsv', 'ViceHook_Thumbs.tsv', 'thumbs')) {
    if (Test-Path (Join-Path $Root $optional)) { Ok "$optional (picture and name library, will be installed)" }
    else { Say "  [info] $optional not present: the menu works without it, but shows no names or pictures (README, 'Picture and name library')" }
}

# ---- 3. Build tools ------------------------------------------------------------------------------------------
Step '3/5  Build tools'
if (Get-Command git -ErrorAction SilentlyContinue) { Ok ("Git: " + (& git --version)) }
elseif ((Install-WithWinget 'Git' 'Git.Git') -and (Get-Command git -ErrorAction SilentlyContinue)) { Ok 'Git installed' }
else { Bad 'Git (https://git-scm.com) - needed to fetch MinHook' }

$vs = Find-VisualStudio
if ($vs) { Ok "Visual Studio C++ tools: $vs" }
else {
    $vsArgs = @('--override', '--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended')
    if ((Install-WithWinget 'Visual Studio 2022 Build Tools (C++ workload, about 8 GB)' 'Microsoft.VisualStudio.2022.BuildTools' $vsArgs) -and ($vs = Find-VisualStudio)) {
        Ok "Visual Studio C++ tools installed: $vs"
    } else { Bad 'Visual Studio 2022 or Build Tools 2022 with "Desktop development with C++"' }
}

$cmake = Find-CMake $vs
if ($cmake) {
    $cv = (& $cmake --version | Select-Object -First 1)
    if ($cv -match '(\d+)\.(\d+)' -and ([int]$Matches[1] -gt 3 -or ([int]$Matches[1] -eq 3 -and [int]$Matches[2] -ge 21))) { Ok "$cv ($cmake)" }
    else { Bad "$cv is too old: CMake 3.21 or newer is needed" }
} elseif ((Install-WithWinget 'CMake' 'Kitware.CMake') -and ($cmake = Find-CMake $vs)) { Ok "CMake installed: $cmake" }
else { Bad 'CMake 3.21+ (https://cmake.org/download)' }

$py = Find-Python
if ($py) { Ok ("{0} (for the Python tests)" -f $py.Version) }
elseif ((Install-WithWinget 'Python 3.12 (optional, for the Python tests)' 'Python.Python.3.12') -and ($py = Find-Python)) { Ok "Python installed: $($py.Version)" }
else { Warn 'Python 3 not found: the build works, the Python tests are skipped' }

if ($script:Problems.Count -gt 0) {
    Say ''
    Say 'Missing before the mod can be built:' 'Red'
    $script:Problems | ForEach-Object { Say "  - $_" 'Red' }
    Say "Log: $LogFile"
    exit 1
}
if ($CheckOnly) {
    Say ''
    Say 'Check finished: everything needed for the build is there.' 'Green'
    Say "Log: $LogFile"
    exit 0
}

# ---- 4. Build and tests --------------------------------------------------------------------------------------
Step '4/5  Build and tests'
& powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Root 'tools\build-windows.ps1')
if ($LASTEXITCODE -ne 0) {
    Say "Build FAILED (exit code $LASTEXITCODE). The newest logs\build-*.log says why (OPEN-LATEST-LOG.bat)." 'Red'
    exit $LASTEXITCODE
}
Ok 'build, reload test and CTest passed'
if ($py) {
    Push-Location $Root
    try {
        foreach ($t in @('ui_contract_test', 'source_sanity', 'model_names_test', 'thumb_atlas_files_test')) {
            $out = if ($py.Cmd -eq 'py') { & py -3 -I "tests\$t.py" . 2>&1 } else { & python -I "tests\$t.py" . 2>&1 }
            if ($LASTEXITCODE -eq 0) { Ok "$t" } else { Say ($out | Out-String) 'Red'; Bad "Python test $t failed" }
        }
    } finally { Pop-Location }
    if ($script:Problems.Count -gt 0) { Say "Log: $LogFile"; exit 1 }
}

# ---- 5. Copy into <repository>\mods --------------------------------------------------------------------------
Step '5/5  Copy into the mods folder of the repository'
$bin = Join-Path $Root 'package\bin'
$mods = Join-Path $Root 'mods'
New-Item -ItemType Directory -Force -Path $mods | Out-Null
Copy-Item -Path (Join-Path $bin '*') -Destination $mods -Recurse -Force
foreach ($f in Get-ChildItem $mods -File) { Ok ("mods\{0}  ({1:N0} KB)" -f $f.Name, ($f.Length / 1KB)) }
if (Test-Path (Join-Path $mods 'thumbs')) { Ok ("mods\thumbs  ({0} pages)" -f (Get-ChildItem (Join-Path $mods 'thumbs') -File).Count) }
foreach ($lic in @('LICENSE', 'NOTICE.md', 'third_party\LICENSE-MinHook.txt', 'third_party\LICENSE-Lua.txt', 'third_party\LICENSE-Kerosene.txt')) {
    Copy-Item -Path (Join-Path $Root $lic) -Destination (Join-Path $mods ('VINCO-' + (Split-Path $lic -Leaf))) -Force
}

Say ''
Say '============================================================' 'Green'
Say ' Done. Copy everything in this folder into your layer''s mods folder:' 'Green'
Say ("   {0}" -f $mods) 'Green'
Say ' CNF-Larp / Larp forks: the "mods" folder beside larp.exe' 'Green'
Say ' VIctory: %LOCALAPPDATA%\victory\mods' 'Green'
Say ' Then start the game and press F4.' 'Green'
Say '============================================================' 'Green'
Say "Log: $LogFile"
exit 0
