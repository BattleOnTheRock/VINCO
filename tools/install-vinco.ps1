<#
VINCO: install, update and go back. Ships in the release zip beside the "mods" folder. The game has to be closed.

  Install or update:   powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods"
  Go back one version: powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "..." -Rollback
  Show the backups:    powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "..." -List
  Find a mods folder:  powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Find   (looks only, changes nothing)
  Only the mods:       powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "..." -ModsOnly
                       from VINCO-<version>-mods-only.zip (or the whole zip): the built-in Lua mods are replaced, the menu is not
                       touched. What it replaces goes to VINCO-backups\mods-<version>-<time>; the newest three of those are kept.

  -Force             go on although another hook (ViceHook.dll) that is not ours lies in the folder; it is not touched
  -SkipProgramCheck  do not look for a running game by its name (files that are in use are still noticed)

Before anything new is copied, the program files that are there move to <mods>\VINCO-backups\<version>-<time>; the newest
three backups are kept, and with them each that may hold more than ours (from versions up to 0.10.0, or with a ViceHook.dll):
those stay until you delete them. Any other folder you put into VINCO-backups is left alone. When a step fails, everything is put back
as it was. Your settings, your logs, what mods have saved (store.json) and mods and plugins of others are never changed or
taken away. A mod of somebody else in a folder with the name of one of ours (scripts\taxi) stays, too: ours is left out then, and
the script says so. Files of our mods that you changed are kept in VINCO-backups\changed-files-<time>. Nothing is downloaded.
#>
# old names on purpose, whole file: versions up to 0.10.0 are recognised by the names of their files
[CmdletBinding(DefaultParameterSetName = 'Install')]
param(
    [Parameter(Mandatory = $true, ParameterSetName = 'Install')][string]$Mods,
    [Parameter(Mandatory = $true, ParameterSetName = 'Find')][switch]$Find,
    [switch]$Rollback,
    [switch]$List,
    [switch]$Force,
    [switch]$ModsOnly,
    [switch]$SkipProgramCheck
)
$ErrorActionPreference = 'Stop'

# ---- what belongs to VINCO ------------------------------------------------------------------------------------
# Versions up to 0.10.0 lay flat in the mods folder. A program file is ours only when it carries the mark: a name that no
# other project uses. Other people's hooks have the same file name.
$OldPrograms = @{ 'ViceHook.dll' = 'scriptSetUnloadCallback'; 'ViceMenu.asi' = 'scriptSetUnloadCallback'; 'VincoStudio.dll' = 'vsAvailable' }
$OldFiles = 'VINCO-VERSION.txt', 'VINCO_Logo.png', 'VINCO_Speedo.png', 'VINCO-LICENSE*', 'VINCO-NOTICE*', 'ViceHook_BaseCatalog.tsv',
            'ViceHook_Clothing.tsv', 'ViceHook_ModelNames.tsv', 'ViceHook_Thumbs.tsv', 'ViceHook_Workshop.tsv'
# Our own text files: what a player added to these folders stays.
$OldTexts = 'lang\de.txt', 'lang\es.txt', 'mapnames\10-leonida.tsv'
# Single mods of older versions that are parts of Better Life now. Others have mods of these names, too: see Get-Strangers.
$RetiredMods = 'cruise-control', 'economy', 'flash-to-pass', 'hardcore', 'houses', 'injuries', 'map-markers', 'needs',
               'police-supremacy', 'route-arrows', 'sleep', 'threat-arrows', 'world-events'
$OwnMods = 'air-service', 'arena', 'better-life', 'big-jobs', 'bounty', 'cases', 'chaos', 'city-careers', 'city-hack', 'city-jobs', 'collector', 'come-back', 'courier', 'crew', 'doors', 'film', 'firefights', 'harbour', 'hit-reactions', 'match-day', 'my-boat', 'my-plane', 'partner', 'pet',
           'outbreak', 'photo-mode', 'police-duty', 'probe', 'riddles', 'sandbox-guns', 'speed-records', 'street-race', 'taxi', 'train-driver'
# A 1.x that was copied by hand from a self-made build may have no VINCO-FILES.txt.
$NewFiles = @('VINCOHook.dll') + ('VINCO.asi', 'VincoStudio.dll', 'VINCO_Logo.png', 'VINCO_Speedo.png', 'VINCO_BaseCatalog.tsv',
            'VINCO_Clothing.tsv', 'VINCO_ModelNames.tsv', 'VINCO_Thumbs.tsv', 'VINCO_Workshop.tsv', 'lang\de.txt', 'lang\es.txt',
            'mapnames\10-leonida.tsv', 'lua-api.md', 'LICENSE.md', 'LICENSE-EXPLAINED.md', 'NOTICE.md', 'CREDITS.md' | ForEach-Object { "VINCO\$_" })

# The programs of the game layers (menu/layers.h has the same ones; tests/layerstest.cpp compares).
$LayerPrograms = '^(vodka|tequila|larp|larp-znver5|larp-amd|minixs|bandaid|revictory-rdna3|clancy|yotikz|jaxe|victory|victory-amd|bogdy|bogdy-engine|darner|justcity|revictory|' +
                 'kestrel-next|leila|revive-runtime|victoryx|darlinglucia|kelvaroq-engine|palmline|gdk-run|winmac|vcrr|sixseven|victory-suspect|foxhound|game_scarlett.*|gta.*)$'
# Mods folders that layers keep in the user's folder. Others have theirs beside their program: only a running one can be found.
$LayerMods = @(('VODKA', 'vodka\mods'), ('Larp and forks, older VODKA', 'larp\mods'), ('clancy-larp', 'clancy\mods'), ('ReVive', 'VictoryX\mods'), ('VIctory', 'victory\mods'), ('victory-bogdy for NVIDIA', 'Bogdy\mods'))

$NoteName = 'VINCO-BACKUP.txt'   # what a backup says about itself
$HalfName = 'VINCO-COPYING.part' # every copy is made under this name in the backup folder, and gets its own name when it is whole
$PageDir = 'VINCO\thumbs\'      # the pictures: pages that did not change stay where they are
$script:Steps = New-Object System.Collections.ArrayList
$script:Making = ''          # the backup of a run that has not finished: its own copies go through it
$script:Remarks = @()        # what the player has to know about mods of these names
$script:Returning = $null    # the backup that is being put back, and what it said about itself
$script:Utf8 = New-Object System.Text.UTF8Encoding($false)

function Stop-Install([string]$text) { throw (New-Object System.InvalidOperationException $text) }

# ---- files ----------------------------------------------------------------------------------------------------
function Test-Link([string]$folder) {
    return [IO.Directory]::Exists($folder) -and [bool]([IO.File]::GetAttributes($folder) -band [IO.FileAttributes]::ReparsePoint)
}

function Get-FilesBelow([string]$folder) {
    # Paths relative to the folder. A link to another folder is not followed, also when it is the folder itself.
    if (-not [IO.Directory]::Exists($folder) -or (Test-Link $folder)) { return }
    $open = New-Object System.Collections.Stack
    $open.Push($folder)
    while ($open.Count) {
        $at = $open.Pop()
        foreach ($f in [IO.Directory]::GetFiles($at)) { $f.Substring($folder.Length + 1) }
        foreach ($d in [IO.Directory]::GetDirectories($at)) {
            if (-not (Test-Link $d)) { $open.Push($d) }
        }
    }
}

function Get-BareFoldersBelow([string]$folder) {
    # What Get-FilesBelow does not show: empty folders, and links to other folders.
    foreach ($d in [IO.Directory]::GetDirectories($folder)) {
        if ((Test-Link $d) -or -not [IO.Directory]::GetFileSystemEntries($d).Length) { $d } else { Get-BareFoldersBelow $d }
    }
}

function Get-Sum([string]$file) {
    $sha = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::Open($file, 'Open', 'Read', 'ReadWrite, Delete')
    try { return ([BitConverter]::ToString($sha.ComputeHash($stream)) -replace '-', '').ToLowerInvariant() }
    finally { $stream.Dispose(); $sha.Dispose() }
}

function Test-Same([string]$a, [string]$b) {
    return ((New-Object IO.FileInfo $a).Length -eq (New-Object IO.FileInfo $b).Length) -and ((Get-Sum $a) -eq (Get-Sum $b))
}

function Test-Holds([string]$file, [string]$word) {
    # Does this program file hold the word? A file that cannot be read is never ours.
    try {
        if ((New-Object IO.FileInfo $file).Length -gt 64MB) { return $false }
        $stream = [IO.File]::Open($file, 'Open', 'Read', 'ReadWrite, Delete')
        try {
            $bytes = New-Object byte[] $stream.Length
            $n = 0
            while ($n -lt $bytes.Length) { $r = $stream.Read($bytes, $n, $bytes.Length - $n); if ($r -le 0) { break }; $n += $r }
        } finally { $stream.Dispose() }
        return [Text.Encoding]::GetEncoding(28591).GetString($bytes).IndexOf($word, [StringComparison]::OrdinalIgnoreCase) -ge 0
    } catch { return $false }
}

function Test-InUse([string]$file) {
    if (-not [IO.File]::Exists($file)) { return $false }
    if ([IO.File]::GetAttributes($file) -band [IO.FileAttributes]::ReadOnly) { return $false }  # cannot be tried; moving it tells
    try { [IO.File]::Open($file, 'Open', 'ReadWrite', 'None').Dispose(); return $false }
    catch { return $true }
}

function New-Folder([string]$folder) {
    # Notes every folder it had to make, so that a run that fails takes them away again.
    if (-not $folder -or [IO.Directory]::Exists($folder)) { return }
    New-Folder ([IO.Path]::GetDirectoryName($folder))
    [void][IO.Directory]::CreateDirectory($folder)
    [void]$script:Steps.Add(@('+', $folder))
}

function Rename-Thing([string]$from, [string]$to) {
    for ($try = 1; ; $try++) {
        try {
            if ([IO.Directory]::Exists($from)) { [IO.Directory]::Move($from, $to) } else { [IO.File]::Move($from, $to) }
            return
        } catch {  # a virus scanner may hold a file for a moment
            if ($try -ge 5) { throw }
            Start-Sleep -Milliseconds 200
        }
    }
}

function Move-Thing([string]$from, [string]$to) {
    New-Folder ([IO.Path]::GetDirectoryName($to))
    try { Rename-Thing $from $to } catch { Stop-Install "$from cannot be moved: $($_.Exception.GetBaseException().Message)" }
    [void]$script:Steps.Add(@($from, $to))
}

function Copy-Thing([string]$from, [string]$to) {
    # A run that is cut off here leaves no half file under a name that somebody reads.
    $half = Join-Path $script:Making $HalfName
    try {
        New-Folder ([IO.Path]::GetDirectoryName($to))
        [IO.File]::Copy($from, $half, $true)
        Rename-Thing $half $to
    } catch {
        $why = $_.Exception.GetBaseException().Message
        try { Remove-File $half } catch { }
        Stop-Install "$to cannot be written: $why"
    }
    [void]$script:Steps.Add(@('', $to))
}

function Remove-File([string]$file) {
    if ([IO.File]::Exists($file)) { [IO.File]::SetAttributes($file, 'Normal'); [IO.File]::Delete($file) }
}

function Remove-IfEmpty([string]$folder) {
    # Only this one folder, and never a link to another one.
    if (-not [IO.Directory]::Exists($folder) -or (Test-Link $folder) -or [IO.Directory]::GetFileSystemEntries($folder).Length) { return $false }
    try { [IO.Directory]::Delete($folder); return $true } catch { return $false }
}

function Undo-Steps {
    # Last step first. Returns what could not be put back.
    for ($i = $script:Steps.Count - 1; $i -ge 0; $i--) {
        $from, $to = $script:Steps[$i]
        try {
            if ($from -eq '+') { [void](Remove-IfEmpty $to) }
            elseif ($from -eq '') { Remove-File $to }
            else {
                [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($from))
                Rename-Thing $to $from
            }
        } catch { $to }
    }
    $script:Steps.Clear()
}

function Remove-EmptyAbove($paths) {
    # Takes the folders away that are empty because these files (paths in the mods folder) are gone. Other empty folders stay:
    # a mod of somebody else may count on finding its own. The folder scripts is everybody's.
    $seen = @{}
    foreach ($rel in $paths) {
        for ($d = [IO.Path]::GetDirectoryName($rel); $d -and $d -ne 'scripts' -and -not $seen[$d]; $d = [IO.Path]::GetDirectoryName($d)) {
            $at = Join-Path $Mods $d
            if ([IO.Directory]::Exists($at)) { if (-not (Remove-IfEmpty $at)) { break } }
            $seen[$d] = 1
        }
    }
}

function Remove-Empty([string]$folder) {
    # Takes empty folders away, the given one included. Only for folders this script made.
    if (-not [IO.Directory]::Exists($folder) -or (Test-Link $folder)) { return }
    foreach ($d in [IO.Directory]::GetDirectories($folder)) { Remove-Empty $d }
    [void](Remove-IfEmpty $folder)
}

function Remove-Tree([string]$folder) {
    foreach ($f in Get-FilesBelow $folder) { [IO.File]::SetAttributes((Join-Path $folder $f), 'Normal') }
    [IO.Directory]::Delete($folder, $true)  # a link inside goes, not what it leads to
}

# ---- what is there --------------------------------------------------------------------------------------------
function Test-ListedPath([string]$path) {
    # Lists are files a player can change: only our own places, and nothing that belongs to the player.
    if ($path -notmatch '^(VINCOHook\.dll|VINCO\\.+|scripts\\[^\\]+\\.+)$') { return $false }
    if ($path -match '(^|\\)\.\.?(\\|$)|[:*?"<>|]|\\\\') { return $false }
    # The same as SAVED and PLAYERS in make_release.py.
    if ($path -match '\\(store|settings)\.(json|before-)[^\\]*$') { return $false }
    return $path -notmatch ('^VINCO\\((logs|foreign|plugins|props|content|VINCO_Backups|sent-reports|reports-to-send|reports-preview|save-states|save-templates|car-pictures|id-pictures|keep-round|radio|radio-test|VINCO_ModProfiles|VINCO_ReleaseTestKept)\\.*|[^\\]*\.(ini|ini\.old|log|jsonl|try|run|part)|VINCO_Launch\.(png|jpe?g)|VINCO_Mod(s|ProfileBefore)\.json|(account-book|keep-round[^\\]*)\.txt|' +
        'VINCO_(Cars|People|NoLaunch|Silent|NameGuesses|ModOrder|Foreign|Takeover|ModReport|Untranslated|ReleaseTest|SceneTest|FullRepaint|TestReports|Faults|TestRounds|RadioFile|RadioVolume|MapKinds)[^\\]*\.txt|' +
        'VINCO_(MyVehicles|CarPictures|Catalog|Candidates|UserNames|ModelTraits|PartsRefused)[^\\]*\.tsv)$')
}

function Read-FileList([string]$root) {
    # VINCO-FILES.txt: "<SHA-256>  <path with forward slashes>" for every file of a package but the picture pages.
    $list = @{}
    $file = Join-Path $root 'VINCO\VINCO-FILES.txt'
    if (-not [IO.File]::Exists($file)) { return $list }
    foreach ($line in [IO.File]::ReadAllLines($file)) {
        if ($line -match '^([0-9a-fA-F]{64})  (.+?)\s*$') {
            $sum = $Matches[1].ToLowerInvariant(); $path = $Matches[2] -replace '/', '\'
            if (Test-ListedPath $path) { $list[$path] = $sum }
        }
    }
    return $list
}

function Read-FirstLine([string]$file) {
    if (-not [IO.File]::Exists($file)) { return '' }
    $lines = [IO.File]::ReadAllLines($file)
    if ($lines.Length) { return $lines[0].Trim() } else { return '' }
}

function Get-NewItems {
    # Program files of an installed 1.x, without the picture pages.
    $list = Read-FileList $Mods
    $items = if ($list.Count) { @($list.Keys) + 'VINCO\VINCO-FILES.txt', 'VINCO\VINCO-VERSION.txt' } else { $NewFiles + 'VINCO\VINCO-VERSION.txt' }
    $items += 'VINCOHook.dll', 'VINCOHook.dll.disabled', 'VINCOHook.dll.off'
    return @($items | Sort-Object -Unique | Where-Object { [IO.File]::Exists((Join-Path $Mods $_)) })
}

function Get-OldPrograms {
    # ViceHook.dll and the others in the mods folder, also switched off: ".disabled" and ".<time>.disabled" (switchOff in
    # hook/guard_start.cpp) or ".off". The newest of each comes first: the hook writes the time only when ".disabled" is there.
    $found = foreach ($f in [IO.Directory]::GetFiles($Mods)) {
        $name = [IO.Path]::GetFileName($f)
        if ($name -match '^(ViceHook\.dll|ViceMenu\.asi|VincoStudio\.dll)((?:\.[\d_-]+)?\.disabled|\.off)?$') {
            [pscustomobject]@{ Name = $name; Plain = $Matches[1]; Ours = (Test-Holds $f $OldPrograms[$Matches[1]])
                               Off = "$($Matches[2])" -replace '\D'; Written = [IO.File]::GetLastWriteTimeUtc($f) }
        }
    }
    return @($found | Where-Object { $_ } | Sort-Object Off, Written -Descending)
}

function Get-OldItems {
    # Files of a version up to 0.10.0; the folder "thumbs" is ours when its index lies beside it.
    $items = @($Olds | Where-Object { $_.Ours } | ForEach-Object { $_.Name })
    foreach ($f in $OldFiles) { $items += @([IO.Directory]::GetFiles($Mods, $f) | ForEach-Object { [IO.Path]::GetFileName($_) }) }
    if (-not $items) { return @() }
    $items += @($OldTexts | Where-Object { [IO.File]::Exists((Join-Path $Mods $_)) })
    if (($items -contains 'ViceHook_Thumbs.tsv') -and [IO.Directory]::Exists((Join-Path $Mods 'thumbs'))) { $items += 'thumbs' }
    return $items
}

function Get-Maker([string]$mod) {
    # Whose mod lies in scripts\<name>? 'ours', 'other', or '' when nothing in it says so. The name of a folder is no proof.
    $folder = Join-Path $Mods "scripts\$mod"
    try {
        $manifest = Join-Path $folder 'manifest.ini'
        if ([IO.File]::Exists($manifest)) {
            foreach ($line in [IO.File]::ReadAllLines($manifest)) {
                if ($line -match '^\s*author\s*=\s*(.*?)(\s+[;#].*)?\s*$' -and $Matches[1]) {  # what follows a blank and ; or # is a note
                    # Our own map-markers up to 0.10.0 did not name VINCO alone. Only there, and only word for word (old name on purpose).
                    if ($mod -eq 'map-markers' -and $Matches[1] -ceq 'ViceHook (MIT), built into VINCO') { return 'ours' }
                    return $(if ($Matches[1] -match '^VINC(O|\u00D8|\uFFFD)$') { 'ours' } else { 'other' })  # the last one: the letter was not saved as UTF-8
                }
            }
        }
        # Without an author in the manifest: the comment at the top of our mods.
        foreach ($line in [IO.File]::ReadAllLines((Join-Path $folder 'main.lua')) | Select-Object -First 15) {
            if ($line -match '^\s*--.*(Built-in mod of VINC(O|\u00D8)\b|\bVINC(O|\u00D8)(,| \()MIT\)|\(VINC(O|\u00D8), MIT\))') { return 'ours' }
        }
    } catch { }  # a file that cannot be read is never ours
    return ''
}

function Get-ModName([string]$rel) { if ($rel -match '^scripts\\([^\\]+)\\') { return $Matches[1] } }

function Get-Strangers($names, $lists) {
    # Which of these folders in scripts hold a mod that is not proved to be ours? They are never touched. Proof is the author, the
    # comment at the top, or a file that is the same as in one of the lists of files. A folder without code (what a mod has saved)
    # is no mod.
    $found = @{}
    foreach ($m in $names | Where-Object { $_ } | Sort-Object -Unique) {
        $code = @(Get-CodeOf $m)
        if (-not $code) { continue }
        $known = { param($rel) foreach ($l in $lists) { if ($l[$rel] -and $l[$rel] -eq (Get-Sum (Join-Path $Mods $rel))) { return $true } }; return $false }
        $manifest = "scripts\$m\manifest.ini"
        if ($code -contains $manifest -and (& $known $manifest)) { continue }
        $maker = Get-Maker $m
        if ($maker -eq 'ours') { continue }
        if ($maker -eq '' -and @($code | Where-Object { & $known $_ } | Select-Object -First 1)) { continue }
        $found[$m] = 1
    }
    return $found
}

function Select-NotOf($paths, $strangers) {
    # Without the files that lie in the folder of a stranger's mod
    foreach ($rel in $paths) { $of = Get-ModName $rel; if (-not $of -or -not $strangers[$of]) { $rel } }
}

function Select-Changed($paths, $lists) {
    # Files of our mods that somebody worked on, or laid files of another mod over: they differ from every list of files. Backups go
    # after three updates, the folder "changed-files-<time>" never does.
    foreach ($rel in $paths) {
        if ((-not (Get-ModName $rel) -and $rel -notmatch '^VINCO\\(lang|mapnames)\\') -or -not [IO.File]::Exists((Join-Path $Mods $rel))) { continue }
        $sums = @(foreach ($l in $lists) { if ($l[$rel]) { $l[$rel] } })
        if ($sums -and $sums -notcontains (Get-Sum (Join-Path $Mods $rel))) { $rel }
    }
}

function Get-ChangedText($changed, [string]$folder) {
    return "Changed since VINCO was installed, and replaced now: $($changed -join ', '). Your files are in VINCO-backups\$([IO.Path]::GetFileName($folder)), which stays until you delete it."
}

function Get-CodeOf([string]$mod) {
    # The program of a mod: these files move with an update. Everything else in its folder could be the player's.
    $folder = Join-Path $Mods "scripts\$mod"
    $files = @(Get-FilesBelow $folder)
    if (Test-Link $folder) { $files = @('main.lua', 'manifest.ini' | Where-Object { [IO.File]::Exists((Join-Path $folder $_)) }) }  # the link is not followed any further
    foreach ($f in $files) { if ($f -like '*.lua' -or $f -like '*manifest.ini') { "scripts\$mod\$f" } }
}

function Get-InstalledVersion {
    # Kind: "new" (1.x), "old" (up to 0.10.0) or "" (nothing of ours).
    $new = Join-Path $Mods 'VINCO'
    if ([IO.File]::Exists((Join-Path $new 'VINCO-VERSION.txt')) -or [IO.File]::Exists((Join-Path $new 'VINCO.asi')) -or
        [IO.File]::Exists((Join-Path $Mods 'VINCOHook.dll'))) {
        $v = Read-FirstLine (Join-Path $new 'VINCO-VERSION.txt')
        return [pscustomobject]@{ Kind = 'new'; Version = $(if ($v) { $v } else { '1.x' }) }
    }
    $v = Read-FirstLine (Join-Path $Mods 'VINCO-VERSION.txt')
    if ($v -or @($Olds | Where-Object { $_.Ours -and $_.Plain -ne 'VincoStudio.dll' }).Count) {
        return [pscustomobject]@{ Kind = 'old'; Version = $(if ($v) { $v } else { 'older' }) }
    }
    return [pscustomobject]@{ Kind = ''; Version = '' }
}

function Get-Backups([switch]$SetAside) {
    # Newest first. Folders that end in -restored or -rolled-back are what a rollback left. A folder counts only when its name has
    # the version and the time and it holds our note; scripts before 1.0 wrote none, their backups are known by the program files.
    if (-not [IO.Directory]::Exists($Backups)) { return @() }
    $found = foreach ($d in [IO.Directory]::GetDirectories($Backups)) {
        $name = [IO.Path]::GetFileName($d)
        if ($name -notmatch '^[\w.\-]+-(\d{8}-\d{6})(?:-(\d+))?(-restored|-rolled-back)?$' -or (Test-Link $d)) { continue }
        $time = $Matches[1]; $number = [int]$Matches[2]; $aside = [bool]$Matches[3]
        $note = Read-Note $d
        if ($note) { $aside = $note.state -eq 'aside' }
        if ($aside -ne [bool]$SetAside) { continue }
        if (-not $note -and ($aside -or -not ('ViceHook.dll', 'ViceMenu.asi', 'VINCOHook.dll' | Where-Object { [IO.File]::Exists((Join-Path $d $_)) }))) { continue }
        [pscustomobject]@{ Name = $name; FullName = $d; Time = $time; Number = $number; Note = $note }
    }
    return @($found | Where-Object { $_ } | Sort-Object Time, Number, Name -Descending)
}

function Read-Note([string]$backup) {
    # $null for a folder without a note of ours, also for a backup that a script before 1.0 made.
    $file = Join-Path $backup $NoteName
    if (-not [IO.File]::Exists($file)) {
        $file += '.part'  # cut off between the two steps of Write-Note: whole when its last line is there
        if (-not [IO.File]::Exists($file) -or [IO.File]::ReadAllLines($file)[-1] -ne 'end') { return $null }
    }
    $note = @{ state = ''; from = ''; to = '' }
    $new = New-Object System.Collections.ArrayList; $kept = New-Object System.Collections.ArrayList; $changed = New-Object System.Collections.ArrayList; $others = @{}
    foreach ($line in [IO.File]::ReadAllLines($file)) {
        $key, $value = $line -split "`t", 2
        if ($key -eq 'new') { if (Test-ListedPath $value) { [void]$new.Add($value) } }
        elseif ($key -eq 'kept') { [void]$kept.Add($value) }
        elseif ($key -eq 'other') { $others[$value] = 1 }
        elseif ($key -eq 'changed') { if ($value -match '^changed-files-[\d-]+$') { [void]$changed.Add($value) } }
        elseif ($note.ContainsKey($key)) { $note[$key] = $value }
    }
    if ($note.state -notin 'moving', 'copying', 'complete', 'returning', 'aside') { return $null }
    $note.new = $new.ToArray(); $note.kept = $kept.ToArray(); $note.others = $others; $note.changed = $changed.ToArray()
    return $note
}

function Write-Note([string]$backup, [string]$state, [string]$from, [string]$to, $new, $kept, $others, $changed) {
    # state: moving (nothing new is there yet), copying, complete, returning (it is being put back), aside (left by a rollback).
    # Written before each step, so an interrupted run can be put right.
    # new: files that came with the update. kept: files that stayed where they are, the backup holds only a copy of them.
    # other: folders in scripts with a mod of somebody else. Half way through nobody could find that out again.
    # changed: folders (changed-files-<time>) a rollback puts files into that the player changed. The run that gets to the end names them.
    $lines = @("A backup of VINCO, made by install-vinco.ps1. Go back with -Rollback.", "state`t$state", "from`t$from", "to`t$to") +
             @($new | Where-Object { $_ } | ForEach-Object { "new`t$_" }) + @($kept | Where-Object { $_ } | ForEach-Object { "kept`t$_" }) +
             @(if ($others) { $others.Keys | Sort-Object | ForEach-Object { "other`t$_" } }) +
             @($changed | Where-Object { $_ } | ForEach-Object { "changed`t$_" }) + 'end'
    [void][IO.Directory]::CreateDirectory($backup)
    $file = Join-Path $backup $NoteName
    if (-not [IO.File]::Exists($file) -and (Read-Note $backup)) { [IO.File]::Move("$file.part", $file) }
    [IO.File]::WriteAllLines("$file.part", [string[]]$lines, $script:Utf8)
    if ([IO.File]::Exists($file)) { [IO.File]::Delete($file) }
    [IO.File]::Move("$file.part", $file)
}

function Remove-Note([string]$backup) {
    # The note, and what a run that was cut off left of a copy.
    foreach ($f in $NoteName, "$NoteName.part", $HalfName) { Remove-File (Join-Path $backup $f) }
}

function Get-FreeName([string]$name) {
    $name = $name -replace '[^\w.\-]', '_'
    $path = Join-Path $Backups $name
    for ($i = 2; [IO.Directory]::Exists($path) -or [IO.File]::Exists($path); $i++) { $path = Join-Path $Backups ($name -replace '(\d{8}-\d{6})', "`$1-$i") }
    return $path
}

function Clear-OldBackups {
    # Only what surely holds nothing but ours goes. Without the list of files (up to 0.10.0, or copied by hand) files of somebody else, or
    # some the player changed, may lie in it, and a ViceHook.dll may be another mod's: such a backup stays until the player deletes it.
    foreach ($b in @(Get-Backups | Select-Object -Skip 3) + @(Get-Backups -SetAside | Select-Object -Skip 3)) {
        if (-not $b) { continue }
        if ([IO.File]::Exists((Join-Path $b.FullName 'ViceHook.dll'))) { continue }
        if (-not ($b.Note -and $b.Note.state -eq 'aside') -and -not [IO.File]::Exists((Join-Path $b.FullName 'VINCO\VINCO-FILES.txt'))) { continue }  # aside: what a rollback left, copies
        try { Remove-Tree $b.FullName } catch { Write-Output "The old backup $($b.Name) could not be deleted: $($_.Exception.GetBaseException().Message)" }
    }
}

# ---- back -----------------------------------------------------------------------------------------------------
function Move-Aside([string]$rel, [string]$aside) {
    # What a rollback takes out of the mods folder. The folder gets a note, so that later runs know it for one of ours.
    $note = Join-Path $aside $NoteName
    if (-not [IO.File]::Exists($note)) {
        New-Folder $aside
        [void]$script:Steps.Add(@('', $note))
        Write-Note $aside 'aside'
    }
    Move-Thing (Join-Path $Mods $rel) (Join-Path $aside $rel)
}

function Test-ForeignHook { return @($Olds | Where-Object { $_.Name -eq 'ViceHook.dll' -and -not $_.Ours }).Count -gt 0 }

function Stop-AtForeignHook {
    # A hook of somebody else may have come into the folder since.
    if (-not $Force -and (Test-ForeignHook)) {
        Stop-Install 'Another hook (ViceHook.dll, not from VINCO) lies in the mods folder now. Take it out first, or use -Force: then it is set aside in VINCO-backups.'
    }
}

function Restore-Backup([string]$backup) {
    # The present program files go aside first, then the backup comes back: never two versions in one folder.
    $note = Read-Note $backup
    $aside = Get-FreeName "$(if ($note) { $note.to } else { $Have.Version })-$Stamp-rolled-back"
    $files = @(Get-FilesBelow $backup | Where-Object { $_ -notin $NoteName, "$NoteName.part", $HalfName })
    if (-not $note -and -not $files) { Stop-Install "The backup $backup is empty." }
    if ($files -contains 'ViceHook.dll') { Stop-AtForeignHook }

    # Mods of others in folders with the names of ours stay, also those that came after the update.
    $whole = -not $note -or $note.state -eq 'complete'
    $names = @(@($files) + $(if ($note) { $note.new }) + @(Get-NewItems) | ForEach-Object { Get-ModName $_ }) + $(if (-not $note) { $OwnMods })
    $others = if ($whole) { Get-Strangers $names @((Read-FileList $Mods), (Read-FileList $backup)) } else { $note.others }
    if (-not $whole) { foreach ($m in $names) { if ($m -and (Get-Maker $m) -eq 'other') { $others[$m] = 1 } } }
    $all = $files
    $files = @(Select-NotOf $all $others)
    $apart = @($all | Where-Object { $files -notcontains $_ } | ForEach-Object { "scripts\$(Get-ModName $_)" } | Sort-Object -Unique) -join ', '

    $script:Returning = @($backup, $note)
    $gone = @(if ($note) { Select-NotOf $note.new $others })
    $own = Get-FreeName "changed-files-$Stamp"; $owns = @(if ($note) { $note.changed })  # also those of runs that were cut off
    if (-not $note -or $note.state -ne 'moving') {
        $present = $gone + @(Get-NewItems)
        if (-not $note) {
            $present += @(Get-OldItems | Where-Object { $_ -ne 'thumbs' })  # backups of that time hold no pictures
            $present += @(Get-FilesBelow (Join-Path $Mods $PageDir.TrimEnd('\')) | ForEach-Object { $PageDir + $_ })
            if ($files -like 'scripts\*') {  # and all built-in mods of their version
                foreach ($m in $OwnMods + @($RetiredMods | Where-Object { (Get-Maker $_) -eq 'ours' })) { $present += @(Get-CodeOf $m) }
            }
        }
        $present = @(Select-NotOf $present $others | Sort-Object -Unique)
        # After a run that was cut off only with the list of files: it is moved and copied after the mods. Without it
        # every file of the newer version would look changed.
        $had = Read-FileList $Mods
        $changed = @(if ($whole -or $had.Count) { Select-Changed $present @($had, (Read-FileList $backup)) })
        if ($changed) { $owns += [IO.Path]::GetFileName($own) }
        if ($note) { Write-Note $backup 'returning' $note.from $note.to $note.new $note.kept $others $owns }
        foreach ($rel in $present) {
            if ($changed -contains $rel) { Move-Thing (Join-Path $Mods $rel) (Join-Path $own $rel) }
            elseif ([IO.File]::Exists((Join-Path $Mods $rel))) { Move-Aside $rel $aside }
        }
        $gone = $present
    }
    # From here on "nothing new is there any more": a run that is cut off now only has to go on putting files back.
    $kept = @{}; if ($note) { foreach ($rel in $note.kept) { $kept[$rel] = 1 } }
    Write-Note $backup 'moving' $(if ($note) { $note.from }) $(if ($note) { $note.to } else { $Have.Version }) $(if ($note) { $note.new }) @($kept.Keys) $others $owns
    # Cut off while the old version was moved: whatever is still in the folder of a mod and is no part of a program was not moved.
    $cut = $note -and $note.state -eq 'moving'
    $stays = 0
    foreach ($rel in $files) {
        $from = Join-Path $backup $rel; $at = Join-Path $Mods $rel
        if ([IO.File]::Exists($at)) {
            if (Test-Same $from $at) { continue }
            # What the update never moved is the player's and at least as new as the copy; the same for what a mod has saved since.
            if ($kept[$rel] -or [IO.Path]::GetFileName($rel) -match '^(store|settings)\.(json|before-)' -or
                ($cut -and $rel -like 'scripts\*' -and $rel -notmatch '(\.lua|manifest\.ini)$' -and $note.new -notcontains $rel)) { $stays++; continue }
            Move-Aside $rel $aside
        }
        Move-Thing $from $at
    }
    foreach ($from in Get-BareFoldersBelow $backup) {
        if (-not (Select-NotOf ($from.Substring($backup.Length + 1) + '\') $others)) { continue }
        $at = Join-Path $Mods $from.Substring($backup.Length + 1)
        if ([IO.Directory]::Exists($at) -or [IO.File]::Exists($at)) { continue }
        if (Test-Link $from) { Move-Thing $from $at } else { New-Folder $at }
    }
    $told = @(foreach ($name in $owns | Sort-Object -Unique) {
        $changed = @(Get-FilesBelow (Join-Path $Backups $name) | Sort-Object)
        if ($changed) { Get-ChangedText $changed $name }
    })
    # The last step that can still fail. With this note the folder is no backup any more: a second -Rollback takes the one before it.
    Write-Note $backup 'aside'
    $script:Steps.Clear()  # from here on it counts, and what follows only tidies up
    $script:Returning = $null
    Invoke-Tidy { Remove-EmptyAbove $gone }
    Invoke-Tidy { Remove-Empty $backup }
    $rest = $backup
    Invoke-Tidy {
        if (@(Get-FilesBelow $backup | Where-Object { $_ -notin $NoteName, "$NoteName.part", $HalfName }).Count) {
            Remove-File (Join-Path $backup $HalfName)
            Rename-Thing $backup "$backup-restored"
        } else { Remove-Note $backup; [void](Remove-IfEmpty $backup) }
    }
    if ([IO.Directory]::Exists("$backup-restored")) { $rest = "$backup-restored" }
    if ($apart) {
        Write-Output "Not VINCO's, or nothing in it says so: $apart. It stays as it is. What the backup has under this name: VINCO-backups\$([IO.Path]::GetFileName($rest))"
    }
    $told | ForEach-Object { Write-Output $_ }
    if ($stays) { Write-Output "What you and your mods have saved stays as it is now. The state of the day of the update: VINCO-backups\$([IO.Path]::GetFileName($rest))" }
}

function Invoke-Tidy([scriptblock]$what) {
    # After the point where a run counts: what goes wrong now is worth a remark, but the run is done.
    try { & $what } catch { Write-Output "Not tidied up in VINCO-backups or the mods folder, which does no harm: $($_.Exception.GetBaseException().Message)" }
}

function Get-SwitchedOff {
    # The version that is still in the folder, switched off: the newest hook and the newest menu of ours, and the 3D module of that
    # time. Nothing when the hook or the menu is missing: half a version does not run.
    $newest = foreach ($plain in 'ViceHook.dll', 'ViceMenu.asi', 'VincoStudio.dll') { @($Olds | Where-Object { $_.Ours -and $_.Plain -eq $plain })[0] }
    $newest = @($newest | Where-Object { $_ })
    if (@($newest | Where-Object { $_.Plain -ne 'VincoStudio.dll' }).Count -eq 2) { return $newest }
}

function Restore-SwitchedOff($programs) {
    # 1.x was copied by hand over an older version: nothing was moved, the new hook only switched the old files off.
    Stop-AtForeignHook
    $aside = Get-FreeName "$($Have.Version)-$Stamp-rolled-back"
    $gone = @(Get-NewItems) + @(Get-FilesBelow (Join-Path $Mods $PageDir.TrimEnd('\')) | ForEach-Object { $PageDir + $_ }) | Where-Object { $_ -notlike 'scripts\*' }
    foreach ($rel in $gone) { Move-Aside $rel $aside }
    if (Test-ForeignHook) { Move-Aside 'ViceHook.dll' $aside }
    foreach ($o in $programs) {
        $at = Join-Path $Mods $o.Plain
        if ($o.Name -ne $o.Plain -and -not [IO.File]::Exists($at)) { Move-Thing (Join-Path $Mods $o.Name) $at }
    }
    $script:Steps.Clear()  # from here on it counts
    Invoke-Tidy { Remove-EmptyAbove $gone }
}

# ---- there ----------------------------------------------------------------------------------------------------
function Get-Package {
    # The "mods" folder beside this script (release zip) or beside the tools folder (repository, after SETUP-AND-BUILD.bat).
    $above = Split-Path $PSScriptRoot  # nothing when the script lies at the top of a drive
    foreach ($p in @(Join-Path $PSScriptRoot 'mods') + @(if ($above) { Join-Path $above 'mods' })) {
        if ([IO.File]::Exists((Join-Path $p 'VINCO\VINCO.asi'))) { return $p }
    }
    Stop-Install 'There is no "mods" folder with VINCO beside this script. Unzip the whole download first and start the script from there.'
}

function Test-Package([string]$new) {
    # Everything that has to be there, unchanged; returns the paths to copy.
    $again = 'Unzip the download once more, or download it again.'
    $version = Read-FirstLine (Join-Path $new 'VINCO\VINCO-VERSION.txt')
    if ($version -notmatch '^\d+\.\d+\.\d+') { Stop-Install "VINCO\VINCO-VERSION.txt is missing or damaged in this download. $again" }
    $list = Read-FileList $new
    foreach ($need in 'VINCOHook.dll', 'VINCO\VINCO.asi', 'VINCO\VINCO-VERSION.txt') {
        if (-not $list.ContainsKey($need)) { Stop-Install "VINCO\VINCO-FILES.txt is missing or damaged in this download. $again" }
    }
    foreach ($rel in $list.Keys) {
        $file = Join-Path $new $rel
        if (-not [IO.File]::Exists($file)) { Stop-Install "$rel is missing in this download (a virus scanner may have taken it). $again" }
        if ((Get-Sum $file) -ne $list[$rel]) { Stop-Install "$rel is damaged or was changed. $again" }
    }
    $pages = @(Get-FilesBelow (Join-Path $new $PageDir.TrimEnd('\')) | ForEach-Object { $PageDir + $_ })
    if ((Read-FirstLine (Join-Path $new 'VINCO\VINCO-FILES.txt')) -match '\((\d+) picture pages\)' -and $pages.Count -lt [int]$Matches[1]) {
        Stop-Install "$([int]$Matches[1] - $pages.Count) picture pages are missing in this download. $again"
    }
    return [pscustomobject]@{ Version = $version; Files = @($list.Keys | Sort-Object); Pages = $pages }
}

function Install-Package([string]$new, $package) {
    $backup = Get-FreeName "$(if ($Have.Kind) { $Have.Version } else { 'files' })-$Stamp"
    $oldItems = @(Get-OldItems)
    $had = Read-FileList $Mods; $brings = Read-FileList $new
    $bringsMods = @($package.Files | ForEach-Object { Get-ModName $_ })
    $modNames = @($OwnMods) + $bringsMods + @($had.Keys | ForEach-Object { Get-ModName $_ }) | Sort-Object -Unique
    $others = Get-Strangers $modNames @($had, $brings)
    $move = @(if ($Have.Kind -eq 'new') { Select-NotOf @(Get-NewItems) $others }) + $oldItems
    $copy = @()  # into the backup as well, but they stay in place
    $retired = @()
    $script:Remarks = @()
    if ($Have.Kind -eq 'old' -or $oldItems) {  # also when 1.x was copied by hand over an old version
        foreach ($m in $RetiredMods) {  # only our own, and only the program: what it has saved, and what the player put there, stays
            $files = @(Get-FilesBelow (Join-Path $Mods "scripts\$m"))
            if ($files -notcontains 'main.lua') { continue }  # no mod: what an earlier update left there
            if ((Get-Maker $m) -ne 'ours') { $script:Remarks += "scripts\$m has the name of an old mod of VINCO, but nothing in it says that it is ours: it stays. While it is on, the same part of Better Life stays off."; continue }
            foreach ($f in $files) { if ($f -like '*.lua' -or $f -in 'manifest.ini', 'guide.txt') { $move += "scripts\$m\$f" } else { $copy += "scripts\$m\$f" } }
            $retired += $m
        }
        if ($retired) { $script:Remarks += "Parts of Better Life now, their old folders went into the backup: $($retired -join ', '). What they have saved stays in scripts." }
    }
    foreach ($m in $modNames) {
        if ($others[$m]) {
            if ($bringsMods -contains $m) { $script:Remarks += "scripts\$m is not VINCO's, or nothing in it says so: it stays as it is, and VINCO's own mod of this name was left out. To have that one, move the folder $m out of scripts and start this script once more." }
            continue
        }
        foreach ($f in Get-FilesBelow (Join-Path $Mods "scripts\$m")) {
            # Program parts move, so that no part of an old version is left; everything else could be the player's.
            $rel = "scripts\$m\$f"
            if ($move -contains $rel) { continue }
            if ($Have.Kind -ne 'new' -and ($f -like '*.lua' -or $f -like '*manifest.ini')) { $move += $rel } else { $copy += $rel }
        }
    }
    # The pictures behind a link are the player's own arrangement (one library for two layers): not touched.
    $allPages = @(if (-not (Test-Link (Join-Path $Mods $PageDir.TrimEnd('\')))) { $package.Pages })
    $pages = @($allPages | Where-Object { -not ([IO.File]::Exists((Join-Path $Mods $_)) -and (Test-Same (Join-Path $new $_) (Join-Path $Mods $_))) })
    # The hook comes last: without it nothing of a half copied version can start.
    $put = @(Select-NotOf $package.Files $others | Where-Object { $_ -ne 'VINCOHook.dll' }) + $pages + 'VINCO\VINCO-FILES.txt' + 'VINCOHook.dll'
    if ($allPages) {  # pages of the installed version that changed or are not needed any more
        $keep = @{}; foreach ($p in $allPages) { $keep[$p] = 1 }; foreach ($p in $pages) { $keep.Remove($p) }
        $move += @(Get-FilesBelow (Join-Path $Mods $PageDir.TrimEnd('\')) | ForEach-Object { $PageDir + $_ } | Where-Object { -not $keep.ContainsKey($_) })
    }
    $taken = @{}; foreach ($rel in $move) { $taken[$rel] = 1 }
    foreach ($rel in $put) {  # a file nobody expected lies in the place of one of ours: into the backup with it
        if (-not $taken.ContainsKey($rel) -and [IO.File]::Exists((Join-Path $Mods $rel))) { $move += $rel; $taken[$rel] = 1 }
    }
    $copy = @($copy | Where-Object { -not $taken.ContainsKey($_) })
    $changed = @(if ($had.Count) { Select-Changed $move @($had, $brings, (Get-RawModsList)) })
    $own = Get-FreeName "changed-files-$Stamp"
    if ($changed) { $script:Remarks += Get-ChangedText $changed $own }

    # What Windows would refuse half way
    $longest = @($move + $copy | ForEach-Object { (Join-Path $backup $_).Length }) + @($changed | ForEach-Object { (Join-Path $own $_).Length }) + @($put | ForEach-Object { (Join-Path $Mods $_).Length }) | Measure-Object -Maximum
    if ($PSVersionTable.PSVersion.Major -lt 6 -and $longest.Maximum -ge 260) { Stop-Install "The path of the mods folder is too long for Windows: $Mods. Move the layer to a shorter one, for example D:\Games." }
    $size = 0; foreach ($file in @($put | ForEach-Object { Join-Path $new $_ }) + @($copy + $changed | ForEach-Object { Join-Path $Mods $_ })) { $size += (New-Object IO.FileInfo $file).Length }
    try { $free = (New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($Mods))).AvailableFreeSpace } catch { $free = -1 }  # a network folder
    if ($free -ge 0 -and $free -lt $size + 50MB) { Stop-Install ("Not enough space: {0:N0} MB are needed, {1:N0} MB are free." -f (($size + 50MB) / 1MB), ($free / 1MB)) }

    # The note is there before anything changes, also when there is nothing to keep: a first installation can be cut off, too.
    $script:Making = $backup
    Write-Note $backup 'moving' $Have.Version $package.Version $put $copy $others
    foreach ($rel in $copy) { Copy-Thing (Join-Path $Mods $rel) (Join-Path $backup $rel) }
    foreach ($rel in $changed) { Copy-Thing (Join-Path $Mods $rel) (Join-Path $own $rel) }
    foreach ($rel in $move) { Move-Thing (Join-Path $Mods $rel) (Join-Path $backup $rel) }
    Write-Note $backup 'copying' $Have.Version $package.Version $put $copy $others
    foreach ($rel in $put) { Copy-Thing (Join-Path $new $rel) (Join-Path $Mods $rel) }
    if ($move -or $copy) { Write-Note $backup 'complete' $Have.Version $package.Version $put $copy $others }
    else { Remove-Note $backup; [void](Remove-IfEmpty $backup); [void](Remove-IfEmpty $Backups) }
    $script:Steps.Clear()  # from here on it counts
    $script:Making = ''

    Invoke-Tidy { Remove-EmptyAbove $move } | ForEach-Object { $script:Remarks += $_ }
    if ($move -or $copy) { return [IO.Path]::GetFileName($backup) }
}

# ---- only the mods --------------------------------------------------------------------------------------------
$ModsListName = 'VINCO\VINCO-MODS.txt'; $ModsSignName = 'VINCO\VINCO-MODS.sig'
$ModsNoteName = 'VINCO-MODS-BACKUP.txt'

function Get-PlainSum([string]$file) {
    # The SHA-256 with every line end as LF: so the list of the mods names its files (tools/mods_pack.py, menu/mod_signed.h).
    $latin = [Text.Encoding]::GetEncoding(28591)
    $bytes = $latin.GetBytes($latin.GetString([IO.File]::ReadAllBytes($file)).Replace("`r`n", "`n"))
    $sha = [Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($sha.ComputeHash($bytes)) -replace '-', '').ToLowerInvariant() } finally { $sha.Dispose() }
}

function Read-ModsList([string]$root) {
    # VINCO-MODS.txt: the version of the mods, the menu they need, and each file of each mod. $null: not there, or not as it is written.
    $file = Join-Path $root $ModsListName
    if (-not [IO.File]::Exists($file)) { return $null }
    $lines = [IO.File]::ReadAllText($file) -split "`n"
    if ($lines.Length -lt 5 -or $lines[0] -cne 'VINCO-MODS 1' -or $lines[1] -notmatch '^version (\d{1,4}(\.\d{1,4}){2,3})$') { return $null }
    $version = $Matches[1]
    if ($lines[2] -notmatch '^menu (\d{1,4}\.\d{1,4}\.\d{1,4})$') { return $null }
    $menu = $Matches[1]
    $files = @{}; $mods = @(); $mod = ''
    foreach ($line in $lines[3..($lines.Length - 1)]) {
        if ($line -cmatch '^mod ([a-z0-9][a-z0-9-]{0,63}) \d+$') { $mod = $Matches[1]; $mods += $mod }
        elseif ($mod -and $line -cmatch '^file ([A-Za-z0-9_.\-]+(/[A-Za-z0-9_.\-]+)*) ([0-9a-f]{64})$') {
            $rel = "scripts\$mod\" + ($Matches[1] -replace '/', '\')
            if (-not (Test-ListedPath $rel)) { return $null }
            $files[$rel] = $Matches[3]
        }
        elseif ($line -ne '') { return $null }
    }
    if (-not $mods) { return $null }
    return [pscustomobject]@{ Version = $version; Menu = $menu; Mods = $mods; Files = $files }
}

function Get-RawModsList {
    # What an update of the mods alone brought, for the update of everything: such a file is not one the player changed. The sums of that
    # list count line ends as LF, which is what our files have.
    $list = Read-ModsList $Mods
    if ($list) { return $list.Files } else { return @{} }
}

function Get-FourNumbers([string]$text) {
    if ($text -match '^(\d+)\.(\d+)\.(\d+)(?:\.(\d+))?') { return [version]"$($Matches[1]).$($Matches[2]).$($Matches[3]).$([int]$Matches[4])" }
}

function Test-ModTest([string]$rel) { return $rel -match '\\(test|[^\\]*_test)\.lua$' }  # they come with the pack of the mod tests, not with the mods

function Get-ModsPackage {
    foreach ($p in (Join-Path $PSScriptRoot 'mods'), (Join-Path (Split-Path $PSScriptRoot) 'mods')) {
        if ([IO.File]::Exists((Join-Path $p $ModsListName))) { return $p }
    }
    Stop-Install 'There is no "mods" folder with VINCO\VINCO-MODS.txt beside this script. Unzip the whole download first and start the script from there.'
}

function Clear-OldModsBackups {
    # The newest three stay. Only folders this part made: they hold its note.
    $all = @(if ([IO.Directory]::Exists($Backups)) { [IO.Directory]::GetDirectories($Backups) | Where-Object {
        [IO.Path]::GetFileName($_) -match '^mods-[\w.]+-\d{8}-\d{6}(-\d+)?$' -and -not (Test-Link $_) -and [IO.File]::Exists((Join-Path $_ $ModsNoteName)) } })
    foreach ($b in @($all | Sort-Object { [IO.Path]::GetFileName($_) -replace '^mods-[\w.]+-', '' } -Descending | Select-Object -Skip 3)) {
        try { Remove-Tree $b } catch { Write-Output "The old backup $([IO.Path]::GetFileName($b)) could not be deleted: $($_.Exception.GetBaseException().Message)" }
    }
}

function Install-ModsOnly([string]$new, $brings, $hadMods) {
    $again = 'Unzip the download once more, or download it again.'
    # 1. The download is whole: every file the list names is there as the list says, and no other file lies in the folder of a mod of ours.
    $put = @()
    foreach ($rel in $brings.Files.Keys) {
        $file = Join-Path $new $rel
        if (-not [IO.File]::Exists($file)) {
            if (Test-ModTest $rel) { continue }
            Stop-Install "$rel is missing in this download (a virus scanner may have taken it). $again"
        }
        if ((Get-PlainSum $file) -ne $brings.Files[$rel]) { Stop-Install "$rel is damaged or was changed. $again" }
        $put += $rel
    }
    foreach ($m in $brings.Mods) {
        foreach ($f in Get-FilesBelow (Join-Path $new "scripts\$m")) {
            if (-not $brings.Files.ContainsKey("scripts\$m\$f")) { Stop-Install "scripts\$m\$f is not in the list of this download. $again" }
        }
    }
    # 2. What is there. A mod of somebody else in a folder with one of our names is never touched.
    $had = Read-FileList $Mods
    $hadPlain = if ($hadMods) { $hadMods.Files } else { @{} }
    $others = Get-Strangers $brings.Mods @($had, $hadPlain, $brings.Files)
    $script:Remarks = @()
    foreach ($m in $brings.Mods) {
        if ($others[$m]) { $script:Remarks += "scripts\$m is not VINCO's, or nothing in it says so: it stays as it is, and VINCO's own mod of this name was left out. To have that one, move the folder $m out of scripts and start this script once more." }
    }
    $put = @(Select-NotOf $put $others | Sort-Object)
    # Files of ours that the new version no longer has: one that stays would make the menu take the mod for a changed one.
    $ours = @{}; foreach ($m in $brings.Mods) { if (-not $others[$m]) { $ours[$m] = 1 } }
    $gone = @(@($had.Keys) + @($hadPlain.Keys) | Sort-Object -Unique | Where-Object {
        $ours[(Get-ModName $_)] -and -not $brings.Files.ContainsKey($_) -and [IO.File]::Exists((Join-Path $Mods $_)) })
    $replace = @(); $fresh = @()
    foreach ($rel in $put) {
        $at = Join-Path $Mods $rel
        if (-not [IO.File]::Exists($at)) { $fresh += $rel }
        elseif ((Get-PlainSum $at) -ne $brings.Files[$rel]) { $replace += $rel }
    }
    # Files of our mods that somebody worked on: they differ from what the versions before brought. A copy of them stays for good.
    $changed = @(foreach ($rel in $replace + $gone) {
        $known = @(if ($had[$rel]) { $had[$rel] -eq (Get-Sum (Join-Path $Mods $rel)) }) + @(if ($hadPlain[$rel]) { $hadPlain[$rel] -eq (Get-PlainSum (Join-Path $Mods $rel)) })
        if ($known.Count -and $known -notcontains $true) { $rel }
    })
    $lists = @($ModsListName, $ModsSignName)
    $from = if ($hadMods) { $hadMods.Version } else { 'before' }
    $backup = Get-FreeName "mods-$from-$Stamp"
    $own = Get-FreeName "changed-files-$Stamp"
    if ($changed) { $script:Remarks += Get-ChangedText $changed $own }

    $longest = @($replace + $gone + $lists | ForEach-Object { (Join-Path $backup $_).Length }) + @($changed | ForEach-Object { (Join-Path $own $_).Length }) + @($put | ForEach-Object { (Join-Path $Mods $_).Length }) | Measure-Object -Maximum
    if ($PSVersionTable.PSVersion.Major -lt 6 -and $longest.Maximum -ge 260) { Stop-Install "The path of the mods folder is too long for Windows: $Mods. Move the layer to a shorter one, for example D:\Games." }
    $size = 0; foreach ($rel in $replace + $fresh) { $size += (New-Object IO.FileInfo (Join-Path $new $rel)).Length }
    try { $free = (New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($Mods))).AvailableFreeSpace } catch { $free = -1 }
    if ($free -ge 0 -and $free -lt $size + 50MB) { Stop-Install ("Not enough space: {0:N0} MB are needed, {1:N0} MB are free." -f (($size + 50MB) / 1MB), ($free / 1MB)) }

    # 3. Old ones into the backup, new ones in. A step that fails puts everything back (Undo-Steps, at the end of the script).
    $script:Making = $backup
    New-Folder $backup
    foreach ($rel in $changed) { Copy-Thing (Join-Path $Mods $rel) (Join-Path $own $rel) }
    foreach ($rel in $replace + $gone) { Move-Thing (Join-Path $Mods $rel) (Join-Path $backup $rel) }
    foreach ($rel in $lists) { if ([IO.File]::Exists((Join-Path $Mods $rel))) { Move-Thing (Join-Path $Mods $rel) (Join-Path $backup $rel) } }
    foreach ($rel in $replace + $fresh) { Copy-Thing (Join-Path $new $rel) (Join-Path $Mods $rel) }
    # The list comes last: until it is there the menu takes the new mods for changed ones, never changed ones for ours.
    foreach ($rel in $lists) { if ([IO.File]::Exists((Join-Path $new $rel))) { Copy-Thing (Join-Path $new $rel) (Join-Path $Mods $rel) } }
    [IO.File]::WriteAllLines((Join-Path $backup $ModsNoteName), [string[]]@("What install-vinco.ps1 -ModsOnly replaced: the mods $from, when the mods $($brings.Version) came.",
        'To go back, close the game and copy the folders "scripts" and "VINCO" of this folder over the ones in the mods folder.'), $script:Utf8)
    $script:Steps.Clear()  # from here on it counts
    $script:Making = ''
    Invoke-Tidy { Remove-EmptyAbove $gone } | ForEach-Object { $script:Remarks += $_ }
    return [pscustomobject]@{ Backup = [IO.Path]::GetFileName($backup); New = $fresh.Count; Replaced = $replace.Count; Gone = $gone.Count }
}

# ---- the run --------------------------------------------------------------------------------------------------
try {
    if ($Find) {
        $seen = @{}
        $show = { param($name, $folder)
            if ($folder -and [IO.Directory]::Exists($folder) -and -not $seen.ContainsKey($folder.ToLowerInvariant())) {
                $seen[$folder.ToLowerInvariant()] = 1
                Write-Output "$folder   ($name$(if ([IO.File]::Exists((Join-Path $folder 'VINCOHook.dll'))) { ', VINCO is in it' }))"
            }
        }
        foreach ($setting in 'LARP_MODS_DIR', 'BOGDY_MODS_DIR') { & $show "named by $setting" ([Environment]::GetEnvironmentVariable($setting)) }
        foreach ($pair in $LayerMods) { if ($env:LOCALAPPDATA) { & $show $pair[0] (Join-Path $env:LOCALAPPDATA $pair[1]) } }
        foreach ($p in @(Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -match $LayerPrograms })) {
            $file = try { $p.Path } catch { $null }
            if ($file) { & $show "beside $($p.ProcessName), which is running" (Join-Path (Split-Path $file) 'mods') }
        }
        if (-not $seen.Count) { Write-Output 'No mods folder found. Most layers have it beside their program: look for "mods" there, or let the launcher open it.' }
        else { Write-Output 'Install with: install-vinco.ps1 -Mods "<one of these folders>"' }
        exit 0
    }
    $Mods = $Mods.Trim().Trim('"').TrimEnd('\', '/')  # "D:\mods\" arrives with a quote at its end
    if ($Mods.Contains('"')) { Stop-Install 'Write the folder without a backslash at its end: Windows takes \" for a quote, and what follows is lost.' }
    if ($Mods -match ':$') { $Mods += '\' }
    if (-not (Test-Path -LiteralPath $Mods -PathType Container)) { Stop-Install "This folder does not exist: $Mods" }
    $Mods = (Resolve-Path -LiteralPath $Mods).ProviderPath.TrimEnd('\')
    $Backups = Join-Path $Mods 'VINCO-backups'
    $Stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    if ([IO.File]::Exists($Backups)) { Stop-Install "$Backups is a file. VINCO keeps its backups in a folder of that name: rename the file or take it out." }

    if ($List) {
        $all = @(Get-Backups)
        if (-not $all) { Write-Output 'No VINCO backups yet.' }
        foreach ($b in $all) { Write-Output "$($b.Name)$(if ($b.Note) { "  (replaced by $($b.Note.to))" })" }
        exit 0
    }
    if (-not [IO.File]::Exists((Join-Path $Mods 'VINCOHook.dll')) -and [IO.Directory]::Exists((Join-Path $Mods 'mods')) -and
        [IO.Directory]::GetFiles($Mods, '*.exe').Length) {
        Stop-Install "$Mods is the folder of the layer. Give its mods folder: -Mods `"$(Join-Path $Mods 'mods')`""
    }

    # 1. The game is closed
    if (-not $SkipProgramCheck) {
        $game = @(Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -match $LayerPrograms })
        if ($game) { Stop-Install "Close the game and its launcher first ($($game[0].ProcessName) is running)." }
    }
    foreach ($f in 'VINCOHook.dll', 'VINCO\VINCO.asi', 'VINCO\VincoStudio.dll', 'ViceHook.dll', 'ViceMenu.asi', 'VincoStudio.dll') {
        if (Test-InUse (Join-Path $Mods $f)) { Stop-Install "$f is in use, or Windows does not let you change it. Close the game and try again." }
    }

    # 2. What is there
    $Olds = @(Get-OldPrograms)
    $Have = Get-InstalledVersion
    $last = @(Get-Backups)[0]
    $lastNote = if ($last) { $last.Note }
    $unfinished = $lastNote -and $lastNote.state -ne 'complete'

    if ($Rollback) {
        $off = @(if ($Have.Kind -eq 'new' -and -not $lastNote) { Get-SwitchedOff })
        if ($off) {
            Restore-SwitchedOff $off
            $done = $true
            Write-Output 'Back to the older version that was still in the folder. Its settings are as they were on the day of the update.'
            Write-Output 'The mods in "scripts" are still the new ones: copy the folder "scripts" of the older download over them.'
        } elseif ($last) {
            Restore-Backup $last.FullName
            $done = $true
            $Olds = @(Get-OldPrograms)
            $Have = Get-InstalledVersion
            if ($Have.Kind) { Write-Output "Put back: $($last.Name). Start the game and press F4." }
            else { Write-Output "VINCO is taken out again: there was no version of it before ($($last.Name))." }
            if ($Have.Kind -eq 'old') { Write-Output 'Its settings are as they were on the day of the update. What you changed since then stays in mods\VINCO for later.' }
        } else {
            Stop-Install "There is no backup in $Backups, so there is nothing to go back to. To take VINCO out, delete VINCOHook.dll and the folder VINCO (your settings are in it)."
        }
        Clear-OldBackups
        exit 0
    }

    if ($ModsOnly) {
        $new = Get-ModsPackage
        if ($new.TrimEnd('\') -eq $Mods) { Stop-Install 'This is the mods folder of the download itself. Give the mods folder of the layer that starts your game.' }
        $brings = Read-ModsList $new
        if (-not $brings) { Stop-Install 'VINCO\VINCO-MODS.txt is damaged in this download. Unzip the download once more, or download it again.' }
        if ($unfinished) { Stop-Install 'The last run of this script was interrupted. Run it once without -ModsOnly first (with the whole download), or with -Rollback.' }
        $menu = Get-FourNumbers $Have.Version
        if ($Have.Kind -ne 'new' -or -not $menu) { Stop-Install "These are the mods alone. They need VINCO $($brings.Menu) or newer in this folder, and there is none: install VINCO-<version>-win64.zip first." }
        if ($menu -lt (Get-FourNumbers $brings.Menu)) { Stop-Install "These mods need VINCO $($brings.Menu) or newer. This folder has VINCO $($Have.Version): install the whole new version, or keep the mods you have. Nothing was changed." }
        $hadMods = Read-ModsList $Mods
        if ($hadMods -and (Get-FourNumbers $hadMods.Version) -gt (Get-FourNumbers $brings.Version) -and -not $Force) {
            Stop-Install "The mods in this folder are newer ($($hadMods.Version)) than the ones of this download ($($brings.Version)). Nothing was changed. -Force installs the older ones."
        }
        $made = Install-ModsOnly $new $brings $hadMods
        $done = $true
        Clear-OldModsBackups
        $script:Remarks | ForEach-Object { Write-Output $_ }
        if (-not [IO.File]::Exists((Join-Path $Mods $ModsSignName))) { Write-Output 'This download is not signed: the menu asks you about each of these mods as it does for a mod of somebody else.' }
        Write-Output "The mods $($brings.Version) are installed in $Mods ($($made.New) new files, $($made.Replaced) replaced, $($made.Gone) no longer needed). What was replaced: VINCO-backups\$($made.Backup). The menu is VINCO $($Have.Version), as before."
        exit 0
    }
    $new = Get-Package
    if ($new.TrimEnd('\') -eq $Mods) { Stop-Install 'This is the mods folder of the download itself. Give the mods folder of the layer that starts your game.' }
    $package = Test-Package $new
    if ($unfinished) {
        Restore-Backup $last.FullName
        Write-Output "The last run was interrupted. $(if ($lastNote.from) { "VINCO $($lastNote.from)" } else { 'What was there before' }) is put back first."
        $Olds = @(Get-OldPrograms)
        $Have = Get-InstalledVersion
        $Stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    }
    $foreign = Test-ForeignHook
    if ($foreign -and -not $Force) {
        Stop-Install 'Another hook (ViceHook.dll, not from VINCO) is in this mods folder. Only one hook can run in the game. Take it and its plugins out first, or use -Force: VINCO is installed then, but stays off as long as the other one is there.'
    }

    # 3. and 4. Old files into the backup, new ones in
    $made = Install-Package $new $package
    $done = $true
    Clear-OldBackups
    if ($made) { Write-Output "$(if ($Have.Kind) { "Backup of VINCO $($Have.Version)" } else { 'Files that were in the way' }): VINCO-backups\$made" }
    $script:Remarks | ForEach-Object { Write-Output $_ }
    if ($Have.Kind -eq 'old') { Write-Output 'At its first start VINCO takes over your settings. The old ones stay where they are.' }
    $asi = @([IO.Directory]::GetFiles($Mods, '*.asi') | Where-Object { Test-Holds $_ 'ViceHook.dll' } | ForEach-Object { [IO.Path]::GetFileName($_) })
    if ($asi) { Write-Output "Made for ViceHook, does not run with VINCO: $($asi -join ', ')" }
    if ($foreign) { Write-Output 'The other hook (ViceHook.dll) is still there: VINCO stays off until you take it out.' }
    Write-Output "VINCO $($package.Version) is installed in $Mods. Start the game and press F4."
    exit 0
} catch {
    $why = $_.Exception.GetBaseException().Message
    if ($_.Exception.GetBaseException() -isnot [InvalidOperationException]) { $why += " (line $($_.InvocationInfo.ScriptLineNumber))" }
    if ($done) {  # the files are in place: whoever reads "not done" would do it a second time
        Write-Output "Done. Only this went wrong after it: $why"
        exit 0
    }
    $stepped = $script:Steps.Count
    $left = @(Undo-Steps)
    try {
        if ($script:Making -and -not $left -and [IO.Directory]::Exists($script:Making)) { Remove-Note $script:Making; [void](Remove-IfEmpty $script:Making) }
        if ($script:Returning -and -not $left) {
            $b, $n = $script:Returning
            if ($n) { Write-Note $b $n.state $n.from $n.to $n.new $n.kept $n.others $n.changed } else { Remove-Note $b }
        }
        if ($Mods) { [void](Remove-IfEmpty "$Mods\VINCO-backups") }
    } catch { $why += " The note in VINCO-backups could not be put right either: $($_.Exception.GetBaseException().Message)" }
    [Console]::Error.WriteLine("Not done: $why")
    if ($left) { [Console]::Error.WriteLine("These could not be put back, move them by hand: $($left -join ', ')") }
    elseif ($stepped) { [Console]::Error.WriteLine('Everything is as it was before.') }
    exit 1
}
