$ErrorActionPreference = 'Stop'
try { $Host.UI.RawUI.WindowTitle = 'Shadow Fight 2 LAN Build Generator Web' } catch {}

$projectRoot = Split-Path -Parent $PSScriptRoot
Push-Location $projectRoot
try {
    python -B -m build_generator.app
}
finally {
    Pop-Location
}
