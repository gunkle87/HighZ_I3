Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (git rev-parse --show-toplevel).Trim()
if (-not $repoRoot)
{
    throw "Failed to resolve repository root."
}

Set-Location $repoRoot

git config core.hooksPath .githooks
Write-Host "Configured core.hooksPath=.githooks"
Write-Host "Hooks path: $repoRoot/.githooks"
Write-Host "For guarded core edits set HIGHZ_ALLOW_CORE_EDIT=1 for the authorized command."
Write-Host "For canon/tenet edits set HIGHZ_ALLOW_CANON_EDIT=1 for the authorized command."
