$ErrorActionPreference = 'Stop'
try { $Host.UI.RawUI.WindowTitle = 'Shadow Fight 2 MuMu Installer Web' } catch {}

$projectRoot = Split-Path -Parent $PSScriptRoot
Push-Location $projectRoot
try {
    python -B -m mumu_installer.app
}
finally {
    Pop-Location
}
