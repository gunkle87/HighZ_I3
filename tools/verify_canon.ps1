param(
    [switch]$CheckHashes,
    [switch]$Quiet,
    [string[]]$TouchedFiles
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$failed = $false

function Add-Failure
{
    param([string]$Message)
    $script:failed = $true
    Write-Host "[FAIL] $Message" -ForegroundColor Red
}

function Add-Pass
{
    param([string]$Message)
    if (-not $Quiet)
    {
        Write-Host "[PASS] $Message" -ForegroundColor Green
    }
}

function Require-Regex
{
    param(
        [string]$FilePath,
        [string]$Pattern,
        [string]$Description
    )

    $content = Get-Content -Raw -Path $FilePath
    if ($content -match $Pattern)
    {
        Add-Pass "$Description"
    }
    else
    {
        Add-Failure "$Description ($FilePath)"
    }
}

function Normalize-Path
{
    param([string]$PathValue)
    if ([string]::IsNullOrWhiteSpace($PathValue))
    {
        return ""
    }

    $p = $PathValue.Trim().Replace("\\", "/")
    while ($p.StartsWith("./"))
    {
        $p = $p.Substring(2)
    }

    return $p.ToLowerInvariant()
}

function Get-TouchedFiles
{
    param([string[]]$ExplicitTouched)

    if ($null -ne $ExplicitTouched -and $ExplicitTouched.Count -gt 0)
    {
        return $ExplicitTouched
    }

    $envTouched = [Environment]::GetEnvironmentVariable("HIGHZ_TOUCHED_FILES")
    if (-not [string]::IsNullOrWhiteSpace($envTouched))
    {
        return ($envTouched -split "`r?`n") | Where-Object { -not [string]::IsNullOrWhiteSpace($_) }
    }

    try
    {
        $staged = git diff --cached --name-only --diff-filter=ACMR
        if ($LASTEXITCODE -eq 0)
        {
            return $staged | Where-Object { -not [string]::IsNullOrWhiteSpace($_) }
        }
    }
    catch
    {
    }

    return @()
}

function Build-Set
{
    param([object]$ArrayInput)

    $set = New-Object System.Collections.Generic.HashSet[string]
    if ($null -eq $ArrayInput)
    {
        return $set
    }

    foreach ($item in $ArrayInput)
    {
        $n = Normalize-Path ([string]$item)
        if ($n.Length -gt 0)
        {
            [void]$set.Add($n)
        }
    }

    return $set
}

function Get-TenetImpact
{
    param(
        [string[]]$Files,
        [object]$Inv
    )

    $canonSet = Build-Set $Inv.protected_canon_files
    $tenetSet = Build-Set $Inv.core_tenet_files
    $guardedSet = Build-Set $Inv.guarded_core_files

    $hitTenet = $false
    $hitGuarded = $false
    $tenets = New-Object System.Collections.Generic.HashSet[string]

    foreach ($f in $Files)
    {
        $n = Normalize-Path $f
        if ($n.Length -eq 0)
        {
            continue
        }

        if ($canonSet.Contains($n))
        {
            $hitTenet = $true
            [void]$tenets.Add("CORE_CANON_DOCUMENTATION")
            continue
        }

        if ($tenetSet.Contains($n))
        {
            $hitTenet = $true
            switch ($n)
            {
                "includes/highz.h"
                {
                    [void]$tenets.Add("RESOLVED_STATE_MODEL")
                    [void]$tenets.Add("MELT_MAILBAG_MODEL")
                    [void]$tenets.Add("DUAL_RAIL_MODEL")
                }
                "core/breadboard.c"
                {
                    [void]$tenets.Add("STEP_DELTA_EXECUTION_CONTRACT")
                    [void]$tenets.Add("RESOLVE_LUT_PRIORITY_TABLE")
                }
                "core/primitives.c"
                {
                    [void]$tenets.Add("DUAL_RAIL_MODEL")
                }
                default
                {
                    [void]$tenets.Add("CORE_TENET_IMPLEMENTATION")
                }
            }

            continue
        }

        if ($guardedSet.Contains($n))
        {
            $hitGuarded = $true
            continue
        }

        if ($n -match "^core/.+\.(c|h)$")
        {
            $hitGuarded = $true
        }
    }

    if ($hitTenet)
    {
        $tenetText = if ($tenets.Count -gt 0) { ($tenets | Sort-Object) -join ", " } else { "CORE_TENET_IMPLEMENTATION" }
        return [PSCustomObject]@{
            Impact = "REQUIRES_CANON_CHANGE"
            Tenets = $tenetText
            AuthPath = "DO: CANON_CHANGE"
            CoreScopeRequired = "NO"
        }
    }

    if ($hitGuarded)
    {
        return [PSCustomObject]@{
            Impact = "POTENTIAL"
            Tenets = "NONE"
            AuthPath = "DO: CORE_EDIT"
            CoreScopeRequired = "YES"
        }
    }

    return [PSCustomObject]@{
        Impact = "NONE"
        Tenets = "NONE"
        AuthPath = "APPROVED"
        CoreScopeRequired = "NO"
    }
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $repoRoot

$invPath = Join-Path $repoRoot "canon/core_invariants.json"
if (-not (Test-Path $invPath))
{
    Add-Failure "Missing canon/core_invariants.json"
}
else
{
    Add-Pass "Found canon/core_invariants.json"
}

$invariants = $null
if (Test-Path $invPath)
{
    $invariants = Get-Content -Raw -Path $invPath | ConvertFrom-Json
}

$touched = Get-TouchedFiles -ExplicitTouched $TouchedFiles
$impact = if ($null -ne $invariants) { Get-TenetImpact -Files $touched -Inv $invariants } else { [PSCustomObject]@{ Impact = "POTENTIAL"; Tenets = "UNKNOWN"; AuthPath = "APPROVED"; CoreScopeRequired = "YES" } }

Write-Host "TENET_IMPACT: $($impact.Impact)"
Write-Host "TENETS_AFFECTED: $($impact.Tenets)"
Write-Host "AUTH_PATH: $($impact.AuthPath)"
if (-not $Quiet)
{
    Write-Host "CORE_SCOPE_REQUIRED: $($impact.CoreScopeRequired)"
}

$highz = Join-Path $repoRoot "includes/highz.h"
$breadboard = Join-Path $repoRoot "core/breadboard.c"
$primitives = Join-Path $repoRoot "core/primitives.c"
$primitivesH = Join-Path $repoRoot "core/primitives.h"

foreach ($f in @($highz, $breadboard, $primitives, $primitivesH))
{
    if (-not (Test-Path $f))
    {
        Add-Failure "Missing required file: $f"
    }
}

Require-Regex $highz "#define\s+LANE_WL\s+0x1" "LANE_WL constant is canonical"
Require-Regex $highz "#define\s+LANE_WH\s+0x2" "LANE_WH constant is canonical"
Require-Regex $highz "#define\s+LANE_SL\s+0x4" "LANE_SL constant is canonical"
Require-Regex $highz "#define\s+LANE_SH\s+0x8" "LANE_SH constant is canonical"

Require-Regex $highz "STATE_HI_Z\s*=\s*0" "STATE_HI_Z mapping is canonical"
Require-Regex $highz "STATE_W_LOW\s*=\s*1" "STATE_W_LOW mapping is canonical"
Require-Regex $highz "STATE_W_HIGH\s*=\s*2" "STATE_W_HIGH mapping is canonical"
Require-Regex $highz "STATE_W_X\s*=\s*3" "STATE_W_X mapping is canonical"
Require-Regex $highz "STATE_UNINIT\s*=\s*4" "STATE_UNINIT mapping is canonical"
Require-Regex $highz "STATE_S_LOW\s*=\s*5" "STATE_S_LOW mapping is canonical"
Require-Regex $highz "STATE_S_HIGH\s*=\s*6" "STATE_S_HIGH mapping is canonical"
Require-Regex $highz "STATE_S_X\s*=\s*7" "STATE_S_X mapping is canonical"

Require-Regex $breadboard "const\s+uint8_t\s+Resolve_LUT\[16\]" "Resolve_LUT entry count is 16"
Require-Regex $breadboard "void\s+step_delta\(Breadboard\*\s*bb\)" "step_delta signature is canonical"
Require-Regex $breadboard "for\s*\(uint32_t\s+i\s*=\s*0;\s*i\s*<\s*bb->current_top;\s*i\+\+\)" "Evaluate phase loop is present"
Require-Regex $breadboard "uint32_t\s+num_words\s*=\s*\(bb->net_count\s*\+\s*63\)\s*/\s*64" "Melt/resolve dirty-vector scan is present"
Require-Regex $breadboard "trigger_events\(bb,\s*n\)" "Event injection is present"
Require-Regex $breadboard "bb->current_stack\s*=\s*bb->next_stack" "Stack swap is present"

Require-Regex $primitivesH "static\s+inline\s+uint8_t\s+get_rails\(" "Dual-rail conversion helper exists"
Require-Regex $primitives "void\s+eval_and\(" "eval_and exists"
Require-Regex $primitives "void\s+eval_or\(" "eval_or exists"
Require-Regex $primitives "void\s+eval_xor\(" "eval_xor exists"
Require-Regex $primitives "void\s+eval_tristate\(" "eval_tristate exists"
Require-Regex $primitives "void\s+eval_dff_p\(" "eval_dff_p exists"
Require-Regex $primitives "void\s+eval_sram\(" "eval_sram exists"

if ($CheckHashes)
{
    $hashFile = Join-Path $repoRoot "canon/checksums.sha256"
    if (-not (Test-Path $hashFile))
    {
        Add-Failure "Missing checksum file: canon/checksums.sha256"
    }
    else
    {
        $lines = Get-Content -Path $hashFile
        foreach ($lineRaw in $lines)
        {
            $line = $lineRaw.Trim()
            if ($line.Length -eq 0 -or $line.StartsWith("#"))
            {
                continue
            }

            $parts = $line -split "\s+", 2
            if ($parts.Count -ne 2)
            {
                Add-Failure "Invalid checksum format: $line"
                continue
            }

            $expected = $parts[0].Trim().ToLowerInvariant()
            $relPath = $parts[1].Trim()
            $target = Join-Path $repoRoot $relPath

            if (-not (Test-Path $target))
            {
                Add-Failure "Checksum target missing: $relPath"
                continue
            }

            $actual = (Get-FileHash -Algorithm SHA256 -Path $target).Hash.ToLowerInvariant()
            if ($actual -eq $expected)
            {
                Add-Pass "Checksum OK: $relPath"
            }
            else
            {
                Add-Failure "Checksum mismatch: $relPath"
            }
        }
    }
}

if ($null -ne $invariants -and -not $Quiet)
{
    Write-Host "Canon version: $($invariants.canon_version)"
}

if ($failed)
{
    Write-Host "Canon verification FAILED" -ForegroundColor Red
    exit 1
}

if (-not $Quiet)
{
    Write-Host "Canon verification PASSED" -ForegroundColor Green
}

exit 0
