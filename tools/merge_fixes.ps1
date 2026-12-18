# Puts config\fixes.toml into config\game.toml, which xbe_symbols wrote: a "key = value" under [data], [abi] or
# [symbols] replaces the line of that key in the same section of game.toml (or is added to the section), and
# everything from the first [[hook]] on is added once, after a marker line. Run again it changes nothing.
#   powershell -File tools\merge_fixes.ps1 config\game.toml config\fixes.toml
param([Parameter(Mandatory)][string]$Game, [Parameter(Mandatory)][string]$Fixes)
$ErrorActionPreference = 'Stop'
$marker = '# --- from config/fixes.toml ---'
$keyRe = '^([A-Za-z_][A-Za-z0-9_]*)\s*='
$secRe = '^\[([A-Za-z_]+)\]\s*$'

$fix = [ordered]@{}
$tail = New-Object Collections.Generic.List[string]
$section = ''
$inTail = $false
foreach ($line in [IO.File]::ReadAllLines($Fixes)) {
    if ($inTail -or $line -match '^\[\[') { $inTail = $true; $tail.Add($line); continue }
    if ($line -match $secRe) { $section = $Matches[1]; continue }
    if ($line -match $keyRe) { $fix["$section.$($Matches[1])"] = $line }
}

$before = [IO.File]::ReadAllText($Game)
$text = $before
$at = $text.IndexOf($marker)
if ($at -ge 0) { $text = $text.Substring(0, $at) }
$lines = $text.TrimEnd("`r", "`n") -split "`r?`n"

$out = New-Object Collections.Generic.List[string]
$done = @{}
$section = ''
function Add-Rest([string]$s) {
    foreach ($k in $fix.Keys) {
        if ($k.StartsWith("$s.") -and -not $done.ContainsKey($k)) { $out.Add($fix[$k]); $done[$k] = 1 }
    }
}
foreach ($line in $lines) {
    if ($line -match $secRe) { Add-Rest $section; $section = $Matches[1]; $out.Add($line); continue }
    if ($line -match $keyRe -and $fix.Contains("$section.$($Matches[1])")) {
        $k = "$section.$($Matches[1])"
        if (-not $done.ContainsKey($k)) { $out.Add($fix[$k]); $done[$k] = 1 }
        continue
    }
    $out.Add($line)
}
Add-Rest $section
foreach ($k in $fix.Keys) {
    if (-not $done.ContainsKey($k)) { $out.Add(''); $out.Add('[' + $k.Split('.')[0] + ']'); $out.Add($fix[$k]); $done[$k] = 1 }
}
if ($tail.Count) { $out.Add(''); $out.Add($marker); $out.AddRange($tail) }
$after = ($out -join "`n") + "`n"
if ($after -ne $before) {
    [IO.File]::WriteAllText($Game, $after)
    Write-Host '      config\game.toml: config\fixes.toml merged'
}
