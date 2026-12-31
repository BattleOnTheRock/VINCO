# What the machine of a workflow has: the build log then says why a test came out otherwise than at home.
# Nothing is fetched. One part of Windows itself is switched on when it is missing: Windows Server may lack Media Foundation, and a
# program that films or plays a film does not even start without it.
$ErrorActionPreference = 'Stop'
$system = [Environment]::SystemDirectory
if (-not (Test-Path (Join-Path $system 'mfplat.dll')) -or -not (Test-Path (Join-Path $system 'mfreadwrite.dll'))) {
    'Media Foundation is missing: it is switched on'
    Install-WindowsFeature -Name Server-Media-Foundation | Format-List Success, RestartNeeded
}
$cpu = @(Get-CimInstance Win32_Processor)[0]
"processor   $($cpu.Name.Trim()), $([Environment]::ProcessorCount) threads"
"memory      $([math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB)) GB"
"windows     $([Environment]::OSVersion.VersionString), language $((Get-UICulture).Name), time zone $((Get-TimeZone).Id)"
foreach ($file in 'd2d1.dll', 'dwrite.dll', 'd3d10warp.dll', 'windowscodecs.dll', 'mfplat.dll', 'mfreadwrite.dll') {
    $path = Join-Path $system $file
    '{0,-18} {1}' -f $file, $(if (Test-Path $path) { [Diagnostics.FileVersionInfo]::GetVersionInfo($path).ProductVersion } else { 'MISSING' })
}
foreach ($font in 'segoeui.ttf', 'segoeuib.ttf', 'seguisb.ttf', 'bahnschrift.ttf') {
    '{0,-18} {1}' -f $font, $(if (Test-Path (Join-Path $env:windir "Fonts\$font")) { 'there' } else { 'MISSING: texts come out in another font' })
}
$node = Get-Command node -ErrorAction SilentlyContinue
"node        $(if ($node) { & $node.Source --version } else { 'none: reports_server_test is left out' })"
$drive = (Get-Item .).PSDrive
"free        $([math]::Round($drive.Free / 1GB)) GB on $($drive.Name):"
exit 0
