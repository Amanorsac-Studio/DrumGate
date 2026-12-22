# Installs, upgrades, runs and removes the real installer. It needs administrator
# rights and changes the computer, so it is meant for a throwaway build machine.
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$Version, [string]$Previous = "")
$ErrorActionPreference = "Stop"; $script:n = 0
function Check($ok, $what) { $script:n++; if (-not $ok) { Write-Output "::error::Installer test failed: $what"; exit 1 }; Write-Output "  ok  $what" }
function Run($exe, $arguments) { $p = Start-Process $exe -ArgumentList $arguments -PassThru -Wait; Check ($p.ExitCode -eq 0) "$(Split-Path $exe -Leaf) $arguments exits 0 (got $($p.ExitCode))" }
$quiet = "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART"
$vst = "$env:CommonProgramFiles\VST3\AFD Gate.vst3"; $app = "$env:ProgramFiles\Amanorsac Studio\AFD Gate"; $extra = "$env:TEMP\Second plug-ins"
$inner = "Contents\x86_64-win\AFD Gate.vst3"; $menu = "$env:ProgramData\Microsoft\Windows\Start Menu\Programs\Amanorsac Studio\AFD Gate.lnk"
$perUser = "$env:LOCALAPPDATA\Programs\Common\VST3\Amanorsac Studio"

$preset = "$([Environment]::GetFolderPath('MyDocuments'))\Amanorsac Studio\AFD Gate\Mine.afdset"
New-Item -ItemType Directory -Force (Split-Path $preset), "$perUser\Another product.vst3" | Out-Null
Set-Content $preset "kept"; Set-Content "$perUser\Another product.vst3\file.txt" "kept"
if ($Previous) { Run $Previous $quiet; Check (Test-Path "$perUser\AFD Gate.vst3") "the previous version is installed first" }

Run $Setup "$quiet `"/extracopy=$extra`""
foreach ($f in "$vst\$inner", "$extra\AFD Gate.vst3\$inner", "$app\AFD Gate.exe") { Check ((Test-Path $f) -and (Get-Item $f).VersionInfo.FileVersion -eq $Version) "$f is $Version" }
foreach ($f in "$app\README.txt", "$app\Notices\Third-party notices.txt", "$app\Notices\JUCE-LICENSE.txt", "$app\Notices\Inter-OFL.txt", $menu) { Check (Test-Path $f) "$f exists" }
Check ((Get-Content "$app\README.txt" -TotalCount 1) -eq "AFD Gate $Version") "the read-me carries the version"
Check (-not (Test-Path "$perUser\AFD Gate.vst3")) "the previous version is gone, so a DAW lists one copy"
Check (Test-Path "$perUser\Another product.vst3\file.txt") "other plug-ins are untouched"
$entry = Get-ItemProperty "HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{7B4C1E92-3F58-4A6D-9C11-4D72A0E5B310}_is1"
Check ($entry.DisplayName -eq "AFD Gate" -and $entry.DisplayVersion -eq $Version -and $entry.Publisher -eq "Amanorsac Studio" -and (Test-Path $entry.DisplayIcon)) "Apps lists the name, version, publisher and icon"

$p = Start-Process "$app\AFD Gate.exe" -PassThru
for ($i = 0; $i -lt 60 -and $p.MainWindowHandle -eq 0 -and -not $p.HasExited; $i++) { Start-Sleep -Milliseconds 500; $p.Refresh() }
Check ($p.MainWindowHandle -ne 0) "the application opens on a computer that never built it"
Start-Sleep 3; [void]$p.CloseMainWindow(); Check ($p.WaitForExit(20000) -and $p.ExitCode -eq 0) "and closes cleanly"

Run "$app\unins000.exe" $quiet; Start-Sleep 2
foreach ($f in $vst, "$extra\AFD Gate.vst3", $app, $menu) { Check (-not (Test-Path $f)) "uninstalling removes $f" }
Check ((Get-Content $preset) -eq "kept") "uninstalling keeps the buyer's presets"

Run $Setup "$quiet /COMPONENTS=vst3"
Check ((Test-Path $vst) -and -not (Test-Path "$app\AFD Gate.exe")) "the plug-in can be installed on its own"
Run "$app\unins000.exe" $quiet; Start-Sleep 2; Check (-not (Test-Path $vst)) "and removed again"
Run $Setup "$quiet /COMPONENTS=standalone"
Check ((Test-Path "$app\AFD Gate.exe") -and -not (Test-Path $vst)) "the application can be installed on its own"
Run "$app\unins000.exe" $quiet
Write-Output "$script:n installer checks passed"
