$ErrorActionPreference = 'Stop'

$pluginName   = 'Amanorsac Drum Gate.vst3'
$sourceBundle = Join-Path $PSScriptRoot $pluginName
if (-not (Test-Path -LiteralPath $sourceBundle)) {
    throw "Plugin bundle missing beside this installer: $pluginName"
}

$pluginRoot   = Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3\Amanorsac Studio'
$targetBundle = Join-Path $pluginRoot $pluginName

New-Item -ItemType Directory -Force -Path $pluginRoot | Out-Null

# Remove any previous bundle so stale files from an older version cannot survive the copy.
if (Test-Path -LiteralPath $targetBundle) {
    Write-Host "Replacing existing installation at: $targetBundle"
    Remove-Item -LiteralPath $targetBundle -Recurse -Force
}

Copy-Item -LiteralPath $sourceBundle -Destination $pluginRoot -Recurse -Force

Write-Host "Installed: $targetBundle"
Write-Host 'Close and reopen your DAW, then rescan VST3 plugins.'
Write-Host 'If it does not appear, add the folder above to the DAW VST3 scan paths.'
