$ErrorActionPreference = 'Stop'
try { $Host.UI.RawUI.WindowTitle = 'Shadow Fight 2 Save Manager Web' } catch {}

$projectRoot = Split-Path -Parent $PSScriptRoot
Push-Location $projectRoot
try {
    python -B -m save_manager.app
}
finally {
    Pop-Location
}
