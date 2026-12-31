<#
Packs a Lua mod into a zip that a player unpacks into the mods folder.
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\pack-mod.ps1 <folder of the mod> [-Out <folder>] [-SkipTests] [-Modtest <modtest.exe>]
The folder holds mod\ (what is installed: manifest.ini, main.lua, test.lua ...) and beside it, if you like, README, CHANGELOG and LICENSE files.
It looks through the mod first (tools/check_mod.py: manifest, permissions, private paths, size; needs Python 3) and runs its test.lua (docs/mod-tests.md);
when one of them finds a fault there is no zip. The zip: <Out>\<id>-<version>.zip, else dist\ in the mod's folder.
  ... -SelfTest <new or empty folder> [-Modtest <modtest.exe>]       tries the script itself on made-up mods
#>
param([string]$Folder, [string]$Out, [switch]$SkipTests, [string]$Modtest, [string]$SelfTest)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$Root = Split-Path $PSScriptRoot
$Notice = 'https://polyformproject.org/licenses/noncommercial/1.0.0 and the line "Required Notice: Copyright (c) 2026 BattleOnTheRock (https://github.com/BattleOnTheRock/VINCO)"'

function Stop-Here([string]$why) { Write-Output "pack-mod: $why"; exit 1 }
function Find-Modtest {
    foreach ($file in @($Modtest, (Join-Path $Root 'build\Release\modtest.exe'), (Join-Path $Root 'build\modtest.exe'))) {
        if ($file -and (Test-Path -LiteralPath $file -PathType Leaf)) { return (Resolve-Path -LiteralPath $file).ProviderPath }
    }
}
function Read-Manifest([string]$file) {  # key = value; a line that starts with ; or # is a note, and so is what follows a blank and one of them
    $keys = @{}
    foreach ($line in [IO.File]::ReadAllLines($file)) {
        if ($line -match '^\s*[^;#\s]' -and $line -match '^\s*([^=]+?)\s*=\s*(.*)$') { $keys[$Matches[1]] = ($Matches[2] -replace '(^|\s)[;#].*$', '').Trim() }
    }
    return $keys
}

function Pack {
    if (-not $Folder -or -not (Test-Path -LiteralPath $Folder -PathType Container)) { Stop-Here "there is no folder `"$Folder`"." }
    $here = (Resolve-Path -LiteralPath $Folder).ProviderPath.TrimEnd('\')
    $mod = Join-Path $here 'mod'
    $manifest = Join-Path $mod 'manifest.ini'
    foreach ($file in $manifest, (Join-Path $mod 'main.lua')) { if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { Stop-Here "$file is missing." } }
    $keys = Read-Manifest $manifest
    $id = "$($keys['id'])"; $version = "$($keys['version'])"
    if ($id -notmatch '^[A-Za-z0-9_-]+\z') { Stop-Here "${manifest}: id = `"$id`" has to be letters, digits, - and _." }
    if ($version -notmatch '^\d+\.\d+\.\d+\z') { Stop-Here "${manifest}: version = `"$version`" has to be three numbers with dots, like 1.0.0." }

    $files = @(Get-ChildItem -LiteralPath $mod -File -Recurse | Where-Object { $_.Name -notlike 'store.json*' -and $_.Name -notlike 'settings.json*' -and $_.Name -notlike '*.before-reset.json' -and $_.Name -notlike '*.tmp' -and $_.Name -notlike '*.bak' })
    $python = Get-Command python, py -CommandType Application -ErrorAction SilentlyContinue | Where-Object { $_.Source -notlike '*\WindowsApps\*' } | Select-Object -First 1
    if ($python) {
        & $python.Source -I (Join-Path $PSScriptRoot 'check_mod.py') $mod | Write-Output
        if ($LASTEXITCODE) { Stop-Here 'put the faults right first: no zip.' }
    } else { Write-Output 'Not looked through: tools\check_mod.py needs Python 3.' }
    if (-not $SkipTests) {
        $program = Find-Modtest
        if (-not $program) { Stop-Here 'modtest.exe is not there. Build VINCO once (docs/BUILDING.md) or name it with -Modtest; -SkipTests packs without a test.' }
        $work = Join-Path ([IO.Path]::GetTempPath()) "pack-mod-$PID-$([Guid]::NewGuid().ToString('N').Substring(0, 6))"
        try {
            foreach ($file in $files) {
                $to = Join-Path "$work\mods\$id" $file.FullName.Substring($mod.Length + 1)
                [void][IO.Directory]::CreateDirectory((Split-Path $to))
                Copy-Item -LiteralPath $file.FullName -Destination $to
            }
            & $program "$work\mods" "$work\run" $id | Write-Output
            $failed = $LASTEXITCODE -ne 0
        } finally { Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue }
        if ($failed) { Stop-Here "the test of the mod failed: no zip." }
    }

    $beside = @(Get-ChildItem -LiteralPath $here -File | Where-Object { $_.Name -match '^(README|CHANGELOG|LICENSE|LICENCE)(\.|$)' })
    $entries = @($beside | ForEach-Object { [pscustomobject]@{ Name = $_.Name; File = $_ } }) +
               @($files | ForEach-Object { [pscustomobject]@{ Name = "scripts/$id/" + $_.FullName.Substring($mod.Length + 1).Replace('\', '/'); File = $_ } })
    if (-not $Out) { $Out = Join-Path $here 'dist' }
    $Out = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out)
    [void][IO.Directory]::CreateDirectory($Out)
    $zip = Join-Path $Out "$id-$version.zip"
    $draft = "$zip.$PID.part"
    try {
        $archive = [IO.Compression.ZipFile]::Open($draft, 'Create')
        try { foreach ($e in $entries) { [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $e.File.FullName, $e.Name, 'Optimal') } } finally { $archive.Dispose() }
        if (Test-Path -LiteralPath $zip) { [IO.File]::Replace($draft, $zip, [NullString]::Value) } else { [IO.File]::Move($draft, $zip) }
    } finally { if (Test-Path -LiteralPath $draft) { Remove-Item -LiteralPath $draft -Force } }

    $entries | ForEach-Object { Write-Output ('  {0}  {1} bytes' -f $_.Name, $_.File.Length) }
    if (-not ($beside | Where-Object { $_.Name -match '^LICEN[SC]E' })) {
        Write-Output "Hint: there is no LICENSE file beside mod\. Without one nobody else may use the mod. If code of VINCO is in it, it has the licence of VINCO: write $Notice into the file."
    }
    Write-Output ('{0}: {1} files, {2} bytes. {3}' -f $zip, $entries.Count, (Get-Item -LiteralPath $zip).Length, $(if ($SkipTests) { 'Nothing was tested.' } else { 'Its test passed.' }))
}

function Test-Packer {
    $script:bad = 0
    $marked = New-Object Text.UTF8Encoding($true)  # with the mark at the start, as some editors write it
    $utf8 = New-Object Text.UTF8Encoding($false)
    $base = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($SelfTest)
    if ((Test-Path -LiteralPath $base) -and (Get-ChildItem -LiteralPath $base -Force) -and -not (Test-Path -LiteralPath "$base\pack-mod-selftest")) { Stop-Here "$base is not empty." }
    if (Test-Path -LiteralPath $base) { Remove-Item -LiteralPath $base -Recurse -Force }
    [void][IO.Directory]::CreateDirectory("$base\pack-mod-selftest")
    $good = "id = my-mod   ; a note`r`nversion = 1.2.3 # another`r`n; version = 9.9.9`r`nname = My mod`r`nauthor = Somebody`r`nsummary = Goes`r`npermissions = none"
    $lua = "local page = vh.page('P')`npage:action('Go', function() vh.notify('went') end)"
    $test = "T.case('go', function() T.mark() T.press('Go') T.ok('says so', T.told('went'), T.notices()) end)"
    function New-Mod([string]$name, [string]$ini = $good, [string]$tests = $test) {
        [void][IO.Directory]::CreateDirectory("$base\$name\mod\parts")
        foreach ($f in @{ 'mod\manifest.ini' = $ini; 'mod\main.lua' = $lua; 'mod\test.lua' = $tests; 'mod\parts\b.txt' = 'b'; 'mod\store.json' = '{}'; 'mod\store.json.bad' = 'x'; 'mod\settings.json' = '{}'; 'mod\a.bak' = 'x'; 'README.md' = 'r'; 'notes.txt' = 'n' }.GetEnumerator()) {
            [IO.File]::WriteAllText("$base\$name\$($f.Key)", $f.Value, $(if ($f.Key -like '*test.lua') { $utf8 } else { $marked }))
        }
        return "$base\$name"
    }
    function Invoke-Pack([string]$folder, [string[]]$more) {
        $said = & powershell -NoProfile -ExecutionPolicy Bypass -File $PSCommandPath $folder @more 2>&1 | ForEach-Object { "$_" }
        return [pscustomobject]@{ Code = $LASTEXITCODE; Said = $said -join "`n"; Last = @($said)[-1] }
    }
    function Check([string]$what, [bool]$fine, $detail = '') { if (-not $fine) { $script:bad++ }; Write-Output "$(if ($fine) { 'pass' } else { 'FAIL' })  $what$(if (-not $fine) { ": $detail" })" }
    function Get-Names([string]$zip) { $a = [IO.Compression.ZipFile]::OpenRead($zip); try { ($a.Entries | ForEach-Object { $_.FullName } | Sort-Object) -join ' ' } finally { $a.Dispose() } }
    function Read-Whole([string]$zip) { [pscustomobject]@{ Written = [IO.File]::GetLastWriteTimeUtc($zip); Bytes = [IO.File]::ReadAllBytes($zip) } }
    function Get-Fate([string]$zip, $before) {  # what a run did to a zip that was there before it
        if (-not (Test-Path -LiteralPath $zip)) { return 'gone' }
        $now = Read-Whole $zip
        $other = -not [Linq.Enumerable]::SequenceEqual([byte[]]$now.Bytes, [byte[]]$before.Bytes)
        if ($now.Written -eq $before.Written) { if ($other) { return 'changed under its old time' } else { return 'untouched' } }
        if ($other -and $now.Written -gt $before.Written) { return 'replaced' }
        return 'written, but not as a new zip'
    }
    $wanted = 'README.md scripts/my-mod/main.lua scripts/my-mod/manifest.ini scripts/my-mod/parts/b.txt scripts/my-mod/test.lua'

    $r = Invoke-Pack (New-Mod 'not tested') @('-SkipTests')
    $zip = "$base\not tested\dist\my-mod-1.2.3.zip"
    Check 'without a test: a zip, and the last line says so' ($r.Code -eq 0 -and $r.Last -match 'Nothing was tested' -and (Test-Path -LiteralPath $zip)) $r.Said
    Check 'what is in it, with forward slashes' ((Get-Names $zip) -ceq $wanted) (Get-Names $zip)
    Check 'a hint about the licence' ($r.Said -match 'no LICENSE file') $r.Said
    foreach ($fault in @('no id', 'version = 1.0.0', 'id = '), @('an id with a blank', "id = my mod`nversion = 1.0.0", 'id = '), @('a short version', "id = a`nversion = 1.0", 'version = ')) {
        $r = Invoke-Pack (New-Mod $fault[0] $fault[1]) @('-SkipTests')
        Check $fault[0] ($r.Code -eq 1 -and $r.Said -match 'manifest.ini' -and $r.Said.Contains($fault[2]) -and -not (Test-Path -LiteralPath "$base\$($fault[0])\dist")) $r.Said
    }
    $r = Invoke-Pack (New-Mod 'uses more than it says' ($good.Replace('none', 'look'))) @('-SkipTests')
    Check 'only a hint: it is packed' ($r.Code -eq 0 -and ($r.Said -match 'nothing in the code uses it' -or $r.Said -match 'Not looked through')) $r.Said
    $r = Invoke-Pack (New-Mod 'without permissions' ($good.Replace('permissions = none', ''))) @('-SkipTests')
    Check 'no permissions line: no zip' (($r.Code -eq 1 -and $r.Said -match 'no permissions line' -and -not (Test-Path -LiteralPath "$base\without permissions\dist")) -or $r.Said -match 'Not looked through') $r.Said
    $r = Invoke-Pack "$base\nowhere"
    Check 'no such folder' ($r.Code -eq 1 -and $r.Said -match 'no folder') $r.Said
    $other = New-Mod 'without main'
    Remove-Item -LiteralPath "$other\mod\main.lua"
    $r = Invoke-Pack $other @('-SkipTests')
    Check 'no main.lua' ($r.Code -eq 1 -and $r.Said -match 'main\.lua is missing') $r.Said
    $program = Find-Modtest
    if (-not $program) { Write-Output 'left out: packing with a test (no modtest.exe)' }
    else {
        $dir = New-Mod 'tested'
        [IO.File]::WriteAllText("$dir\LICENSE", 'l', $utf8)
        $r = Invoke-Pack $dir @('-Out', "$base\out folder", '-Modtest', $program)
        $zip = "$base\out folder\my-mod-1.2.3.zip"
        Check 'tested, in a folder of your choice, with a licence' ($r.Code -eq 0 -and $r.Last -match 'Its test passed' -and $r.Said -cnotmatch 'Hint:' -and (Get-Names $zip) -ceq "LICENSE $wanted") $r.Said
        if (-not (Test-Path -LiteralPath $zip)) { Write-Output 'pack-mod self-test: FAIL'; exit 1 }
        $first = Read-Whole $zip
        [IO.File]::WriteAllText("$dir\mod\test.lua", $test.Replace("'went'), T", "'flew'), T"), $utf8)
        $r = Invoke-Pack $dir @('-Out', "$base\out folder", '-Modtest', $program)
        $fate = Get-Fate $zip $first
        Check 'a test that fails: no new zip, the old one stays' ($r.Code -eq 1 -and $r.Said -match 'failed: no zip' -and $fate -eq 'untouched') "the zip is $fate`n$($r.Said)"
        if ($fate -eq 'gone') { Write-Output 'pack-mod self-test: FAIL'; exit 1 }
        $kept = Read-Whole $zip
        $r = Invoke-Pack $dir @('-Out', "$base\out folder", '-SkipTests')
        $fate = Get-Fate $zip $kept
        Check 'the same version again takes its place' ($r.Code -eq 0 -and $fate -eq 'replaced' -and @(Get-ChildItem -LiteralPath "$base\out folder").Count -eq 1) "the zip is $fate`n$($r.Said)"
    }
    Write-Output "pack-mod self-test: $(if ($script:bad) { 'FAIL' } else { 'PASS' })"
    exit [int]($script:bad -gt 0)
}
if ($SelfTest) { Test-Packer } else { Pack }
