# Copies default.xbe out of an Xbox disc image (XDVDFS: a redump, or the game partition alone) into assets\, for
# build.bat: the build reads the xbe, the game itself can run from the image.
#   powershell -File tools\extract_xbe.ps1 <disc image> <out file>
param([Parameter(Mandatory)][string]$Image, [Parameter(Mandatory)][string]$Out, [string]$Name = 'default.xbe')
$ErrorActionPreference = 'Stop'
$f = [IO.File]::OpenRead($Image)
try {
    function Read-At([long]$at, [int]$n) {
        $b = New-Object byte[] $n
        $f.Position = $at
        $got = 0
        while ($got -lt $n) { $r = $f.Read($b, $got, $n - $got); if ($r -le 0) { break }; $got += $r }
        return ,$b
    }
    $base = -1
    foreach ($b in @(0L, 0x18300000L, (0x30600L * 2048), (0x1FB20L * 2048), (0x4100L * 2048))) {
        if ($b + 33 * 2048 -gt $f.Length) { continue }
        $h = Read-At ($b + 32 * 2048) 28
        if ([Text.Encoding]::ASCII.GetString($h, 0, 20) -eq 'MICROSOFT*XBOX*MEDIA') { $base = $b; break }
    }
    if ($base -lt 0) { throw "$Image is not an Xbox disc image" }
    $root = [BitConverter]::ToUInt32($h, 20)
    $size = [BitConverter]::ToUInt32($h, 24)
    $dir = Read-At ($base + [long]$root * 2048) $size
    # the root directory is a binary tree of entries, names compared without case
    $off = 0
    $seen = @{}
    while ($true) {
        $o = $off * 4
        if ($o + 14 -gt $dir.Length -or $seen.ContainsKey($off)) { throw "$Name is not in $Image" }
        $seen[$off] = 1
        $left = [BitConverter]::ToUInt16($dir, $o)
        $right = [BitConverter]::ToUInt16($dir, $o + 2)
        $len = $dir[$o + 13]
        $entry = [Text.Encoding]::ASCII.GetString($dir, $o + 14, $len)
        $c = [string]::Compare($Name, $entry, $true)
        if ($c -eq 0) {
            $start = [BitConverter]::ToUInt32($dir, $o + 4)
            $bytes = [BitConverter]::ToUInt32($dir, $o + 8)
            [IO.File]::WriteAllBytes($Out, (Read-At ($base + [long]$start * 2048) $bytes))
            Write-Host "      $Name copied out of $(Split-Path -Leaf $Image)"
            break
        }
        $off = if ($c -lt 0) { $left } else { $right }
        if ($off -eq 0) { throw "$Name is not in $Image" }
    }
} finally { $f.Close() }
