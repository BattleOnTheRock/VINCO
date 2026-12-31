<#
Installer, package and build scripts, tried on made-up folders below the temp folder. Never touches a real mods folder.
  powershell -NoProfile -ExecutionPolicy Bypass -File tests\installtest.ps1 [-Root <source>] [-Keep] [-Build]
  -Build  also runs SETUP-AND-BUILD on a tiny project of the same shape (needs Visual C++, about two minutes)
  -Only   only one of: update, by-hand, cut-off, release (CTest runs the four beside each other)
Every run of the installer is a process of its own, as a player starts it.
#>
# old names on purpose, whole file: the folders of versions up to 0.10.0 are made up here
param([string]$Root = (Split-Path $PSScriptRoot), [switch]$Keep, [switch]$Build, [ValidateSet('', 'update', 'by-hand', 'cut-off', 'release')][string]$Only = '')
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path -LiteralPath $Root).ProviderPath
$Work = Join-Path ([IO.Path]::GetTempPath()) "vinco-installtest-$PID-$([Guid]::NewGuid().ToString('N').Substring(0, 6))"
$Utf8 = New-Object System.Text.UTF8Encoding($false)
$script:Checks = 0; $script:Failed = 0
$Mark = 'scriptSetUnloadCallback'
$OurAuthor = "author = VINC$([char]0xD8)`n"  # how a mod says that it is ours
$Shell = (Get-Process -Id $PID).Path

function Check([bool]$ok, [string]$what) {
    $script:Checks++
    if (-not $ok) { $script:Failed++; Write-Output "FAIL $what" }
}
function Put([string]$file, [string]$text) {
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($file))
    [IO.File]::WriteAllText($file, $text, $Utf8)
}
function Text([string]$file) { if ([IO.File]::Exists($file)) { [IO.File]::ReadAllText($file) } else { '<not there>' } }
function Sum([string]$file) { $s = [Security.Cryptography.SHA256]::Create(); ([BitConverter]::ToString($s.ComputeHash([IO.File]::ReadAllBytes($file))) -replace '-', '').ToLowerInvariant() }
function Tree([string]$folder, [string]$without = '^VINCO-backups') {
    # Every file with its content and every empty folder, to compare a folder before and after. An empty "scripts" does not count.
    $rows = @(Get-ChildItem -LiteralPath $folder -File -Recurse -Force | ForEach-Object { $_.FullName.Substring($folder.Length + 1) } | Where-Object { -not $without -or $_ -notmatch $without } |
              ForEach-Object { "$_ $(Sum (Join-Path $folder $_))" })
    $rows += @(Get-ChildItem -LiteralPath $folder -Directory -Recurse -Force | Where-Object { -not [IO.Directory]::GetFileSystemEntries($_.FullName).Length } |
               ForEach-Object { $_.FullName.Substring($folder.Length + 1) } | Where-Object { (-not $without -or $_ -notmatch $without) -and $_ -ne 'scripts' } | ForEach-Object { "$_ <empty>" })
    return (($rows | Sort-Object) -join "`n")
}
function Differences([string]$a, [string]$b) { (Compare-Object @($a -split "`n") @($b -split "`n") | Select-Object -First 4 | ForEach-Object { "$($_.SideIndicator) $($_.InputObject.Split(' ')[0])" }) -join ', ' }
function Run([string]$script, [string[]]$with) {
    # Exit code and everything it said
    $ErrorActionPreference = 'Continue'
    $out = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $script @with 2>&1 | ForEach-Object { "$_" }
    return [pscustomobject]@{ Code = $LASTEXITCODE; Out = ($out -join "`n") }
}
function Run-Line([string]$line) {
    # powershell.exe with a command line exactly as given, the same from every shell that runs this test
    $how = New-Object Diagnostics.ProcessStartInfo 'powershell.exe', $line
    $how.UseShellExecute = $false; $how.RedirectStandardOutput = $true; $how.RedirectStandardError = $true; $how.CreateNoWindow = $true
    $p = [Diagnostics.Process]::Start($how)
    $err = $p.StandardError.ReadToEndAsync(); $out = $p.StandardOutput.ReadToEnd(); $p.WaitForExit()
    return [pscustomobject]@{ Code = $p.ExitCode; Out = ($out + $err.Result).Trim() }
}
function Install([string]$release, [string]$mods, [string[]]$more = @('-SkipProgramCheck')) { return Run (Join-Path $release 'install-vinco.ps1') (@('-Mods', $mods) + $more) }
function Big([string]$file) {
    # 200 MB, so that a copy of it takes long enough to be cut off
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($file))
    $block = New-Object byte[] 1MB; (New-Object Random 7).NextBytes($block)
    $s = [IO.File]::Create($file); try { for ($i = 0; $i -lt 200; $i++) { $s.Write($block, 0, $block.Length) } } finally { $s.Dispose() }
}
function Cut-Off([string]$release, [string]$mods) {
    # Starts the installer and kills it while it copies. Says whether that worked.
    $script:process = Start-Process powershell.exe -WindowStyle Hidden -PassThru -ArgumentList '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$(Join-Path $release 'install-vinco.ps1')`"", '-Mods', "`"$mods`"", '-SkipProgramCheck'
    $backups = Join-Path $mods 'VINCO-backups'; $half = $false
    while (-not $half -and -not $script:process.HasExited) {
        if ([IO.Directory]::Exists($backups)) { $half = @([IO.Directory]::GetFiles($backups, '*', 'AllDirectories') | Where-Object { try { (New-Object IO.FileInfo $_).Length -gt 1MB } catch { $false } }).Count -gt 0 }
        if (-not $half) { Start-Sleep -Milliseconds 2 }
    }
    try { $script:process.Kill() } catch { }
    $script:process.WaitForExit(); $script:process = $null
    return $half -and [bool]@(Get-ChildItem $backups -Recurse -File | Where-Object { $_.Name -eq 'VINCO-BACKUP.txt' -and (Text $_.FullName) -notmatch 'state\tcomplete' })
}
function Backups([string]$mods, [string]$like = '*') { return @(Get-ChildItem -LiteralPath (Join-Path $mods 'VINCO-backups') -Directory -ErrorAction SilentlyContinue | Where-Object { $_.Name -like $like } | ForEach-Object { $_.Name }) }
function Leftovers([string]$mods) { return @(Get-ChildItem -LiteralPath $mods -File -Recurse -Force | Where-Object { $_.Name -like '*.part' }).Count }

function New-Release([string]$version, [hashtable]$change = @{}, [string[]]$without = @()) {
    # An unzipped download of 1.x with its list of files
    $dir = Join-Path $Work "release-$version-$($script:Checks)"
    $m = Join-Path $dir 'mods'
    $files = @{ 'VINCOHook.dll' = "hook $version"; 'VINCO/VINCO.asi' = "menu $version"; 'VINCO/VincoStudio.dll' = "vsAvailable $version"; 'VINCO/VINCO_Logo.png' = 'logo'
        'VINCO/VINCO_BaseCatalog.tsv' = "catalog $version"; 'VINCO/VINCO_Thumbs.tsv' = "index $version"; 'VINCO/lang/de.txt' = "de $version"; 'VINCO/lang/es.txt' = "es $version"
        'VINCO/mapnames/10-leonida.tsv' = "names $version"; 'VINCO/LICENSE.md' = 'licence'; 'VINCO/VINCO-VERSION.txt' = "$version`r`n"
        'scripts/better-life/main.lua' = "bundle $version"; 'scripts/better-life/manifest.ini' = "name = Better Life`n$OurAuthor"; 'scripts/better-life/parts/needs/main.lua' = "needs $version"
        'scripts/taxi/main.lua' = "taxi $version"; 'scripts/taxi/manifest.ini' = "name = Taxi`nversion = $version`n$OurAuthor"; 'VINCO/thumbs/vehicle_0.webp' = 'page A'; 'VINCO/thumbs/vehicle_1.webp' = "page B $version" }
    foreach ($k in $change.Keys) { $files[$k] = $change[$k] }
    foreach ($k in $without) { $files.Remove($k) }
    $rows = @("# VINCO ${version}: made up ($(@($files.Keys -like 'VINCO/thumbs/*').Count) picture pages).")
    foreach ($k in $files.Keys | Sort-Object) {
        Put (Join-Path $m $k) $files[$k]
        if ($k -notlike 'VINCO/thumbs/*') { $rows += "$(Sum (Join-Path $m $k))  $k" }
    }
    Put (Join-Path $m 'VINCO\VINCO-FILES.txt') (($rows -join "`r`n") + "`r`n")
    Copy-Item (Join-Path $Root 'tools\install-vinco.ps1') $dir
    return $dir
}

function New-Mods([string]$name) { $m = Join-Path $Work "$name-$($script:Checks)\mods"; [void][IO.Directory]::CreateDirectory($m); return $m }

function Add-Player([string]$mods) {
    # What belongs to the player and to others
    foreach ($f in 'ViceMenu_Settings.ini', 'ViceMenu_Profile_1.ini', 'ViceMenu_Cars.txt', 'ViceHook_Catalog.tsv', 'ViceMenu_Backups\Settings_2026-12-20_a.ini', 'ViceMenu props\my town.txt',
        'ViceLogs\ViceHook_2026-12-20_10-00-00.log', 'mapnames\20-mine.tsv', 'lang\fr.txt', 'VINCO_Launch.png', 'scripts\my-mod\main.lua', 'scripts\my-mod\store.json', 'OtherMod.asi') { Put (Join-Path $mods $f) "mine: $f" }
    foreach ($d in 'scripts\my-mod\saves', 'scripts\my-mod\screens\new') { [void][IO.Directory]::CreateDirectory((Join-Path $mods $d)) }  # empty, and the mod counts on them
}

function New-Old([string]$name, [string]$version) {
    # A mods folder of 0.3.4 or 0.10.0 with everything a player adds to it
    $m = New-Mods $name
    Put (Join-Path $m 'ViceHook.dll') "MZ`0old hook $version`0$Mark`0"
    Put (Join-Path $m 'ViceMenu.asi') "MZ`0old menu $version`0ViceHook.dll`0$Mark`0"
    foreach ($f in 'ViceHook_BaseCatalog.tsv', 'ViceHook_ModelNames.tsv', 'ViceHook_Thumbs.tsv', 'VINCO_Logo.png', 'VINCO-LICENSE', 'VINCO-NOTICE.md', 'VINCO-LICENSE-Lua.txt', 'thumbs\vehicle_0.webp', 'thumbs\vehicle_1.webp') { Put (Join-Path $m $f) "$version $f" }
    if ($version -ne '0.3.4') {
        Put (Join-Path $m 'VINCO-VERSION.txt') "$version`r`n"
        Put (Join-Path $m 'VincoStudio.dll') "MZ`0vsAvailable`0"
        foreach ($f in 'VINCO_Speedo.png', 'ViceHook_Clothing.tsv', 'ViceHook_Workshop.tsv', 'lang\de.txt', 'lang\es.txt', 'mapnames\10-leonida.tsv', 'scripts\better-life\main.lua', 'scripts\better-life\manifest.ini',
            'scripts\better-life\parts\gone\main.lua', 'scripts\taxi\main.lua', 'scripts\economy\main.lua', 'scripts\economy\manifest.ini', 'scripts\needs\main.lua') { Put (Join-Path $m $f) "$version $f" }
        foreach ($f in 'scripts\better-life\store.json', 'scripts\economy\store.json') { Put (Join-Path $m $f) "saved in $version" }
        foreach ($d in 'better-life', 'taxi') { Put (Join-Path $m "scripts\$d\manifest.ini") "id = $d`nversion = $version`n$OurAuthor" }
        # two old single mods, known as ours by the author in the manifest or by the comment at the top
        Put (Join-Path $m 'scripts\economy\manifest.ini') "id = economy`nname = Economy`nauthor = VINC$([char]0xD8)`n"; Put (Join-Path $m 'scripts\economy\my-list.txt') 'mine'
        Put (Join-Path $m 'scripts\needs\main.lua') "-- Needs: hunger and thirst.`n-- Built-in mod of VINCO (MIT), off until you switch it on.`n"
        [void][IO.Directory]::CreateDirectory((Join-Path $m 'scripts\economy\exports')); [void][IO.Directory]::CreateDirectory((Join-Path $m 'scripts\taxi\trips'))
    }
    Add-Player $m
    return $m
}

function Test-Player([string]$mods, [string]$when) {
    $probe = Join-Path $Work "probe-$($script:Checks)"; [void][IO.Directory]::CreateDirectory($probe); Add-Player $probe
    foreach ($f in Get-ChildItem $probe -File -Recurse) {
        $rel = $f.FullName.Substring($probe.Length + 1)
        Check ((Text (Join-Path $mods $rel)) -eq (Text $f.FullName)) "${when}: the player's file $rel is as it was"
    }
    foreach ($d in 'scripts\my-mod\saves', 'scripts\my-mod\screens\new') { Check (Test-Path (Join-Path $mods $d)) "${when}: the empty folder $d of another mod is there" }
}

function Test-Installed([string]$mods, [string]$release, [string]$when, [string]$without) {
    # without: what was left out on purpose, as a pattern
    foreach ($f in Get-ChildItem (Join-Path $release 'mods') -File -Recurse) {
        $rel = $f.FullName.Substring((Join-Path $release 'mods').Length + 1)
        if ($without -and $rel -match $without) { continue }
        Check ((Text (Join-Path $mods $rel)) -eq (Text $f.FullName)) "${when}: $rel is the new one"
    }
    $old = @(Get-ChildItem -LiteralPath $mods | Where-Object { $_.Name -match '^(ViceHook\.dll|ViceMenu\.asi|VincoStudio\.dll|VINCO-LICENSE|VINCO-NOTICE|VINCO_Logo|VINCO-VERSION|thumbs$|ViceHook_(Base|Model|Thumbs|Cloth|Work))' })
    Check ($old.Count -eq 0) "${when}: no program file of an old version is left ($($old.Name -join ', '))"
    Check ((Leftovers $mods) -eq 0) "${when}: no half files"
}

$held = $null; $process = $null; $zero = '0' * 64
try {
    [void][IO.Directory]::CreateDirectory($Work)
    $one = New-Release '1.0.0'
    $two = New-Release '1.0.1' @{ 'scripts/taxi/extra.lua' = 'new part'; 'VINCO/thumbs/vehicle_2.webp' = 'page C' } @('scripts/better-life/parts/needs/main.lua', 'VINCO/VincoStudio.dll')

    if ($Only -in '', 'update') {
        # ---- fresh
        $m = New-Mods 'fresh'
        $r = Install $one $m
        Check ($r.Code -eq 0 -and $r.Out -match 'VINCO 1\.0\.0 is installed') "fresh: $($r.Out)"
        Test-Installed $m $one 'fresh'
        Check (-not (Test-Path (Join-Path $m 'VINCO-backups'))) 'fresh: no backup of nothing'
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 1 -and $r.Out -match 'no backup' -and (Text (Join-Path $m 'VINCOHook.dll')) -eq 'hook 1.0.0') "fresh: nothing to go back to: $($r.Out)"
        $r = Install $one $m @('-List')
        Check ($r.Code -eq 0 -and $r.Out -match 'No VINCO backups') "fresh: list: $($r.Out)"

        # ---- fresh, with a mod of the same name (nothing in it says whose it is), other plugins, and a file in the way
        $m = New-Mods 'stranger'
        Put (Join-Path $m 'scripts\taxi\main.lua') 'a taxi of my own'; Put (Join-Path $m 'scripts\taxi\notes.txt') 'notes'; Put (Join-Path $m 'thumbs\x.png') 'not ours'
        Put (Join-Path $m 'Plugin.asi') "MZ`0VICEHOOK.dll`0"; Put (Join-Path $m 'VINCO\lang\de.txt') 'in the way'
        $before = Tree $m
        $r = Install $one $m
        Check ($r.Code -eq 0 -and $r.Out -match 'Made for ViceHook, does not run with VINCO: Plugin\.asi' -and $r.Out -match 'scripts\\taxi is not VINCO''s, .* stays') "stranger: $($r.Out)"
        Check ((Text (Join-Path $m 'thumbs\x.png')) -eq 'not ours' -and (Text (Join-Path $m 'scripts\taxi\notes.txt')) -eq 'notes' -and (Text (Join-Path $m 'scripts\taxi\main.lua')) -eq 'a taxi of my own' -and -not (Test-Path (Join-Path $m 'scripts\taxi\manifest.ini'))) 'stranger: other files and the whole mod stay'
        Check ((Text (Join-Path $m 'VINCO\VINCO.asi')) -eq 'menu 1.0.0' -and (Text (Join-Path $m 'VINCO\lang\de.txt')) -eq 'de 1.0.0' -and (Text (Join-Path $m 'scripts\better-life\main.lua')) -eq 'bundle 1.0.0') 'stranger: ours is installed beside it'
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Tree $m) -eq $before) "stranger: back as it was: $($r.Out) $(Differences $before (Tree $m))"

        # ---- a mod of somebody else with the name of one we have: it stays through every update, and is named each time
        foreach ($case in '0.3.4, no author', '1.0.0, another author', '1.0.0, no manifest', 'a name that comes later') {
            $name = if ($case -like 'a name*') { 'heist' } elseif ($case -like '0.3.4*') { 'pet' } else { 'taxi' }
            $with = { param($v) $c = @{ 'scripts/pet/main.lua' = "pet $v"; 'scripts/pet/manifest.ini' = "name = Pet`n$OurAuthor" }; if ($v -ne '1.0.0') { $c['scripts/heist/main.lua'] = "heist $v" }; $c }
            $releases = foreach ($v in '1.0.0', '1.0.1', '1.0.2', '1.0.3', '1.0.4') { New-Release $v (& $with $v) }
            $m = if ($case -like '0.3.4*') { New-Old 'theirs' '0.3.4' } else { New-Mods 'theirs' }
            if ($case -notlike '0.3.4*') { $r = Install $releases[0] $m; Check ($r.Code -eq 0) "theirs, ${case}: $($r.Out)" }
            $at = Join-Path $m "scripts\$name"
            if (Test-Path $at) { Remove-Item $at -Recurse }
            Put (Join-Path $at 'main.lua') '-- theirs'; Put (Join-Path $at 'extra.lua') 'theirs, too'; Put (Join-Path $at 'store.json') 'theirs saved'
            if ($case -notlike '*no manifest') { Put (Join-Path $at 'manifest.ini') "name = Mine`n$(if ($case -notlike '*no author') { "author = Bob`n" })" }
            $theirs = Tree $at
            foreach ($release in $releases) {
                Start-Sleep -Milliseconds 1050
                $r = Install $release $m
                $named = $r.Out -match "scripts\\$name is not VINCO's, .* it stays as it is" -or ($name -eq 'heist' -and $release -eq $releases[0])  # that version has none
                Check ($r.Code -eq 0 -and $named -and $r.Out -notmatch 'Changed since' -and (Tree $at) -eq $theirs) "theirs, ${case}: $($r.Out) $(Differences $theirs (Tree $at))"
                Test-Installed $m $release "theirs, $case" "^scripts\\$name\\"
            }
            $r = Install $releases[0] $m @('-Rollback', '-SkipProgramCheck')
            Check ($r.Code -eq 0 -and (Tree $at) -eq $theirs -and (Text (Join-Path $m 'VINCOHook.dll')) -eq 'hook 1.0.3') "theirs, ${case}, back: $($r.Out) $(Differences $theirs (Tree $at))"
            # taken out: ours comes with the next run
            Remove-Item $at -Recurse; Start-Sleep -Milliseconds 1050
            $r = Install $releases[4] $m; Check ($r.Code -eq 0 -and $r.Out -notmatch "not VINCO's") "theirs, ${case}, taken out: $($r.Out)"
            Test-Installed $m $releases[4] "theirs, $case, taken out"
        }

        # ---- it came after the update, and the version before is put back, also when that is cut off half way
        $m = New-Old 'theirs-later' '0.10.0'; [void](Install $one $m)
        foreach ($d in 'taxi', 'economy') { Remove-Item (Join-Path $m "scripts\$d") -Recurse; Put (Join-Path $m "scripts\$d\main.lua") '-- theirs'; Put (Join-Path $m "scripts\$d\store.json") 'theirs saved' }
        $copy = New-Mods 'theirs-later-cut'; Copy-Item (Join-Path $m '*') $copy -Recurse
        $note = Join-Path $copy "VINCO-backups\$(Backups $copy)\VINCO-BACKUP.txt"
        Put $note ((Text $note) -replace 'state\tcomplete', "state`treturning" -replace '(?m)^end', "other`ttaxi`r`nother`teconomy`r`nend"); Remove-Item (Join-Path $copy 'VINCO\VINCO-FILES.txt')
        foreach ($f in $m, $copy) {
            $r = Install $one $f @('-Rollback', '-SkipProgramCheck')
            Check ($r.Code -eq 0 -and $r.Out -match "Not VINCO's, .*: scripts\\economy, scripts\\taxi\." -and (Text (Join-Path $f 'ViceHook.dll')) -match '0\.10\.0' -and (Text (Join-Path $f 'scripts\better-life\main.lua')) -match '0\.10\.0') "theirs came later, back: $($r.Out)"
            foreach ($d in 'taxi', 'economy') { Check ((Text (Join-Path $f "scripts\$d\main.lua")) -eq '-- theirs' -and (Text (Join-Path $f "scripts\$d\store.json")) -eq 'theirs saved' -and -not (Test-Path (Join-Path $f "scripts\$d\manifest.ini"))) "theirs came later, back: $d is as it was" }
        }
        # what the note says about them is written when the way back begins, and an update that is cut off does not lose it
        $m = New-Mods 'theirs-note'; [void](Install $one $m); Put (Join-Path $m 'scripts\taxi\manifest.ini') "author = Bob  ; VINCO`n"; Start-Sleep -Milliseconds 1050
        $r = Install $two $m; Check ((Text (Join-Path $m "VINCO-backups\$(Backups $m)\VINCO-BACKUP.txt")) -match "(?m)^other`ttaxi\r?$") "theirs, in the note: $($r.Out)"

        # ---- one of ours that names nobody is known by the list of files; what somebody changed in ours is kept for good, and said
        $m = New-Mods 'changed'; $nameless = @{ 'scripts/taxi/manifest.ini' = "name = Taxi`n"; 'scripts/taxi/same.lua' = 'same' }
        $first = New-Release '1.0.0' $nameless; [void](Install $first $m)
        Put (Join-Path $m 'scripts\taxi\main.lua') 'my own work'; Put (Join-Path $m 'scripts\better-life\main.lua') 'laid over it'
        foreach ($v in '1.0.1', '1.0.2', '1.0.3', '1.0.4') {
            Start-Sleep -Milliseconds 1050
            $later = New-Release $v $nameless; $r = Install $later $m
            Check ($r.Code -eq 0 -and ($r.Out -match 'Changed since VINCO was installed, .*: scripts\\better-life\\main\.lua, scripts\\taxi\\main\.lua\.') -eq ($v -eq '1.0.1') -and $r.Out -notmatch "not VINCO's") "changed, ${v}: $($r.Out)"
            Test-Installed $m $later "changed, $v"
        }
        # a text of a language somebody made better: kept, and said
        $words = New-Mods 'changed-words'; $texts = @{ 'VINCO/lang/xx.txt' = "Open => Auf`n" }
        [void](Install (New-Release '1.0.0' $texts) $words); Put (Join-Path $words 'VINCO\lang\xx.txt') 'better words'; Start-Sleep -Milliseconds 1050
        $r = Install (New-Release '1.0.1' $texts) $words
        Check ($r.Code -eq 0 -and $r.Out -match 'Changed since VINCO was installed, .*VINCO\\lang\\xx\.txt' -and @(Get-ChildItem (Join-Path $words 'VINCO-backups\changed-files-*\VINCO\lang\xx.txt') | Where-Object { (Text $_.FullName) -eq 'better words' }).Count -eq 1) "changed words: $($r.Out)"
        $b = Join-Path $m "VINCO-backups\$(Backups $m 'changed-files-*')\scripts"
        Check ((Text "$b\taxi\main.lua") -eq 'my own work' -and (Text "$b\better-life\main.lua") -eq 'laid over it' -and @(Get-ChildItem $b -File -Recurse).Count -eq 2) 'changed: four updates later both files are there, and only they'
        Put (Join-Path $m 'scripts\taxi\main.lua') 'work after it'; Start-Sleep -Milliseconds 1050
        $r = Install $first $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and $r.Out -match 'Changed since' -and (Text (Join-Path $m 'scripts\taxi\main.lua')) -eq 'taxi 1.0.3' -and @(Get-ChildItem (Join-Path $m 'VINCO-backups\changed-files-*\scripts\taxi\main.lua') | Where-Object { (Text $_.FullName) -eq 'work after it' }).Count -eq 1) "changed, back: $($r.Out)"
        # the same when the way back is cut off: before the first file moved, after the changed files moved, after everything moved
        $m = New-Mods 'changed-cut'; [void](Install $first $m); Start-Sleep -Milliseconds 1050
        $later = New-Release '1.0.1' $nameless; [void](Install $later $m)
        $b = Backups $m; $clean = New-Mods 'unchanged-cut'; Copy-Item (Join-Path $m '*') $clean -Recurse
        Put (Join-Path $m 'scripts\taxi\main.lua') 'my own work'; Put (Join-Path $m 'scripts\better-life\main.lua') 'laid over it'
        foreach ($cut in 'nothing moved', 'one moved', 'all moved', 'one more run') {
            $copy = New-Mods 'changed-cut-copy'; Copy-Item (Join-Path $m '*') $copy -Recurse
            $note = Join-Path $copy "VINCO-backups\$b\VINCO-BACKUP.txt"
            Put $note ((Text $note) -replace 'state\tcomplete', "state`t$(if ($cut -eq 'all moved') { 'moving' } else { 'returning' })" -replace '(?m)^end', "changed`tchanged-files-20260101-000000`r`nchanged`t..\scripts`r`nend")
            $early = Join-Path $copy 'VINCO-backups\changed-files-20260101-000000\scripts'
            if ($cut -ne 'nothing moved') { [void][IO.Directory]::CreateDirectory("$early\better-life"); Move-Item (Join-Path $copy 'scripts\better-life\main.lua') "$early\better-life" }
            if ($cut -eq 'all moved') {
                [void][IO.Directory]::CreateDirectory("$early\taxi"); Move-Item (Join-Path $copy 'scripts\taxi\main.lua') "$early\taxi"
                foreach ($f in Get-ChildItem (Join-Path $later 'mods') -File -Recurse) { $at = Join-Path $copy $f.FullName.Substring((Join-Path $later 'mods').Length + 1); if ($at -notlike '*vehicle_0.webp' -and (Test-Path $at)) { Remove-Item $at } }
            }
            # the next run may also be an update, and may fail and be started again
            if ($cut -eq 'one more run') {
                $now = Tree $copy ''; $held = [IO.File]::Open((Join-Path $copy "VINCO-backups\$b\VINCOHook.dll"), 'Open', 'Read', 'Read')
                $r = Install $later $copy; $held.Dispose()
                Check ($r.Code -eq 1 -and $r.Out -match 'as it was before' -and (Tree $copy '') -eq ($now -replace '(?m)^(VINCO-backups\\[^\r\n]*VINCO-BACKUP\.txt) .*', "`$1 $(Sum $note)")) "changed, back was cut off, and failed: $($r.Out)"
                $r = Install $later $copy; Test-Installed $copy $later "changed, back was cut off: $cut"
            } else {
                $r = Install $first $copy @('-Rollback', '-SkipProgramCheck'); Test-Installed $copy $first "changed, back was cut off: $cut"
            }
            $kept = @(Get-ChildItem (Join-Path $copy 'VINCO-backups') -File -Recurse | Where-Object { $_.FullName -match '\\changed-files-' })
            Check ($r.Code -eq 0 -and (($kept | ForEach-Object { Text $_.FullName } | Sort-Object) -join ', ') -eq 'laid over it, my own work') "changed, back was cut off: $cut, both files are kept, and only they ($($kept.FullName -join ', ')): $($r.Out)"
            foreach ($f in $kept) { Check ($r.Out -match [regex]::Escape("scripts\$($f.Directory.Name)\main.lua") -and $r.Out -match [regex]::Escape(($f.FullName -replace '^.*\\(VINCO-backups\\[^\\]+)\\.*$', '$1'))) "changed, back was cut off: $cut, $($f.Directory.Name) is named: $($r.Out)" }
        }
        # nobody changed anything: an update and then the way back are cut off, and the list of files is not there (any more)
        $note = Join-Path $clean "VINCO-backups\$b\VINCO-BACKUP.txt"; Put $note ((Text $note) -replace 'state\tcomplete', "state`treturning"); Remove-Item (Join-Path $clean 'VINCO\VINCO-FILES.txt')
        $r = Install $first $clean @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and $r.Out -notmatch 'Changed since' -and -not (Backups $clean 'changed-files-*')) "unchanged, back was cut off: $($r.Out)"

        # ---- from 0.3.4 and from 0.10.0, and back
        foreach ($v in '0.3.4', '0.10.0', '0.11.0') {
            $m = New-Old "from-$v" $v
            $before = Tree $m
            $r = Install $one $m
            Check ($r.Code -eq 0 -and $r.Out -match 'takes over your settings') "from ${v}: $($r.Out)"
            Test-Installed $m $one "from $v"
            Test-Player $m "from $v"
            $b = @(Backups $m)
            $want = if ($v -eq '0.3.4') { 'older-*' } else { "$v-*" }
            Check ($b.Count -eq 1 -and $b[0] -like $want -and $b[0] -match '-\d{8}-\d{6}$') "from ${v}: one backup with the version and the time ($b)"
            foreach ($rel in 'ViceHook.dll', 'ViceMenu.asi', 'thumbs\vehicle_1.webp', 'VINCO-LICENSE') { Check (Test-Path (Join-Path $m "VINCO-backups\$b\$rel")) "from ${v}: $rel is in the backup" }
            if ($v -ne '0.3.4') {
                foreach ($rel in 'scripts\economy\main.lua', 'scripts\economy\manifest.ini', 'scripts\needs') { Check (-not (Test-Path (Join-Path $m $rel)) -and (Test-Path (Join-Path $m "VINCO-backups\$b\$rel"))) "from ${v}: $rel of a single mod that is a part of Better Life now is in the backup" }
                Check ((Text (Join-Path $m 'scripts\economy\store.json')) -eq "saved in $v" -and (Text (Join-Path $m 'scripts\economy\my-list.txt')) -eq 'mine' -and (Test-Path (Join-Path $m "VINCO-backups\$b\scripts\economy\store.json"))) "from ${v}: what such a mod has saved stays, and is in the backup as well"
                Check ($r.Out -match 'Parts of Better Life now, .*: economy, needs\.') "from ${v}: it is said: $($r.Out)"
                Check ((Text (Join-Path $m 'scripts\better-life\store.json')) -eq "saved in $v") "from ${v}: what a mod has saved stays"
                Check (-not (Test-Path (Join-Path $m 'scripts\better-life\parts\gone'))) "from ${v}: a part that is no longer there does not stay behind"
                Check ((Test-Path (Join-Path $m 'lang\fr.txt')) -and -not (Test-Path (Join-Path $m 'lang\de.txt'))) "from ${v}: of the folder lang only our files go"
            }
            # the game ran: settings were taken over, and changed
            Put (Join-Path $m 'VINCO\VINCO_Settings.ini') 'changed in 1.0'; Put (Join-Path $m 'VINCO\logs\VINCOHook_x.log') 'log'
            if ($v -ne '0.3.4') { Put (Join-Path $m 'scripts\better-life\store.json') 'saved in 1.0' }
            $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
            Check ($r.Code -eq 0 -and $r.Out -match 'as they were on the day of the update') "back to ${v}: $($r.Out)"
            Check (-not (Test-Path (Join-Path $m 'VINCOHook.dll')) -and -not (Test-Path (Join-Path $m 'VINCO\VINCO.asi')) -and -not (Test-Path (Join-Path $m 'VINCO\thumbs'))) "back to ${v}: nothing of 1.0 can start any more"
            Check ((Text (Join-Path $m 'VINCO\VINCO_Settings.ini')) -eq 'changed in 1.0' -and (Test-Path (Join-Path $m 'VINCO\logs\VINCOHook_x.log'))) "back to ${v}: settings and logs of 1.0 stay for later"
            if ($v -ne '0.3.4') {
                Check ((Text (Join-Path $m 'scripts\better-life\store.json')) -eq 'saved in 1.0') "back to ${v}: what a mod has saved since stays"
                Check (@(Get-ChildItem (Join-Path $m 'VINCO-backups\*-restored\scripts\better-life\store.json')).Count -eq 1) "back to ${v}: the state of the day of the update is still in VINCO-backups"
                Put (Join-Path $m 'scripts\better-life\store.json') "saved in $v"
            }
            Remove-Item (Join-Path $m 'VINCO') -Recurse
            Check ((Tree $m) -eq $before) "back to ${v}: everything as before the update: $(Differences $before (Tree $m))"
            Check ((Backups $m '*-rolled-back').Count -eq 1) "back to ${v}: 1.0 is set aside"
            # and forward again
            $r = Install $two $m
            Check ($r.Code -eq 0) "from $v again: $($r.Out)"
            Test-Installed $m $two "from $v again"
            Test-Player $m "from $v again"
        }

        # ---- mods of others with the names of ours: old single mods that are gone, and one VINCO brings
        $m = New-Old 'same-names' '0.10.0'
        $theirs = @{ 'sleep\main.lua' = '-- by Somebody Else'; 'sleep\manifest.ini' = "id = sleep`nname = Sleep Anywhere`nauthor = Somebody Else`n"; 'sleep\store.json' = 'nights'
                     'houses\main.lua' = '-- nothing says whose this is'; 'houses\store.json' = 'rooms'
                     'hardcore\main.lua' = "-- Built-in mod of VINCO (MIT), changed by me`n"; 'hardcore\manifest.ini' = "author = Vincent`n" }
        foreach ($f in $theirs.Keys) { Put (Join-Path $m "scripts\$f") $theirs[$f] }
        Put (Join-Path $m 'scripts\taxi\manifest.ini') "name = My Taxi`nauthor = Somebody Else`n"
        $taxi = Tree (Join-Path $m 'scripts\taxi')
        $r = Install $one $m
        foreach ($d in 'sleep', 'houses', 'hardcore') { Check ($r.Code -eq 0 -and $r.Out -match "scripts\\$d has the name of an old mod of VINCO, .* it stays") "same names: $d is named: $($r.Out)" }
        Check ($r.Out -match 'scripts\\taxi is not VINCO' -and $r.Out -notmatch 'scripts\\(economy|needs) has') "same names: the taxi of somebody else is named, ours are not: $($r.Out)"
        Test-Installed $m $one 'same names' '^scripts\\taxi\\'
        for ($i = 0; $i -lt 4; $i++) { Start-Sleep -Milliseconds 1050; $r = Install $(if ($i % 2) { $one } else { $two }) $m; Check ($r.Code -eq 0) "same names, update ${i}: $($r.Out)" }
        foreach ($f in $theirs.Keys) { Check ((Text (Join-Path $m "scripts\$f")) -eq $theirs[$f]) "same names, four updates later: $f is as it was" }
        Check ((Tree (Join-Path $m 'scripts\taxi')) -eq $taxi) 'same names, four updates later: the taxi is as it was'
        Check ((Text (Join-Path $m 'scripts\economy\store.json')) -eq 'saved in 0.10.0' -and @(Backups $m '0.10.0-*').Count -eq 1) 'four updates later the backup of 0.10.0 stays, it has no list of what is ours, and so does what our old mods have saved'

        # ---- our old map-markers: the one manifest of ours that does not name VINCO alone as its author. Only this folder, only this line
        $line = 'author = ViceHook (MIT), built into VINCO'
        $m = New-Old 'map-markers' '0.10.0'
        $theirs2 = @{ 'route-arrows\main.lua' = '-- arrows'; 'route-arrows\manifest.ini' = "id = route-arrows`n$line`n" }
        foreach ($f in $theirs2.Keys) { Put (Join-Path $m "scripts\$f") $theirs2[$f] }
        Put (Join-Path $m 'scripts\map-markers\main.lua') '-- markers'; Put (Join-Path $m 'scripts\map-markers\manifest.ini') "id = map-markers`nname = Map markers`n$line`n"; Put (Join-Path $m 'scripts\map-markers\store.json') 'places'
        $r = Install $one $m
        Check ($r.Code -eq 0 -and -not (Test-Path (Join-Path $m 'scripts\map-markers\main.lua')) -and -not (Test-Path (Join-Path $m 'scripts\map-markers\manifest.ini')) -and $r.Out -notmatch 'scripts\\map-markers has') "our old map-markers goes: $($r.Out)"
        Check ((Text (Join-Path $m 'scripts\map-markers\store.json')) -eq 'places') 'our old map-markers: what it has saved stays'
        Check (@(Get-ChildItem (Join-Path $m 'VINCO-backups\0.10.0-*\scripts\map-markers\main.lua')).Count -eq 1) 'our old map-markers is in the backup'
        foreach ($f in $theirs2.Keys) { Check ((Text (Join-Path $m "scripts\$f")) -eq $theirs2[$f]) "the same line in another folder: $f stays" }
        Check ($r.Out -match 'scripts\\route-arrows has the name of an old mod of VINCO, .* it stays') "the same line in another folder is named: $($r.Out)"
        foreach ($author in 'Somebody Else', 'ViceHook (MIT), built into VINCO by me', 'somebody, for ViceHook and VINCO', 'vicehook (mit), built into vinco') {
            $m = New-Old 'map-markers-theirs' '0.10.0'
            Put (Join-Path $m 'scripts\map-markers\main.lua') '-- markers'; Put (Join-Path $m 'scripts\map-markers\manifest.ini') "author = $author`n"
            $r = Install $one $m
            Check ($r.Code -eq 0 -and (Text (Join-Path $m 'scripts\map-markers\main.lua')) -eq '-- markers' -and (Text (Join-Path $m 'scripts\map-markers\manifest.ini')) -eq "author = $author`n" -and
                   $r.Out -match 'scripts\\map-markers has the name of an old mod of VINCO, .* it stays') "map-markers by '$author' stays: $($r.Out)"
        }

        # a backup of an old script says nothing about them: they are not in the way either
        $m = New-Old 'same-names-back' '0.10.0'
        foreach ($f in $theirs.Keys) { Put (Join-Path $m "scripts\$f") $theirs[$f] }
        foreach ($p in @(('ViceHook.dll', "MZ`0$Mark`0 0.9.0"), ('ViceMenu.asi', "MZ`0$Mark`0 menu 0.9.0"), ('scripts\taxi\main.lua', 'taxi 0.9.0'))) { Put (Join-Path $m "VINCO-backups\0.9.0-20261221-120000\$($p[0])") $p[1] }
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Text (Join-Path $m 'scripts\taxi\main.lua')) -eq 'taxi 0.9.0' -and -not (Test-Path (Join-Path $m 'scripts\economy\main.lua'))) "same names, back with the backup of an old script: $($r.Out)"
        foreach ($f in $theirs.Keys) { Check ((Text (Join-Path $m "scripts\$f")) -eq $theirs[$f]) "same names, back with the backup of an old script: $f is as it was" }

        # ---- back, while something holds the folder of the backup: it is done, so it must not say "not done", and a second time takes the version before
        $m = New-Old 'back-held' '0.10.0'
        [void](Install $one $m); Start-Sleep -Milliseconds 1100; [void](Install $two $m)
        $b = Backups $m '1.0.0-*'
        $process = Start-Process cmd.exe -ArgumentList '/c', 'ping -n 120 127.0.0.1 >nul' -WorkingDirectory (Join-Path $m "VINCO-backups\$b") -WindowStyle Hidden -PassThru
        Start-Sleep -Milliseconds 500
        $r = Install $two $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and $r.Out -match "Put back: 1\.0\.0-" -and $r.Out -match 'Not tidied up' -and $r.Out -notmatch 'Not done' -and (Text (Join-Path $m 'VINCOHook.dll')) -eq 'hook 1.0.0') "back, the backup folder is held: $($r.Out)"
        Check ((Backups $m $b).Count -eq 1 -and (Text (Join-Path $m "VINCO-backups\$b\VINCO-BACKUP.txt")) -match 'state\taside') 'back, the backup folder is held: it is still there, and no backup any more'
        $r = Install $two $m @('-List')
        Check ($r.Out -match '^0\.10\.0-' -and $r.Out -notmatch '1\.0\.0-') "back, the backup folder is held: the list: $($r.Out)"
        & taskkill.exe /T /F /PID $process.Id | Out-Null; $process.WaitForExit(); $process = $null
        $r = Install $two $m; Check ($r.Code -eq 0 -and $r.Out -notmatch 'was interrupted') "back, the backup folder is held, then an update: $($r.Out)"
        Test-Installed $m $two 'back, the backup folder is held, then an update'

        # ---- 1.0.0 to 1.0.1 and back
        $m = New-Mods 'update'
        [void](Install $one $m)
        Put (Join-Path $m 'VINCO\VINCO_Settings.ini') 'mine'; Put (Join-Path $m 'scripts\taxi\store.json') 'fares'; Put (Join-Path $m 'VINCO\mapnames\20-mine.tsv') 'my names'; Put (Join-Path $m 'scripts\my-mod\main.lua') 'mine'
        Put (Join-Path $m 'VINCO\plugins\Other.asi') 'plugin'; Put (Join-Path $m 'VINCO\VINCO_Catalog.tsv') 'found'
        $before = Tree $m; $page = [IO.File]::GetCreationTimeUtc((Join-Path $m 'VINCO\thumbs\vehicle_0.webp'))
        Start-Sleep -Milliseconds 1100
        $r = Install $two $m
        Check ($r.Code -eq 0 -and $r.Out -match 'Backup of VINCO 1\.0\.0' -and $r.Out -notmatch 'takes over') "update: $($r.Out)"
        Test-Installed $m $two 'update'
        foreach ($rel in 'VINCO\VincoStudio.dll', 'scripts\better-life\parts') { Check (-not (Test-Path (Join-Path $m $rel))) "update: $rel is not in the new version and goes" }
        foreach ($p in @(('VINCO\VINCO_Settings.ini', 'mine'), ('scripts\taxi\store.json', 'fares'), ('VINCO\mapnames\20-mine.tsv', 'my names'), ('VINCO\plugins\Other.asi', 'plugin'), ('VINCO\VINCO_Catalog.tsv', 'found'))) {
            Check ((Text (Join-Path $m $p[0])) -eq $p[1]) "update: $($p[0]) stays" }
        Check ([IO.File]::GetCreationTimeUtc((Join-Path $m 'VINCO\thumbs\vehicle_0.webp')) -eq $page) 'update: a picture page that did not change is not copied again'
        $b = Backups $m
        Check (-not (Test-Path (Join-Path $m "VINCO-backups\$b\VINCO\thumbs\vehicle_0.webp")) -and (Test-Path (Join-Path $m "VINCO-backups\$b\VINCO\thumbs\vehicle_1.webp"))) 'update: only changed pages are in the backup'
        $r = Install $two $m @('-List')
        Check ($r.Out -match '^1\.0\.0-\d{8}-\d{6}  \(replaced by 1\.0\.1\)$') "list: $($r.Out)"
        $now = Tree $m ''
        $held = [IO.File]::Open((Join-Path $m "VINCO-backups\$b\VINCOHook.dll"), 'Open', 'Read', 'Read')
        $r = Install $two $m @('-Rollback', '-SkipProgramCheck'); $held.Dispose()
        Check ($r.Code -eq 1 -and $r.Out -match 'as it was before' -and (Tree $m '') -eq $now) "back fails half way: nothing changed: $($r.Out) $(Differences $now (Tree $m ''))"
        # cut off half way: the new files are aside, a part of the backup is back in place
        $copy = New-Mods 'cut-off-return'; Copy-Item (Join-Path $m '*') $copy -Recurse
        foreach ($f in Get-ChildItem (Join-Path $two 'mods') -File -Recurse) { $rel = $f.FullName.Substring((Join-Path $two 'mods').Length + 1); if ($rel -ne 'VINCO\thumbs\vehicle_0.webp') { Remove-Item (Join-Path $copy $rel) } }
        $half = Join-Path $copy "VINCO-backups\$b"
        Put (Join-Path $half 'VINCO-BACKUP.txt') ((Text (Join-Path $half 'VINCO-BACKUP.txt')) -replace 'state\tcomplete', "state`tmoving")
        foreach ($rel in 'VINCOHook.dll', 'VINCO\VINCO.asi', 'VINCO\VINCO-VERSION.txt', 'VINCO\VINCO-FILES.txt') { Move-Item (Join-Path $half $rel) (Join-Path $copy $rel) }
        $r = Install $two $copy @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Tree $copy) -eq $before) "back was cut off, once more: $($r.Out) $(Differences $before (Tree $copy))"
        $r = Install $two $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Tree $m) -eq $before) "update taken back: $($r.Out) $(Differences $before (Tree $m))"

        # ---- a hook that is switched off in the launcher; the newest three backups stay
        Rename-Item (Join-Path $m 'VINCOHook.dll') 'VINCOHook.dll.disabled'
        for ($i = 0; $i -lt 5; $i++) { Start-Sleep -Milliseconds 1050; $r = Install $(if ($i % 2) { $one } else { $two }) $m; Check ($r.Code -eq 0) "again ${i}: $($r.Out)" }
        Check (-not (Test-Path (Join-Path $m 'VINCOHook.dll.disabled')) -and (Test-Path (Join-Path $m 'VINCOHook.dll'))) 'update: one hook file, not a second one that is switched off'
        $b = @(Backups $m | Where-Object { $_ -notlike '*-rolled-back' -and $_ -notlike '*-restored' })
        $unsure = @($b | Where-Object { -not (Test-Path (Join-Path $m "VINCO-backups\$_\VINCO\VINCO-FILES.txt")) }); $b = @($b | Where-Object { (Test-Path (Join-Path $m "VINCO-backups\$_\VINCO\VINCO-FILES.txt")) })
        Check ($b.Count -eq 3) "the newest three backups stay ($($b -join ', '))"
    }

    if ($Only -in '', 'by-hand') {
        # ---- 1.0 copied by hand over 0.10.0: the hook switched the old files off
        $m = New-Old 'by-hand' '0.10.0'
        Copy-Item (Join-Path $one 'mods\*') $m -Recurse -Force
        Rename-Item (Join-Path $m 'ViceHook.dll') 'ViceHook.dll.disabled'; Rename-Item (Join-Path $m 'ViceMenu.asi') 'ViceMenu.asi.20261223-0600.disabled'; Rename-Item (Join-Path $m 'VincoStudio.dll') 'VincoStudio.dll.disabled'
        $copy = New-Mods 'by-hand-2'; Copy-Item (Join-Path $m '*') $copy -Recurse
        $before = Tree $copy
        $r = Install $two $m
        Check ($r.Code -eq 0) "by hand, then the script: $($r.Out)"
        Test-Installed $m $two 'by hand, then the script'
        Check (-not (Test-Path (Join-Path $m 'scripts\economy\main.lua')) -and (Test-Path (Join-Path $m 'scripts\economy\store.json')) -and (Test-Path (Join-Path $m 'VINCO-backups\1.0.0-*\scripts\economy\main.lua'))) 'by hand, then the script: single mods of Better Life go into the backup, what they saved stays'
        Test-Player $m 'by hand, then the script'
        $r = Install $one $copy @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Test-Path (Join-Path $copy 'ViceHook.dll')) -and (Test-Path (Join-Path $copy 'ViceMenu.asi')) -and -not (Test-Path (Join-Path $copy 'VINCOHook.dll')) -and -not (Test-Path (Join-Path $copy 'VINCO\VINCO.asi'))) "by hand, and back without a backup: $($r.Out)"
        Test-Player $copy 'by hand, and back'

        # ---- the same with the names the hook gives when ".disabled" is taken: a time in them. The newest version comes back.
        $guard = Join-Path $Root 'hook\guard_start.cpp'
        if (Test-Path $guard) { Check ((Text $guard).Contains('L".%04u-%02u-%02u_%02u-%02u-%02u"')) 'by hand: the hook still gives the names this test makes up' }
        foreach ($older in $true, $false) {
            $m = New-Old "by-hand-time-$older" '0.10.0'
            foreach ($f in 'ViceHook.dll', 'ViceMenu.asi') {
                $now = Text (Join-Path $m $f)
                Rename-Item (Join-Path $m $f) "$f.2026-12-23_15-00-00-2.disabled"
                if ($older) { foreach ($end in '.disabled', '.off', '.2026-12-23_14-59-59.disabled', '.2026-12-23_15-00-00.disabled') { Put (Join-Path $m "$f$end") ($now -replace '0\.10\.0', "0.9.0 $end") } }
            }
            Copy-Item (Join-Path $one 'mods\*') $m -Recurse -Force
            $copy = New-Mods "by-hand-time-2-$older"; Copy-Item (Join-Path $m '*') $copy -Recurse
            $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
            Check ($r.Code -eq 0 -and (Text (Join-Path $m 'ViceHook.dll')) -match 'old hook 0\.10\.0' -and (Text (Join-Path $m 'ViceMenu.asi')) -match 'old menu 0\.10\.0' -and -not (Test-Path (Join-Path $m 'VINCOHook.dll'))) "by hand, names with a time, older ones there: ${older}: 0.10.0 comes back: $($r.Out)"
            Check (@(Get-ChildItem $m | Where-Object { $_.Name -match '^Vice(Hook\.dll|Menu\.asi)\.' }).Count -eq $(if ($older) { 8 } else { 0 })) "by hand, names with a time, older ones there: ${older}: the others stay as they are"
            $r = Install $two $copy
            Check ($r.Code -eq 0) "by hand, names with a time, then the script: $($r.Out)"
            Test-Installed $copy $two "by hand, names with a time, older ones there: ${older}, then the script"
        }
        # half of an old version is no version to go back to
        $m = New-Old 'by-hand-half' '0.10.0'; Copy-Item (Join-Path $one 'mods\*') $m -Recurse -Force
        Remove-Item (Join-Path $m 'ViceHook.dll'); Rename-Item (Join-Path $m 'ViceMenu.asi') 'ViceMenu.asi.disabled'; $before = Tree $m ''
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 1 -and $r.Out -match 'no backup' -and (Tree $m '') -eq $before) "by hand, the old hook is gone: $($r.Out)"
        # a hook of somebody else came after that
        $m = New-Old 'by-hand-foreign' '0.10.0'; Copy-Item (Join-Path $one 'mods\*') $m -Recurse -Force
        foreach ($f in 'ViceHook.dll', 'ViceMenu.asi') { Rename-Item (Join-Path $m $f) "$f.disabled" }
        Put (Join-Path $m 'ViceHook.dll') "MZ`0another hook`0"; $before = Tree $m ''
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 1 -and $r.Out -match 'Another hook' -and (Tree $m '') -eq $before) "by hand, back, another hook is in the way: $($r.Out)"

        # ---- folders of the player in VINCO-backups are neither backups nor in the way
        $m = New-Old 'own-folder' '0.10.0'
        $own = 'my-saves', 'my-saves-20201231-120000', 'my-saves-20201231-120000-rolled-back', '1.0.0-20201231-120000-restored'
        foreach ($d in $own) { Put (Join-Path $m "VINCO-backups\$d\SAVE1.bin") 'precious' }
        [void][IO.Directory]::CreateDirectory((Join-Path $m 'VINCO-backups\my-empty'))
        $own | ForEach-Object { [IO.Directory]::SetLastWriteTime((Join-Path $m "VINCO-backups\$_"), '2020-12-31') }
        $before = Tree $m
        $r = Install $one $m @('-List'); Check ($r.Out -match 'No VINCO backups') "own folder: is no backup in the list: $($r.Out)"
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck'); Check ($r.Code -eq 1 -and $r.Out -match 'no backup' -and (Tree $m) -eq $before) "own folder: nothing to go back to: $($r.Out)"
        [void](Install $one $m); Put (Join-Path $m 'VINCO-backups\zz-new\SAVE2.bin') 'precious'
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and $r.Out -match 'Put back: 0\.10\.0-' -and (Tree $m) -eq $before) "own folder: back takes the real backup: $($r.Out) $(Differences $before (Tree $m))"
        for ($i = 0; $i -lt 5; $i++) { Start-Sleep -Milliseconds 1050; $r = Install $(if ($i % 2) { $one } else { $two }) $m; Check ($r.Code -eq 0) "own folder, update ${i}: $($r.Out)" }
        foreach ($d in $own) { Check ((Text (Join-Path $m "VINCO-backups\$d\SAVE1.bin")) -eq 'precious') "own folder: five updates later $d is there" }
        Check ((Text (Join-Path $m 'VINCO-backups\zz-new\SAVE2.bin')) -eq 'precious' -and (Test-Path (Join-Path $m 'VINCO-backups\my-empty')) -and @(Backups $m '*0-2026*' | Where-Object { $_ -notmatch 'rolled|restored' -and (Test-Path (Join-Path $m "VINCO-backups\$_\VINCO\VINCO-FILES.txt")) }).Count -le 3) 'own folder: the others too, and old backups go'
        for ($i = 0; $i -lt 5; $i++) { Start-Sleep -Milliseconds 1050; [void](Install $(if ($i % 2) { $one } else { $two }) $m); $r = Install $one $m @('-Rollback', '-SkipProgramCheck'); Check ($r.Code -eq 0) "own folder, there and back ${i}: $($r.Out)" }
        $b = @(Backups $m '*-rolled-back' | Where-Object { $_ -notlike 'my-saves*' }) + @(Backups $m '*-restored' | Where-Object { $_ -ne '1.0.0-20201231-120000-restored' })
        Check ($b.Count -eq 3) "own folder: of what rollbacks left the newest three stay ($($b -join ', '))"
        foreach ($d in $own) { Check ((Text (Join-Path $m "VINCO-backups\$d\SAVE1.bin")) -eq 'precious') "own folder: five rollbacks later $d is there" }

        # ---- the place of the backups cannot be used: the reason is said, nothing is changed
        $m = New-Old 'no-place' '0.10.0'; Put (Join-Path $m 'VINCO-backups') 'a file'; $before = Tree $m ''
        $r = Install $one $m
        Check ($r.Code -eq 1 -and $r.Out -match 'Not done: .*VINCO-backups is a file' -and (Tree $m '') -eq $before) "VINCO-backups is a file: $($r.Out)"
        Remove-Item (Join-Path $m 'VINCO-backups'); $before = Tree $m ''; $far = Join-Path $Work 'far'; [void][IO.Directory]::CreateDirectory($far)
        [void](New-Item -ItemType Junction -Path (Join-Path $m 'VINCO-backups') -Value $far); [IO.Directory]::Delete($far)
        $r = Install $one $m
        Check ($r.Code -eq 1 -and $r.Out -match 'Not done: ' -and $r.Out -notmatch '"Delete"') "VINCO-backups leads nowhere: $($r.Out)"
        [IO.Directory]::Delete((Join-Path $m 'VINCO-backups')); Check ((Tree $m '') -eq $before) 'VINCO-backups leads nowhere: nothing changed'

        # ---- a backup made by the script of 0.10.0 (no note in it)
        $m = New-Old 'old-backup' '0.10.0'
        foreach ($p in @(('ViceHook.dll', "MZ`0$Mark`0 0.9.0"), ('ViceMenu.asi', "MZ`0$Mark`0 menu 0.9.0"), ('VINCO-VERSION.txt', "0.9.0`r`n"), ('scripts\houses\main.lua', 'houses 0.9.0'))) { Put (Join-Path $m "VINCO-backups\0.9.0-20261221-120000\$($p[0])") $p[1] }
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Text (Join-Path $m 'ViceMenu.asi')) -match 'menu 0\.9\.0' -and (Text (Join-Path $m 'scripts\houses\main.lua')) -eq 'houses 0.9.0' -and -not (Test-Path (Join-Path $m 'scripts\better-life\main.lua')) -and (Test-Path (Join-Path $m 'thumbs\vehicle_0.webp'))) "backup of an old script: $($r.Out)"

        # ---- somebody else's hook
        $m = New-Mods 'foreign'
        Put (Join-Path $m 'ViceHook.dll') "MZ`0another hook`0"; Put (Join-Path $m 'ViceMenu.asi') "MZ`0another menu`0ViceHook.dll`0"
        $before = Tree $m
        $r = Install $one $m
        Check ($r.Code -eq 1 -and $r.Out -match 'Another hook' -and (Tree $m) -eq $before) "foreign hook: stops and changes nothing: $($r.Out)"
        $r = Install $one $m @('-Force', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and $r.Out -match 'stays off' -and (Text (Join-Path $m 'ViceHook.dll')) -match 'another hook' -and (Test-Path (Join-Path $m 'ViceMenu.asi')) -and (Test-Path (Join-Path $m 'VINCOHook.dll'))) "foreign hook, -Force: installed beside it, nothing of others touched: $($r.Out)"
        $m = New-Old 'foreign-later' '0.10.0'
        [void](Install $one $m)
        Put (Join-Path $m 'ViceHook.dll') "MZ`0another hook`0"; $before = Tree $m ''
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 1 -and $r.Out -match 'Another hook' -and (Tree $m '') -eq $before) "back, but another hook is in the way: $($r.Out)"
        $r = Install $one $m @('-Rollback', '-Force', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Text (Join-Path $m 'ViceHook.dll')) -match 'old hook 0\.10\.0' -and @(Get-ChildItem (Join-Path $m 'VINCO-backups\*-rolled-back\ViceHook.dll')).Count -eq 1) "back with -Force: the other hook is set aside: $($r.Out)"

        # ---- files in use
        $m = New-Old 'in-use' '0.10.0'; $before = Tree $m ''
        $held = [IO.File]::Open((Join-Path $m 'ViceMenu.asi'), 'Open', 'Read', 'Read')
        $r = Install $one $m; $held.Dispose()
        Check ($r.Code -eq 1 -and $r.Out -match 'ViceMenu\.asi is in use') "menu in use: $($r.Out)"
        Check ((Tree $m '') -eq $before) 'menu in use: nothing changed'
        $held = [IO.File]::Open((Join-Path $m 'thumbs\vehicle_1.webp'), 'Open', 'Read', 'Read')  # found out in the middle
        $r = Install $one $m; $held.Dispose()
        Check ($r.Code -eq 1 -and $r.Out -match 'cannot be moved' -and $r.Out -match 'as it was before') "picture in use: $($r.Out)"
        Check ((Tree $m '') -eq $before) "picture in use: everything is put back: $(Differences $before (Tree $m ''))"
        [void][IO.Directory]::CreateDirectory((Join-Path $m 'VINCO\VINCO.asi'))  # a folder where a file has to go: found out while copying
        $before = Tree $m ''
        $r = Install $one $m
        Check ($r.Code -eq 1 -and $r.Out -match 'cannot be written' -and (Tree $m '') -eq $before) "cannot be written: everything is put back: $($r.Out) $(Differences $before (Tree $m ''))"
        [IO.Directory]::Delete((Join-Path $m 'VINCO\VINCO.asi'))
        [IO.File]::SetAttributes((Join-Path $m 'ViceHook.dll'), 'ReadOnly'); [IO.File]::SetAttributes((Join-Path $m 'thumbs\vehicle_0.webp'), 'ReadOnly')
        $r = Install $one $m
        Check ($r.Code -eq 0) "read-only files: $($r.Out)"
        Test-Installed $m $one 'read-only files'
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Text (Join-Path $m 'ViceHook.dll')) -match 'old hook') "read-only files, back: $($r.Out)"

        # ---- a DLL that is really loaded, and a program with the name of a layer
        $m = New-Mods 'loaded'
        Copy-Item (Join-Path $env:SystemRoot 'System32\version.dll') (Join-Path $m 'VINCOHook.dll')
        $ready = Join-Path $Work 'loaded.txt'
        $code = "Add-Type 'using System.Runtime.InteropServices; public class L { [DllImport(\""kernel32\"", CharSet = CharSet.Unicode)] public static extern System.IntPtr LoadLibraryW(string s); }'; if ([L]::LoadLibraryW('$(Join-Path $m 'VINCOHook.dll')') -ne 0) { 'yes' | Set-Content '$ready' }; Start-Sleep 60"
        $process = Start-Process powershell.exe -ArgumentList '-NoProfile', '-Command', "`"$code`"" -WindowStyle Hidden -PassThru
        for ($i = 0; $i -lt 200 -and -not (Test-Path $ready); $i++) { Start-Sleep -Milliseconds 100 }
        Check (Test-Path $ready) 'loaded: the DLL is in another program'
        $r = Install $one $m
        Check ($r.Code -eq 1 -and $r.Out -match 'VINCOHook\.dll is in use') "loaded: $($r.Out)"
        $process.Kill(); $process.WaitForExit(); $process = $null
        $m = New-Mods 'running'
        Copy-Item (Join-Path $env:SystemRoot 'System32\PING.EXE') (Join-Path $Work 'foxhound.exe')
        $process = Start-Process (Join-Path $Work 'foxhound.exe') -ArgumentList '-n', '60', '127.0.0.1' -WindowStyle Hidden -PassThru
        $r = Install $one $m @()
        Check ($r.Code -eq 1 -and $r.Out -match 'is running') "a layer is running: $($r.Out)"
        $process.Kill(); $process.WaitForExit(); $process = $null
    }

    if ($Only -in '', 'cut-off') {
        # ---- an update that was cut off: the next run puts the old version back first
        foreach ($state in 'moving', 'copying') {
            $m = New-Old "cut-off-$state" '0.10.0'
            Put (Join-Path $m 'scripts\taxi\my-route.csv') ('A' * 5000)  # the player's, so it is only copied into the backup
            $before = Tree $m
            [void](Install $one $m)
            $b = Join-Path $m "VINCO-backups\$(Backups $m)"
            Put (Join-Path $b 'VINCO-BACKUP.txt') ((Text (Join-Path $b 'VINCO-BACKUP.txt')) -replace 'state\tcomplete', "state`t$state")
            if ($state -eq 'moving') { Put (Join-Path $b 'VINCO-BACKUP.txt') ((Text (Join-Path $b 'VINCO-BACKUP.txt')) -replace "kept`t[^`r`n]+`r?`n") }  # must also do without these lines
            Put (Join-Path $b 'scripts\taxi\my-route.csv') ('A' * 100); Put (Join-Path $b 'VINCO-COPYING.part') 'half'  # half a copy
            if ($state -eq 'moving') {  # half of the old files moved, nothing new there
                foreach ($rel in 'VINCOHook.dll', 'VINCO', 'scripts\better-life\parts', 'scripts\better-life\main.lua', 'scripts\better-life\manifest.ini', 'scripts\taxi\main.lua', 'scripts\taxi\manifest.ini') { Remove-Item (Join-Path $m $rel) -Recurse }
                Move-Item (Join-Path $b 'ViceHook.dll') $m; Move-Item (Join-Path $b 'thumbs') $m
            } else { Remove-Item (Join-Path $m 'VINCO\VINCO-FILES.txt'); Remove-Item (Join-Path $m 'VINCO\lang') -Recurse }
            $copy = New-Mods "cut-off-back-$state"; Copy-Item (Join-Path $m '*') $copy -Recurse
            $r = Install $one $copy @('-Rollback', '-SkipProgramCheck')
            Check ($r.Code -eq 0 -and (Tree $copy) -eq $before) "cut off while ${state}, back: $($r.Out) $(Differences $before (Tree $copy))"
            Start-Sleep -Milliseconds 1100
            $r = Install $two $m
            Check ($r.Code -eq 0 -and $r.Out -match 'was interrupted') "cut off while ${state}: $($r.Out)"
            Test-Installed $m $two "cut off while $state"
            Test-Player $m "cut off while $state"
            Check ((Text (Join-Path $m 'scripts\taxi\my-route.csv')) -eq ('A' * 5000)) "cut off while ${state}: the player's file is not replaced by half a copy"
            $b = Backups $m '0.10.0-*' | Where-Object { $_ -notmatch 'restored|rolled' }
            Check ($b.Count -eq 1 -and (Test-Path (Join-Path $m "VINCO-backups\$b\ViceHook.dll")) -and (Test-Path (Join-Path $m "VINCO-backups\$b\thumbs"))) "cut off while ${state}: the backup of 0.10.0 is whole ($b)"
            Put (Join-Path $m 'scripts\taxi\my-route.csv') 'a new route'
            $r = Install $two $m @('-Rollback', '-SkipProgramCheck')
            Check ($r.Code -eq 0 -and (Text (Join-Path $m 'scripts\taxi\my-route.csv')) -eq 'a new route' -and @(Get-ChildItem (Join-Path $m 'VINCO-backups\*-restored\scripts\taxi\my-route.csv')).Count -ge 1) "cut off while ${state}, back later: what the player changed since stays: $($r.Out)"
        }

        # the same with a program that is really killed: while it copies a file of the player, and while it copies the first installation
        $m = New-Old 'killed' '0.10.0'; Big (Join-Path $m 'scripts\taxi\my-route.csv'); $route = Sum (Join-Path $m 'scripts\taxi\my-route.csv'); $before = Tree $m
        Check (Cut-Off $one $m) 'killed while copying a file of the player'
        $r = Install $one $m
        Check ($r.Code -eq 0 -and $r.Out -match 'was interrupted' -and (Sum (Join-Path $m 'scripts\taxi\my-route.csv')) -eq $route) "killed, once more: the player's file is whole: $($r.Out)"
        Test-Installed $m $one 'killed, once more'
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Tree $m) -eq $before) "killed, once more, back: $($r.Out) $(Differences $before (Tree $m))"
        Remove-Item (Split-Path $m) -Recurse
        $large = New-Release '1.0.3'; Big (Join-Path $large 'mods\VINCO\VINCO_Clothing.tsv')
        $list = Join-Path $large 'mods\VINCO\VINCO-FILES.txt'; Put $list ((Text $list) + "$(Sum (Join-Path $large 'mods\VINCO\VINCO_Clothing.tsv'))  VINCO/VINCO_Clothing.tsv`r`n")
        $m = New-Mods 'killed-first'
        Check (Cut-Off $large $m) 'killed during the first installation'
        $half = @(Get-ChildItem $m -File -Recurse | Where-Object { $_.FullName -notmatch 'VINCO-backups' } | ForEach-Object { $_.FullName.Substring($m.Length + 1) } | Where-Object { (Sum (Join-Path $m $_)) -ne (Sum (Join-Path $large "mods\$_")) })
        Check ($half.Count -eq 0 -and -not (Test-Path (Join-Path $m 'VINCOHook.dll'))) "killed during the first installation: no half file has the name of a whole one, and the hook is not there yet ($half)"
        $copy = New-Mods 'killed-first-back'; Copy-Item (Join-Path $m '*') $copy -Recurse
        $r = Install $one $m
        Check ($r.Code -eq 0 -and $r.Out -match 'was interrupted' -and $r.Out -notmatch 'Backup of VINCO') "killed during the first installation, once more: $($r.Out)"
        Test-Installed $m $one 'killed during the first installation, once more'
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 1 -and $r.Out -match 'no backup' -and (Text (Join-Path $m 'VINCO\VINCO.asi')) -eq 'menu 1.0.0') "killed during the first installation: half of it is nothing to go back to: $($r.Out)"
        $r = Install $one $copy @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and $r.Out -match 'taken out again' -and (Tree $copy) -eq '') "killed during the first installation, back: $($r.Out) $(Tree $copy)"
        foreach ($d in $large, (Split-Path $m), (Split-Path $copy)) { Remove-Item $d -Recurse }

        # ---- a download that is not whole
        foreach ($case in 'missing', 'changed', 'page', 'nolist', 'noversion', 'nomods') {
            $bad = New-Release '1.0.2'; $m = New-Old "bad-$case" '0.10.0'; $before = Tree $m ''
            switch ($case) {
                'missing' { Remove-Item (Join-Path $bad 'mods\VINCOHook.dll') }
                'changed' { Put (Join-Path $bad 'mods\VINCO\lang\de.txt') 'half' }
                'page' { Remove-Item (Join-Path $bad 'mods\VINCO\thumbs\vehicle_1.webp') }
                'nolist' { Remove-Item (Join-Path $bad 'mods\VINCO\VINCO-FILES.txt') }
                'noversion' { Remove-Item (Join-Path $bad 'mods\VINCO\VINCO-VERSION.txt') }
                'nomods' { Remove-Item (Join-Path $bad 'mods') -Recurse }
            }
            $r = Install $bad $m
            Check ($r.Code -eq 1 -and $r.Out -match 'Unzip' -and (Tree $m '') -eq $before) "download ${case}: $($r.Out)"
        }
        # ---- a list somebody changed must not reach files of the player or other folders
        $m = New-Mods 'evil'; [void](Install $one $m)
        $aim = Join-Path (Split-Path $m) 'saves.txt'; Put $aim 'save'; Put (Join-Path $m 'VINCO\VINCO_Settings.ini') 'mine'; Put (Join-Path $m 'Other.asi') 'other'; Put (Join-Path $m 'scripts\taxi\store.json') 'fares'
        $players = 'VINCO\VINCO_Launch.png', 'VINCO\VINCO_Launch.jpg', 'VINCO\VINCO_Cars.txt', 'VINCO\VINCO_Catalog.tsv', 'VINCO\VINCO_Mods.json', 'scripts\taxi\store.before-reset.json', 'scripts\taxi\store.before-test.json', 'scripts\taxi\store.json.bad',
            'VINCO\VINCO_TestReports.txt', 'VINCO\VINCO_Faults.txt', 'VINCO\sent-reports\sent-2026-12-25_18-02-11.txt', 'VINCO\reports-to-send\report-2026-12-25_18-02-11.txt'  # the yes to the test reports and the player's copies of them
        # ... and everything else the menu writes beside itself while somebody plays: the mods' data of each save, the own radio, the profiles, the account book
        $players += 'VINCO\reports-preview\would-send-2026-12-25_18-02-11.txt', 'VINCO\save-states\states.txt', 'VINCO\keep-round\whole.txt', 'VINCO\keep-round.txt', 'VINCO\keep-round-owed.txt', 'VINCO\account-book.txt',
            'VINCO\VINCO_ModProfileBefore.json', 'VINCO\VINCO_ModProfiles\mine.json', 'VINCO\VINCO_PartsRefused.tsv', 'VINCO\VINCO_RadioFile.txt', 'VINCO\VINCO_RadioFile-test.txt', 'VINCO\VINCO_RadioVolume.txt',
            'VINCO\VINCO_TestRounds.txt', 'VINCO\radio\song.mp3', 'VINCO\radio-test\tone.wav'
        foreach ($f in $players) { Put (Join-Path $m $f) "mine: $f" }
        Put (Join-Path $m 'VINCO\VINCO-FILES.txt') ((Text (Join-Path $m 'VINCO\VINCO-FILES.txt')) + ((@('../saves.txt', 'VINCO/../../saves.txt', $aim, 'VINCO/VINCO_Settings.ini', 'Other.asi', 'scripts/taxi/store.json') + ($players -replace '\\', '/') | ForEach-Object { "$zero  $_" }) -join "`r`n"))
        $r = Install $two $m
        Check ($r.Code -eq 0 -and (Text $aim) -eq 'save' -and (Text (Join-Path $m 'VINCO\VINCO_Settings.ini')) -eq 'mine' -and (Text (Join-Path $m 'Other.asi')) -eq 'other' -and (Text (Join-Path $m 'scripts\taxi\store.json')) -eq 'fares') "a changed list: $($r.Out)"
        foreach ($f in $players) { Check ((Text (Join-Path $m $f)) -eq "mine: $f") "a changed list: $f stays" }
        # ---- a self-made 1.x without a list
        Remove-Item (Join-Path $m 'VINCO\VINCO-FILES.txt'); Remove-Item (Join-Path $m 'VINCO\VINCO-VERSION.txt')
        Start-Sleep -Milliseconds 1100
        $r = Install $one $m
        Check ($r.Code -eq 0 -and $r.Out -match 'Backup of VINCO 1\.x') "1.x without a list: $($r.Out)"
        Test-Installed $m $one '1.x without a list'
        # ---- pictures behind a link are not ours to move
        $m = New-Mods 'link'; [void](Install $one $m)
        $far = Join-Path $Work 'pictures'; Move-Item (Join-Path $m 'VINCO\thumbs') $far
        [void](New-Item -ItemType Junction -Path (Join-Path $m 'VINCO\thumbs') -Value $far)
        $before = Tree $far
        $r = Install $two $m
        Check ($r.Code -eq 0 -and (Tree $far) -eq $before) "pictures behind a link stay: $($r.Out)"
        $r = Install $two $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Tree $far) -eq $before) "pictures behind a link stay, back: $($r.Out)"
        [IO.Directory]::Delete((Join-Path $m 'VINCO\thumbs'))

        $m = New-Old 'link-old' '0.10.0'; Move-Item (Join-Path $m 'thumbs') "$far-old"  # one library for two layers
        [void](New-Item -ItemType Junction -Path (Join-Path $m 'thumbs') -Value "$far-old"); $before = Tree "$far-old"
        $r = Install $one $m; Check ($r.Code -eq 0 -and -not (Test-Path (Join-Path $m 'thumbs'))) "old pictures behind a link: $($r.Out)"
        $r = Install $one $m @('-Rollback', '-SkipProgramCheck')
        Check ($r.Code -eq 0 -and (Test-Path (Join-Path $m 'thumbs\vehicle_0.webp')) -and (Tree "$far-old") -eq $before) "old pictures behind a link, back: the link is there again: $($r.Out)"
        [IO.Directory]::Delete((Join-Path $m 'thumbs'))

        # ---- how the folder is given
        $r = Install $one (Join-Path $Work 'is-not-there'); Check ($r.Code -eq 1 -and $r.Out -match 'does not exist') "no such folder: $($r.Out)"
        $r = Install $one (Join-Path $one 'mods'); Check ($r.Code -eq 1 -and $r.Out -match 'download itself') "the download itself: $($r.Out)"
        $m = New-Mods 'a layer [1] & more'
        Put (Join-Path (Split-Path $m) 'vodka.exe') 'layer'
        $r = Install $one (Split-Path $m); Check ($r.Code -eq 1 -and $r.Out -match 'folder of the layer') "the folder of the layer: $($r.Out)"
        # The line as somebody types it in cmd.exe: "...\mods\" -SkipProgramCheck arrives as one damaged word, and the installer says so. The line is
        # handed over as it is, because the shells put it together differently: Windows PowerShell leaves the backslash alone, PowerShell 7 doubles it
        # (then the folder arrives whole, and the installer installs: the next check).
        $r = Run-Line "-NoProfile -ExecutionPolicy Bypass -File `"$(Join-Path $one 'install-vinco.ps1')`" -Mods `"$m\`" -SkipProgramCheck"
        Check ($r.Code -eq 1 -and $r.Out -match 'without a backslash') "a backslash before the quote, more behind it: $($r.Out)"
        $r = Run (Join-Path $one 'install-vinco.ps1') @('-SkipProgramCheck', '-Mods', "$m\"); Check ($r.Code -eq 0) "brackets, blanks and a backslash at the end: $($r.Out)"
        Test-Installed $m $one 'brackets and blanks'
        $m = New-Old "$([char]0xDC)bung $([char]0x5C71)" '0.10.0'  # letters that are not ASCII
        $r = Install $one $m; Check ($r.Code -eq 0) "letters of other languages: $($r.Out)"
        Test-Installed $m $one 'letters of other languages'
    }

    if ($Only -in '', 'release') {
        # ==== the release, made from a build and installed =============================================================
        $py = $null
        foreach ($c in @('py', '-3'), @('python')) { try { $v = & $c[0] @($c[1..9]) --version 2>$null; if ($v -match 'Python 3') { $py = $c; break } } catch { } }
        if (-not $py) { Write-Output 'left out: make_release.py and export_public_repo.py (no Python 3)' }
        else {
            function Python([string[]]$with) {
                $ErrorActionPreference = 'Continue'
                $out = & $py[0] @($py[1..9]) -I @with 2>&1 | ForEach-Object { "$_" }
                return [pscustomobject]@{ Code = $LASTEXITCODE; Out = ($out -join "`n") }
            }
            $repo = Join-Path $Work 'repo'
            foreach ($f in 'tools\make_release.py', 'tools\own_mods.py', 'tools\file_check.py', 'tools\mods_pack.py', 'tools\sign_mods.py', 'tools\install-vinco.ps1', 'tests\old_names_test.py') { Put (Join-Path $repo $f) (Text (Join-Path $Root $f)) }
            foreach ($f in 'LICENSE.md', 'LICENSE-EXPLAINED.md', 'NOTICE.md', 'CREDITS.md', 'docs\lua-api.md') { Put (Join-Path $repo $f) "text of $f" }
            Put (Join-Path $repo 'docs\FEATURES.md') 'Rows listed: 533. Stable: 1. Lab: 2.'
            $bin = Join-Path $repo 'package\bin'
            foreach ($f in 'VINCOHook.dll', 'VINCO\VINCO.asi', 'VINCO\VincoStudio.dll', 'VINCO\VINCO_BaseCatalog.tsv', 'VINCO\VINCO_ModelNames.tsv', 'VINCO\VINCO_Thumbs.tsv', 'VINCO\VINCO_Logo.png', 'VINCO\VINCO_Speedo.png', 'VINCO\lang\de.txt',
                'VINCO\lang\es.txt', 'VINCO\mapnames\10-leonida.tsv', 'VINCO\foreign\ViceHook.dll', 'VINCO\thumbs\vehicle_0.webp', 'VINCO\thumbs\ped_0.webp', 'scripts\better-life\main.lua', 'scripts\better-life\parts\needs\main.lua', 'scripts\taxi\main.lua') { Put (Join-Path $bin $f) "built: $f" }
            Put (Join-Path $bin 'scripts\taxi\manifest.ini') "id = taxi`nname = Taxi fares`n"; Put (Join-Path $bin 'scripts\taxi\store.json') 'somebody played with the package'
            foreach ($f in 'store.json.bad', 'store.before-reset.json', 'store.before-test.json') { Put (Join-Path $bin "scripts\taxi\$f") 'somebody played with the package' }
            Put (Join-Path $repo 'tests-in-game\README.md') 'the guide for testers'
            foreach ($f in 'taxi\test.lua', 'better-life\parts\home\rooms_test.lua', 'probe\test.lua') { Put (Join-Path $repo "mods-builtin\scripts\$f") 'a test' }
            $out = Join-Path $Work 'out'
            $make = @((Join-Path $repo 'tools\make_release.py'), '--version', '1.0.0', '--tests', '77', '--no-gate', '--no-test-version', 'this is a test of the packer', '--out')
            $r = Python ($make + $out)
            Check ($r.Code -eq 0) "make_release: $($r.Out)"
            Add-Type -AssemblyName System.IO.Compression.FileSystem
            $dir = Join-Path $Work 'unzipped'
            [IO.Compression.ZipFile]::ExtractToDirectory((Join-Path $out 'VINCO-1.0.0-win64.zip'), $dir)
            $names = @(Get-ChildItem $dir -File -Recurse | ForEach-Object { $_.FullName.Substring($dir.Length + 1) })
            foreach ($f in 'INSTALL.txt', 'install-vinco.ps1', 'LICENSE.md', 'LICENSE-EXPLAINED.md', 'NOTICE.md', 'CREDITS.md', 'mods\VINCO\LICENSE.md', 'mods\VINCO\LICENSE-EXPLAINED.md', 'mods\VINCO\NOTICE.md', 'mods\VINCO\CREDITS.md',
                'mods\VINCOHook.dll', 'mods\VINCO\VINCO.asi', 'mods\VINCO\VincoStudio.dll', 'mods\VINCO\VINCO-VERSION.txt', 'mods\VINCO\VINCO-FILES.txt', 'mods\VINCO\lua-api.md', 'mods\scripts\taxi\main.lua') { Check ($names -contains $f) "zip: $f" }
            Check (@(Get-ChildItem (Join-Path $dir 'mods') | ForEach-Object { $_.Name }) -join ' ' -eq 'scripts VINCO VINCOHook.dll') 'zip: one file, the folder VINCO and scripts'
            Check (-not ($names -like '*store.*')) 'zip: nothing a mod has saved'
            $list = Text (Join-Path $dir 'mods\VINCO\VINCO-FILES.txt')
            Check ($list -match '\(2 picture pages\)' -and $list -notmatch 'thumbs/\w+\.webp' -and $list.Contains("$(Sum (Join-Path $dir 'mods\VINCOHook.dll'))  VINCOHook.dll")) 'zip: the list of files'
            $install = Text (Join-Path $dir 'INSTALL.txt')
            Check ($install.Contains('Delete VINCOHook.dll and the folder VINCO from the mods folder.') -and $install.Contains('the 2 mods of VINCO') -and $install.Contains('better-life, taxi.') -and $install.Contains('LICENSE.md')) "INSTALL.txt: $install"
            $sums = Text (Join-Path $out 'SHA256SUMS.txt')
            Check ($sums.Contains("$(Sum (Join-Path $out 'VINCO-1.0.0-win64.zip'))  VINCO-1.0.0-win64.zip")) 'SHA256SUMS.txt: the zip'
            $pack = [IO.Compression.ZipFile]::OpenRead((Join-Path $out 'VINCO-1.0.0-mod-tests.zip'))
            $inside = @($pack.Entries | ForEach-Object { $_.FullName } | Sort-Object); $pack.Dispose()
            Check (($inside -join ' ') -eq (@('CREDITS.md', 'LICENSE-EXPLAINED.md', 'LICENSE.md', 'NOTICE.md', 'TESTS-IN-GAME.md', 'mods/scripts/better-life/parts/home/rooms_test.lua', 'mods/scripts/taxi/test.lua' | Sort-Object) -join ' ')) "the tests of the mods, without the Game probe: $inside"
            Check ($sums.Contains("$(Sum (Join-Path $out 'VINCO-1.0.0-mod-tests.zip'))  VINCO-1.0.0-mod-tests.zip")) 'SHA256SUMS.txt: the tests of the mods'
            # the mods alone, for a menu that is installed already (more: tests/mods_only_test.py)
            $pack = [IO.Compression.ZipFile]::OpenRead((Join-Path $out 'VINCO-1.0.0-mods-only.zip'))
            $inside = @($pack.Entries | ForEach-Object { $_.FullName } | Sort-Object); $pack.Dispose()
            Check (($inside -join ' ') -eq (@('CREDITS.md', 'LICENSE-EXPLAINED.md', 'LICENSE.md', 'NOTICE.md', 'READ-ME-MODS-ONLY.txt', 'install-vinco.ps1', 'mods/VINCO/VINCO-MODS.txt', 'mods/scripts/better-life/main.lua',
                'mods/scripts/better-life/parts/needs/main.lua', 'mods/scripts/taxi/main.lua', 'mods/scripts/taxi/manifest.ini' | Sort-Object) -join ' ')) "only the mods: $inside"
            Check ($sums.Contains("$(Sum (Join-Path $out 'VINCO-1.0.0-mods-only.zip'))  VINCO-1.0.0-mods-only.zip")) 'SHA256SUMS.txt: only the mods'
            Check ($names -contains 'mods\VINCO\VINCO-MODS.txt' -and $list.Contains("$(Sum (Join-Path $dir 'mods\VINCO\VINCO-MODS.txt'))  VINCO/VINCO-MODS.txt")) 'zip: the list of the mods, and the list of files names it'
            # the engine for plugins made for other loaders is a download of its own
            Check (-not ($names -like '*foreign*') -and -not $list.Contains('foreign/')) 'zip: without the part for other loaders'
            $pack = [IO.Compression.ZipFile]::OpenRead((Join-Path $out 'VINCO-1.0.0-other-loaders.zip'))
            $inside = @($pack.Entries | ForEach-Object { $_.FullName } | Sort-Object); $pack.Dispose()
            Check (($inside -join ' ') -eq (@('CREDITS.md', 'LICENSE-EXPLAINED.md', 'LICENSE.md', 'NOTICE.md', 'READ-ME-OTHER-LOADERS.txt', 'mods/VINCO/foreign/ViceHook.dll' | Sort-Object) -join ' ')) "the part for other loaders: $inside"
            Check ($sums.Contains("$(Sum (Join-Path $out 'VINCO-1.0.0-other-loaders.zip'))  VINCO-1.0.0-other-loaders.zip")) 'SHA256SUMS.txt: the part for other loaders'
            foreach ($f in $names) { Check ($sums.Contains("$(Sum (Join-Path $dir $f))  $($f.Replace('\', '/'))")) "SHA256SUMS.txt: $f" }
            $notes = Text (Join-Path $out 'RELEASE-NOTES.md')
            Check ($notes.Contains('Taxi fares') -and $notes.Contains('533 menu rows') -and $notes.Contains('/blob/main/LICENSE.md') -and $notes -notmatch 'LICENSE-Kerosene|\{\w+\}') 'RELEASE-NOTES.md'
            $m = New-Old 'whole-way' '0.10.0'; $before = Tree $m
            $r = Install $dir $m; Check ($r.Code -eq 0) "the made release installs: $($r.Out)"
            Test-Installed $m $dir 'the made release'
            $r = Install $dir $m @('-Rollback', '-SkipProgramCheck')
            Check ($r.Code -eq 0 -and (Tree $m) -eq $before) "the made release, back: $($r.Out) $(Differences $before (Tree $m))"
            $m = New-Mods 'other-loaders'; $part = Join-Path $m 'VINCO\foreign\ViceHook.dll'
            [void](Install $dir $m); Put $part 'the extra download'
            $r = Install $dir $m
            Check ($r.Code -eq 0 -and (Text $part) -eq 'the extra download') "an update leaves the extra download where it is, and it is no other hook: $($r.Out)"
            # a page of its own for the release
            Put (Join-Path $repo 'docs\releases\1.0.0.md') "# VINCO 1.0.0`n`nThe text.`n"
            $r = Python ($make + (Join-Path $Work 'out-no-notice'))
            Check ($r.Code -ne 0 -and $r.Out -match 'does not end with the notice') "release page without the notice about the licence: $($r.Out)"
            $part = Join-Path $bin 'VINCO\foreign\ViceHook.dll'; $engine = Text $part; Remove-Item $part
            $r = Python ($make + (Join-Path $Work 'out-no-part')); Check ($r.Code -ne 0 -and $r.Out -match 'no-other-loaders') "the part for other loaders is missing: $($r.Out)"
            Put $part $engine
            $page = Text (Join-Path $Root 'docs\releases\1.0.0.md')  # the notice in the words of the real page
            Put (Join-Path $repo 'docs\releases\1.0.0.md') "# VINCO 1.0.0`n`nThe text.`n`n$($page.Substring($page.LastIndexOf('> [!IMPORTANT]')))"
            $r = Python ($make + (Join-Path $Work 'out2')); $notes = Text (Join-Path $Work 'out2\RELEASE-NOTES.md')
            Check ($r.Code -eq 0 -and $notes.StartsWith('# VINCO 1.0.0') -and $notes.Contains('all 77 test programs') -and $notes.TrimEnd().EndsWith('LICENSE-EXPLAINED.md)')) "release page: $($r.Out)"
            # what it refuses
            foreach ($case in @(('scripts\taxi\main.lua', 'reads ViceMenu_Settings.ini', 'before 1\.0\.0'), ('VINCO\ViceHook_Workshop.tsv', 'x', 'before 1\.0\.0'), ('VINCO.asi', 'an old build', 'Rests of an older build'),
                ('VINCO\VINCO_Settings.ini', 'mine', 'belongs to a player'), ('VINCO\logs\a.log', 'mine', 'belongs to a player'), ('VINCO\VINCO_Cars.txt', 'mine', 'belongs to a player'), ('VINCO\VINCO_Launch.png', 'mine', 'belongs to a player'), ('VINCO\VINCO_Launch.jpg', 'mine', 'belongs to a player'), ('VINCO\VINCO_Backups\a.txt', 'mine', 'belongs to a player'), ('VINCO\content\harbour\package.ini', 'mine', 'belongs to a player'), ('VINCO\VINCO_TestReports.txt', 'mine', 'belongs to a player'), ('VINCO\VINCO_Faults.txt', 'mine', 'belongs to a player'), ('VINCO\sent-reports\sent-2026-12-25_18-02-11.txt', 'mine', 'belongs to a player'), ('VINCO\reports-to-send\report-2026-12-25_18-02-11.txt', 'mine', 'belongs to a player'),
                ('VINCO\reports-preview\would-send-2026-12-25_18-02-11.txt', 'mine', 'belongs to a player'), ('VINCO\save-states\states.txt', 'mine', 'belongs to a player'), ('VINCO\keep-round\whole.txt', 'mine', 'belongs to a player'),
                ('VINCO\keep-round.txt', 'mine', 'belongs to a player'), ('VINCO\keep-round-owed.txt', 'mine', 'belongs to a player'), ('VINCO\account-book.txt', 'mine', 'belongs to a player'), ('VINCO\VINCO_ModProfileBefore.json', 'mine', 'belongs to a player'),
                ('VINCO\VINCO_ModProfiles\mine.json', 'mine', 'belongs to a player'), ('VINCO\VINCO_PartsRefused.tsv', 'mine', 'belongs to a player'), ('VINCO\VINCO_RadioFile.txt', 'mine', 'belongs to a player'), ('VINCO\VINCO_RadioFile-test.txt', 'mine', 'belongs to a player'),
                ('VINCO\VINCO_RadioVolume.txt', 'mine', 'belongs to a player'), ('VINCO\VINCO_TestRounds.txt', 'mine', 'belongs to a player'), ('VINCO\radio\song.mp3', 'mine', 'belongs to a player'), ('VINCO\radio-test\tone.wav', 'mine', 'belongs to a player'))) {
                $at = Join-Path $bin $case[0]; $was = if (Test-Path $at) { Text $at } else { $null }
                Put $at $case[1]
                $r = Python ($make + (Join-Path $Work 'out3'))
                Check ($r.Code -ne 0 -and $r.Out -match $case[2] -and -not (Test-Path (Join-Path $Work 'out3\VINCO-1.0.0-win64.zip'))) "refused, $($case[0]): $($r.Out)"
                if ($null -eq $was) { Remove-Item $at } else { Put $at $was }
            }
            foreach ($case in @(('scripts\taxi\test.lua', 'a test', 'tests of the mods'), ('scripts\probe\rounds.txt', 'questions', 'tests of the mods'), ('VINCO\VINCO.asi', 'with VINCO-TEST-VERSION in it', 'is the test version'))) {
                $at = Join-Path $bin $case[0]; $was = if (Test-Path $at) { Text $at } else { $null }
                Put $at $case[1]; $r = Python ($make + (Join-Path $Work 'out3'))
                Check ($r.Code -ne 0 -and $r.Out -match $case[2] -and -not (Test-Path (Join-Path $Work 'out3\VINCO-1.0.0-win64.zip'))) "refused, for testers only, $($case[0]): $($r.Out)"
                if ($null -eq $was) { Remove-Item $at } else { Put $at $was }
            }
            $r = Python (@($make | Where-Object { $_ -notin '--no-test-version', 'this is a test of the packer' }) + (Join-Path $Work 'out3'))
            Check ($r.Code -ne 0 -and $r.Out -match 'build-test-version' -and -not (Test-Path (Join-Path $Work 'out3\VINCO-1.0.0-win64.zip'))) "refused, no test version and no reason: $($r.Out)"
            Rename-Item (Join-Path $repo 'CREDITS.md') 'c'; $r = Python ($make + (Join-Path $Work 'out3')); Rename-Item (Join-Path $repo 'c') 'CREDITS.md'
            Check ($r.Code -ne 0 -and $r.Out -match 'CREDITS\.md') "refused, no credits page: $($r.Out)"
            Rename-Item (Join-Path $bin 'VINCOHook.dll') 'x'; $r = Python ($make + (Join-Path $Work 'out3')); Rename-Item (Join-Path $bin 'x') 'VINCOHook.dll'
            Check ($r.Code -ne 0 -and $r.Out -match 'VINCOHook\.dll') "refused, no hook: $($r.Out)"
            $r = Python ($make + (Join-Path $repo 'out')); Check ($r.Code -ne 0 -and $r.Out -match 'outside') "refused, into the repository: $($r.Out)"
            Check (((Text (Join-Path $Root 'tools\make_release.py')) -replace '\s+', ' ') -match 'OLD_MODS = \[([^\]]+)\]') 'the old single mods in make_release.py'
            $a = @($Matches[1] -split ',' | ForEach-Object { $_.Trim(' ', '"') }) -join ' '
            Check (((Text (Join-Path $Root 'tools\install-vinco.ps1')) -replace '\s+', ' ') -match "RetiredMods = ((?:'[\w-]+',? ?)+)") 'and in install-vinco.ps1'
            Check ($a -eq (@($Matches[1] -split ',' | ForEach-Object { $_.Trim(' ', "'") }) -join ' ')) 'both list the same old single mods'

            # ---- the public copy (the script is not in the public repository itself)
            if (Test-Path (Join-Path $Root 'tools\export_public_repo.py')) {
                $export = Join-Path $repo 'tools\export_public_repo.py'
                Put $export (Text (Join-Path $Root 'tools\export_public_repo.py')); Put (Join-Path $repo 'tools\release_gate.py') (Text (Join-Path $Root 'tools\release_gate.py'))
                Put (Join-Path $repo 'data\natives-1794606036.json') '{}'
                foreach ($f in 'hook\entry.cpp', 'hook\a.cpp.before-x', 'src\core.cpp', 'third_party\LICENSE-X.txt', 'docs\SOURCES.md', 'docs\images\vehicle-hangar-concept.png', 'docs\images\hud.webp', 'docs\NOTIZEN.md', 'data\README.md', 'data\names\weapons.tsv', 'data\reference\nothgm\vehicles.tsv', 'data\reference\nothgm\game_data.tsv', 'VINCO_BaseCatalog.tsv', 'licences.tsv') { Put (Join-Path $repo $f) "x" }
                # three sums of files in the repository, two of somebody else's originals
                Put (Join-Path $repo 'NOTICE.md') ('`data/natives-1794606036.json` is the list of X and included unchanged (commit `12`; no page). Its SHA-256:' + "`n" + '`' + $zero + "```n`n" +
                    '| `hook/entry.cpp`, SHA-256 `' + $zero + "`` | X | nothing |`n" + '| `VINCO_BaseCatalog.tsv` | included unchanged, SHA-256 `' + $zero + "`` |`n" +
                    '| `licences.tsv` | made from a list, SHA-256 `' + $zero + "`` |`n`nThe archive is checked by its SHA-256 ``" + $zero + '`.')
                $public = Join-Path $Work 'public'
                $r = Python @($export, '--dst', $public); Check ($r.Code -ne 0 -and $r.Out -match 'natives-1794606036\.json is' -and $r.Out -match 'entry\.cpp is' -and $r.Out -match 'BaseCatalog\.tsv is' -and $r.Out -notmatch 'licences\.tsv is' -and -not (Test-Path $public)) "export: a wrong printed checksum stops it: $($r.Out)"
                $r = Python @($export, '--check-sums'); Check ($r.Code -eq 1) "export: --check-sums: $($r.Out)"
                $r = Python @($export, '--fix-sums'); Check ($r.Code -eq 0 -and (Text (Join-Path $repo 'NOTICE.md')).Contains((Sum (Join-Path $repo 'data\natives-1794606036.json'))) -and ([regex]::Matches((Text (Join-Path $repo 'NOTICE.md')), $zero)).Count -eq 2) "export: --fix-sums: $($r.Out)"
                $r = Python @($export, '--check-sums'); Check ($r.Code -eq 0 -and $r.Out -match '3 printed checksums, all right') "export: --check-sums after it: $($r.Out)"
                $r = Python @($export, '--dst', $public); Check ($r.Code -eq 0) "export: $($r.Out)"
                foreach ($f in 'LICENSE.md', 'CREDITS.md', 'licences.tsv', 'hook\entry.cpp', 'docs\images\hud.webp', 'VINCO_BaseCatalog.tsv', 'LIBRARY-SHA256SUMS.txt', 'data\names\weapons.tsv', 'data\README.md', 'data\reference\nothgm\vehicles.tsv', 'tests\old_names_test.py') { Check (Test-Path (Join-Path $public $f)) "export: $f is published" }
                foreach ($f in 'src', 'third_party', 'docs\SOURCES.md', 'docs\NOTIZEN.md', 'data\reference\nothgm\game_data.tsv', 'docs\images\vehicle-hangar-concept.png', 'hook\a.cpp.before-x', 'tools\export_public_repo.py', 'package') { Check (-not (Test-Path (Join-Path $public $f))) "export: $f is not" }
                $strange = Join-Path $Work 'somebody'; Put (Join-Path $strange 'letter.txt') 'x'
                $r = Python @($export, '--dst', $strange); Check ($r.Code -ne 0 -and (Test-Path (Join-Path $strange 'letter.txt'))) "export: a folder that is no repository is not emptied: $($r.Out)"
                [void][IO.Directory]::CreateDirectory((Join-Path $public '.git'))
                Put (Join-Path $repo 'docs\USING.md') ('C:' + '\Users\' + 'Somebody\x'); $r = Python @($export, '--dst', $public); Check ($r.Code -eq 1 -and $r.Out -match 'PRIVATE DATA') "export: private data: $($r.Out)"
            }
        }

        # ==== the build scripts, as far as they go without a build =====================================================
        foreach ($s in 'install-vinco', 'setup-and-build', 'build-windows') {
            $faults = $null; [void][Management.Automation.Language.Parser]::ParseFile((Join-Path $Root "tools\$s.ps1"), [ref]$null, [ref]$faults)
            Check (-not $faults) "$s.ps1 can be read: $faults"
        }
        $setup = Text (Join-Path $Root 'tools\setup-and-build.ps1')
        $tree = [Management.Automation.Language.Parser]::ParseInput($setup, [ref]$null, [ref]$null)
        $own = @($tree.FindAll({ $args[0] -is [Management.Automation.Language.FunctionDefinitionAst] }, $true) | ForEach-Object { $_.Name })
        $called = @($tree.FindAll({ $args[0] -is [Management.Automation.Language.CommandAst] }, $true) | ForEach-Object { $_.GetCommandName() } | Where-Object { $_ } | Sort-Object -Unique)
        $unknown = @($called | Where-Object { $own -notcontains $_ -and $_ -notin 'winget', 'git', 'py', 'python' -and -not (Get-Command $_ -ErrorAction SilentlyContinue) })
        Check (-not $unknown) "setup-and-build.ps1 calls only what there is ($unknown)"
        # the five small functions: marks, problems, log in UTF-8, a log that cannot be written is said once
        $part = @($tree.FindAll({ $args[0] -is [Management.Automation.Language.FunctionDefinitionAst] -and $args[0].Name -like 'Write-*' }, $true) | ForEach-Object { $_.Extent.Text }) -join "`n"
        $probe = Join-Path $Work 'lines.ps1'; $log = Join-Path $Work 'lines.log'
        Put $probe ("param(`$LogFile)`n`$ErrorActionPreference = 'Stop'`n`$script:LogWorks = `$true`n`$script:Problems = New-Object System.Collections.Generic.List[string]`n$part`n" +
            "Write-Head 'a title'; Write-Good 'fine'; Write-Hint 'look'; Write-Fault ('broken ' + [char]0xD8); Write-Line 'plain' 'Cyan'; Write-Line `"problems: `$(`$script:Problems.Count)`"")
        $r = Run $probe @($log)
        Check ($r.Code -eq 0 -and $r.Out -match '  ok    fine' -and $r.Out -match '  note  look' -and $r.Out -match '  FAIL  broken' -and $r.Out -match 'problems: 1') "lines: $($r.Out)"
        Check ((Text $log) -match "(?m)^\d\d:\d\d:\d\d    FAIL  broken $([char]0xD8)" ) "lines: the log $(Text $log)"
        $r = Run $probe @((Join-Path $Work 'no-such-folder\x.log'))
        Check ($r.Code -eq 0 -and ([regex]::Matches($r.Out, 'cannot be written')).Count -eq 1 -and $r.Out -match 'problems: 1') "lines without a log: said once, goes on: $($r.Out)"
        # a program that only warns does not stop the build script; one that fails does, with its code
        $builder = [Management.Automation.Language.Parser]::ParseFile((Join-Path $Root 'tools\build-windows.ps1'), [ref]$null, [ref]$null)
        $part = @($builder.FindAll({ $args[0] -is [Management.Automation.Language.FunctionDefinitionAst] }, $true) | ForEach-Object { $_.Extent.Text }) -join "`n"
        Put $probe ("`$ErrorActionPreference = 'Stop'`n`$script:LogWritable = `$true; `$script:Utf8NoBom = New-Object System.Text.UTF8Encoding(`$false); `$script:LogPath = '$log'; `$script:FailureExitCode = 1`n$part`n" +
            "try { Invoke-LoggedCommand 'cmd.exe' @('/c', 'echo a warning 1>&2 & echo done') 'warns'; 'went on'; Invoke-LoggedCommand 'cmd.exe' @('/c', 'exit 7') 'fails' } catch { `"stopped `$script:FailureExitCode`" }")
        $r = Run $probe @()
        Check ($r.Out -match 'a warning' -and $r.Out -match 'went on' -and $r.Out -match 'stopped 7') "build script: $($r.Out)"
        # the whole script with a cmake and a ctest that only answer: what is said about the 3D module decides whether the build goes on
        $repo = Join-Path $Work 'answers'; $path = $env:PATH; $env:PATH = "$repo\bin;$path"
        Put (Join-Path $repo 'tools\build-windows.ps1') (Text (Join-Path $Root 'tools\build-windows.ps1')); Put (Join-Path $repo 'studio\CMakeLists.txt') 'x'
        Put (Join-Path $repo 'bin\cmake.cmd') "@echo off`r`nif not `"%~2`"==`"studio`" exit /b 0`r`ntype `"%~dp0answer.txt`" 1>&2`r`nexit /b 1`r`n"; Put (Join-Path $repo 'bin\ctest.cmd') "@exit /b 0`r`n"
        try {
            Put (Join-Path $repo 'bin\answer.txt') "CMake Error at CMakeLists.txt:16 (message):`r`n  missing on this PC: wincodec.h, a part of the Windows SDK`r`n"
            $r = Run (Join-Path $repo 'tools\build-windows.ps1') @()
            Check ($r.Code -eq 0 -and $r.Out -match 'cannot be built on this PC: wincodec\.h' -and $r.Out -match '3D module: left out') "3D module, a part of the PC is missing: goes on: $($r.Out)"
            Put (Join-Path $repo 'bin\answer.txt') "CMake Error at CMakeLists.txt:14 (add_library):`r`n  Cannot find source file:`r`n`r`n    src/renamed_away.cpp`r`n"
            $r = Run (Join-Path $repo 'tools\build-windows.ps1') @()
            Check ($r.Code -ne 0 -and $r.Out -match 'Step failed: 3D module: CMake configure' -and $r.Out -notmatch 'SUCCESS') "3D module, a mistake in its CMakeLists.txt: stops: $($r.Out)"
        } finally { $env:PATH = $path }
        Check ((Text (Join-Path $Root 'studio\CMakeLists.txt')) -match 'FATAL_ERROR "missing on this PC: ') 'the project of the 3D module says what is missing in the words the script looks for'
        Check ((Text (Join-Path $Root '.github\workflows\build.yml')) -match 'VincoStudio\.dll') 'the workflow asks for VincoStudio.dll in the package'
        Check ((Text (Join-Path $Root 'tools\build-windows.ps1')) -notmatch 'reloadtest|testplugin') 'build-windows.ps1 does not run the plugin test a second time'
        Check ((Text (Join-Path $Root '.github\workflows\build.yml')) -notmatch '(?m)^\s*-?\s*uses:(?!.*@[0-9a-f]{40})') 'the workflow uses no action that is named by a tag'

        # the picture and name library is a part of the repository: no line of .gitignore may take it out
        $ignored = @([IO.File]::ReadAllLines((Join-Path $Root '.gitignore')) | Where-Object { $_ -and $_ -notmatch '^[#!]' } | ForEach-Object { $_.Trim('/') })
        $kept = @([IO.File]::ReadAllLines((Join-Path $Root '.gitignore')) | Where-Object { $_ -like '!/*' } | ForEach-Object { $_.Substring(2) })  # taken back in by a line of its own
        foreach ($f in 'VINCO_BaseCatalog.tsv', 'VINCO_ModelNames.tsv', 'VINCO_Thumbs.tsv', 'VINCO_Clothing.tsv', 'VINCO_Workshop.tsv', 'thumbs') { Check ($kept -contains $f -or -not ($ignored | Where-Object { $f -like $_ })) ".gitignore leaves $f in the repository" }

        # ==== the build scripts, the whole way with a tiny project =====================================================
        if ($Build) {
            $repo = Join-Path $Work 'a small repo'
            foreach ($f in 'tools\build-windows.ps1', 'tools\setup-and-build.ps1', 'tools\install-vinco.ps1') { Put (Join-Path $repo $f) (Text (Join-Path $Root $f)) }
            foreach ($f in 'LICENSE.md', 'LICENSE-EXPLAINED.md', 'NOTICE.md', 'CREDITS.md', 'cmake\x.cmake', 'sdk\vinco\hook.h', 'lang\de.txt', 'mapnames\10-leonida.tsv', 'assets\brand\VINCO_Logo.png', 'thumbs\vehicle_0.webp', 'VINCO_BaseCatalog.tsv',
                'mods-builtin\taxi\main.lua') { Put (Join-Path $repo $f) "text of $f" }
            Put (Join-Path $repo 'CMakeLists.txt') @'
cmake_minimum_required(VERSION 3.21)
project(VINCO VERSION 1.2.3 LANGUAGES CXX)
message(WARNING "a warning of CMake stops nothing")
enable_testing()
add_library(VINCOHook SHARED hook/a.cpp)
add_library(VINCO SHARED menu/a.cpp)
set_target_properties(VINCO PROPERTIES SUFFIX .asi)
add_executable(small tests/small.cpp)
add_test(NAME small COMMAND small)
install(TARGETS VINCOHook RUNTIME DESTINATION bin)
install(TARGETS VINCO RUNTIME DESTINATION bin/VINCO)
install(FILES VINCO_BaseCatalog.tsv LICENSE.md DESTINATION bin/VINCO)
install(DIRECTORY thumbs lang mapnames DESTINATION bin/VINCO)
install(DIRECTORY mods-builtin/ DESTINATION bin/scripts)
'@
            Put (Join-Path $repo 'studio\CMakeLists.txt') @'
cmake_minimum_required(VERSION 3.21)
project(VincoStudio LANGUAGES CXX)
if(EXISTS ${CMAKE_SOURCE_DIR}/missing.txt)
  message(FATAL_ERROR "missing on this PC: a part of Windows")
endif()
enable_testing()
add_library(VincoStudio SHARED a.cpp)
add_executable(turn t.cpp)
add_test(NAME turn COMMAND turn)
'@
            foreach ($f in 'hook\a.cpp', 'menu\a.cpp', 'studio\a.cpp') { Put (Join-Path $repo $f) 'extern "C" __declspec(dllexport) int one() { return 1; }' }
            foreach ($f in 'tests\small.cpp', 'studio\t.cpp') { Put (Join-Path $repo $f) 'int main() { return 0; }' }
            Put (Join-Path $repo 'tests\source_sanity.py') "print('fine')"
            Put (Join-Path $repo 'tests\after_test.py') "import pathlib, sys; sys.exit(len(sys.argv) > 1 or not pathlib.Path('package/bin/VINCO/VINCO.asi').exists())"
            Put (Join-Path $repo 'tests\folder_test.py') "import sys; sys.exit(sys.argv[1] != '.')"
            Put (Join-Path $repo 'tests\later_test.py') "print('later_test: SKIPPED (no pictures)')"
            Put (Join-Path $repo 'package\bin\ViceMenu.asi') 'of an older build'; Put (Join-Path $repo 'mods\ViceMenu.asi') 'of an older run'
            $setup = Join-Path $repo 'tools\setup-and-build.ps1'
            $r = Run $setup @('/noinstall')
            Check ($r.Code -eq 0 -and $r.Out -match 'Done: VINCO 1\.2\.3' -and $r.Out -match 'a warning of CMake' -and $r.Out -match '3D module: built, tested and in the package' -and $r.Out -match 'ok    after_test' -and $r.Out -match 'ok    folder_test' -and $r.Out -match 'note  later_test: SKIPPED') "whole build: $($r.Out)"
            $m = Join-Path $repo 'mods'
            foreach ($f in 'VINCOHook.dll', 'VINCO\VINCO.asi', 'VINCO\VincoStudio.dll', 'VINCO\VINCO-VERSION.txt', 'VINCO\VINCO-FILES.txt', 'VINCO\CREDITS.md', 'VINCO\thumbs\vehicle_0.webp', 'scripts\taxi\main.lua') { Check (Test-Path (Join-Path $m $f)) "whole build: mods\$f" }
            Check (-not (Test-Path (Join-Path $m 'ViceMenu.asi')) -and -not (Test-Path (Join-Path $repo 'package\bin\ViceMenu.asi')) -and (Test-Path (Join-Path $repo 'build\mods-before\ViceMenu.asi'))) 'whole build: nothing of an older build in it'
            $log = @(Get-ChildItem (Join-Path $repo 'logs\setup-*.log'))
            Check ($log.Count -eq 1 -and (Text $log[0].FullName) -match 'Done: VINCO 1\.2\.3') 'whole build: the log'
            $target = New-Mods 'own-build'
            $r = Run (Join-Path $repo 'tools\install-vinco.ps1') @('-Mods', $target, '-SkipProgramCheck')
            Check ($r.Code -eq 0 -and $r.Out -match 'VINCO 1\.2\.3 is installed') "own build, installed from the repository: $($r.Out)"
            Test-Installed $target $repo 'own build'
            # a PC that cannot build the 3D module; then tests that fail
            Put (Join-Path $repo 'studio\missing.txt') 'x'; [IO.Directory]::Delete((Join-Path $repo 'studio\build'), $true)
            $r = Run $setup @('/noinstall')
            Check ($r.Code -eq 0 -and $r.Out -match 'cannot be built on this PC' -and $r.Out -match '3D module: left out' -and -not (Test-Path (Join-Path $m 'VINCO\VincoStudio.dll'))) "without the 3D module: $($r.Out)"
            [IO.File]::Delete((Join-Path $repo 'studio\missing.txt')); Rename-Item (Join-Path $repo 'studio\a.cpp') 'renamed.cpp'
            $r = Run (Join-Path $repo 'tools\build-windows.ps1') @()
            Check ($r.Code -ne 0 -and $r.Out -match 'Step failed: 3D module: CMake configure') "a file of the 3D module is missing: $($r.Out)"
            Rename-Item (Join-Path $repo 'studio\renamed.cpp') 'a.cpp'; Put (Join-Path $repo 'studio\t.cpp') 'int main() { return 3; }'
            $r = Run (Join-Path $repo 'tools\build-windows.ps1') @()
            Check ($r.Code -ne 0 -and $r.Out -match 'Step failed: 3D module: tests') "a test of the 3D module fails: $($r.Out)"
            Put (Join-Path $repo 'tests\small.cpp') 'int main() { return 3; }'
            $r = Run $setup @('/noinstall')
            Check ($r.Code -ne 0 -and $r.Out -match 'Step failed: CTest suite' -and $r.Out -match 'Build FAILED') "a test fails: $($r.Out)"
            $r = Run $setup @('/check'); Check ($r.Code -eq 0 -and $r.Out -match 'Check finished') "/check: $($r.Out)"
            Remove-Item (Join-Path $repo 'hook') -Recurse
            $r = Run $setup @('/check'); Check ($r.Code -eq 1 -and $r.Out -match 'missing in the repository: hook') "/check, a folder is missing: $($r.Out)"
        }
    }
}
finally {
    if ($process) { try { $process.Kill() } catch { } }
    if ($held) { $held.Dispose() }
    if ($Keep) { Write-Output "kept: $Work" }
    elseif ([IO.Directory]::Exists($Work)) {
        foreach ($f in [IO.Directory]::GetFiles($Work, '*', 'AllDirectories')) { [IO.File]::SetAttributes($f, 'Normal') }
        for ($i = 0; $i -lt 20 -and [IO.Directory]::Exists($Work); $i++) { try { [IO.Directory]::Delete($Work, $true) } catch { Start-Sleep -Milliseconds 200 } }
    }
}
Write-Output "installtest$(if ($Only) { " $Only" }): $(if ($script:Failed) { 'FAIL' } else { 'PASS' }) ($($script:Checks) checks, $($script:Failed) failed)"
exit [int]($script:Failed -gt 0)
