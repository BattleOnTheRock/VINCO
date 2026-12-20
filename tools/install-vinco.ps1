<#
VINCO install, update and rollback (ROADMAP.md P2, since 0.9.0). Ships in the release zip beside the "mods" folder.

  Install or update:   powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods"
  Go back one version: powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "..." -Rollback
  Show the backups:    powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "..." -List

Before an update it copies the current VINCO files (ViceMenu.asi, ViceHook.dll, pictures, lists and the built-in Lua
mods, with what they saved) to <mods>\VINCO-backups\<version>-<time>; the newest three are kept. Your settings
(ViceMenu_*.ini), ViceLogs and your own Lua mods are never touched. The game must be closed. Nothing is downloaded.
#>
param(
    [Parameter(Mandatory = $true)][string]$Mods,
    [switch]$Rollback,
    [switch]$List
)
$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $Mods -PathType Container)) { throw "Mods folder not found: $Mods" }
$game = Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -match '^(vodka|larp|game_scarlett|gta.*)$' }
if ($game) { throw "Close the game first ($($game[0].ProcessName) is running)." }

$backups = Join-Path $Mods 'VINCO-backups'
$files = 'ViceMenu.asi', 'ViceHook.dll', 'VINCO_Logo.png', 'VINCO_Speedo.png', 'VINCO-VERSION.txt',
         'ViceHook_Clothing.tsv', 'ViceHook_ModelNames.tsv', 'ViceHook_Thumbs.tsv', 'ViceHook_Workshop.tsv'
$builtin = 'bounty', 'courier', 'cruise-control', 'houses', 'map-markers', 'partner', 'pet', 'police-duty',
           'route-arrows', 'sleep', 'speed-records', 'taxi'

function Get-InstalledVersion {
    $marker = Join-Path $Mods 'VINCO-VERSION.txt'
    if (Test-Path -LiteralPath $marker) { return (Get-Content -LiteralPath $marker -TotalCount 1).Trim() }
    if (Test-Path -LiteralPath (Join-Path $Mods 'ViceMenu.asi')) { return 'older' }
    return $null
}

function Get-Backups {
    if (-not (Test-Path -LiteralPath $backups)) { return @() }
    return @(Get-ChildItem -LiteralPath $backups -Directory | Where-Object { $_.Name -notlike '*-restored' } |
             Sort-Object LastWriteTime -Descending)
}

if ($List) {
    $all = Get-Backups
    if (-not $all) { Write-Output 'No VINCO backups yet.' } else { $all | ForEach-Object { Write-Output $_.Name } }
    exit 0
}

if ($Rollback) {
    $all = Get-Backups
    if (-not $all) { throw "No backup in $backups - nothing to go back to." }
    $from = $all[0].FullName
    foreach ($f in $files) {
        $src = Join-Path $from $f
        if (Test-Path -LiteralPath $src) { Copy-Item -LiteralPath $src -Destination $Mods -Force }
        elseif ($f -eq 'VINCO-VERSION.txt') { Remove-Item -LiteralPath (Join-Path $Mods $f) -ErrorAction SilentlyContinue }
    }
    $scripts = Join-Path $from 'scripts'
    if (Test-Path -LiteralPath $scripts) {
        New-Item -ItemType Directory -Force (Join-Path $Mods 'scripts') | Out-Null
        foreach ($d in Get-ChildItem -LiteralPath $scripts -Directory) {
            Copy-Item -LiteralPath $d.FullName -Destination (Join-Path $Mods 'scripts') -Recurse -Force
        }
    }
    Rename-Item -LiteralPath $from -NewName ($all[0].Name + '-restored')
    Write-Output "Put back: $($all[0].Name). Start the game and press F4."
    exit 0
}

# Install or update from the "mods" folder beside this script.
$new = Join-Path $PSScriptRoot 'mods'
if (-not (Test-Path -LiteralPath (Join-Path $new 'ViceMenu.asi'))) { throw "No mods\ViceMenu.asi beside this script: run it from the unzipped release." }
$have = Get-InstalledVersion
if ($have) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $dest = Join-Path $backups ("$have-$stamp" -replace '[^\w.\-]', '_')
    New-Item -ItemType Directory -Force $dest | Out-Null
    foreach ($f in $files) {
        $src = Join-Path $Mods $f
        if (Test-Path -LiteralPath $src) { Copy-Item -LiteralPath $src -Destination $dest }
    }
    foreach ($b in $builtin) {
        $src = Join-Path $Mods "scripts\$b"
        if (Test-Path -LiteralPath $src) {
            New-Item -ItemType Directory -Force (Join-Path $dest 'scripts') | Out-Null
            Copy-Item -LiteralPath $src -Destination (Join-Path $dest 'scripts') -Recurse
        }
    }
    Get-Backups | Select-Object -Skip 3 | ForEach-Object { Remove-Item -LiteralPath $_.FullName -Recurse -Force }
    Write-Output "Backup of VINCO $have in VINCO-backups\$(Split-Path $dest -Leaf)"
}
# Copy the release; a mod's saved settings (store.json) in the mods folder stay as they are.
foreach ($item in Get-ChildItem -LiteralPath $new -Recurse -File) {
    $rel = $item.FullName.Substring($new.Length + 1)
    $target = Join-Path $Mods $rel
    if ($item.Name -like 'store.json*' -and (Test-Path -LiteralPath $target)) { continue }
    New-Item -ItemType Directory -Force (Split-Path $target) | Out-Null
    Copy-Item -LiteralPath $item.FullName -Destination $target -Force
}
Write-Output "VINCO $((Get-Content -LiteralPath (Join-Path $new 'VINCO-VERSION.txt') -TotalCount 1).Trim()) installed in $Mods. Start the game and press F4."
