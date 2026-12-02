# Builds the editor target and runs the Juked.Movement automation tests.
# Usage: powershell -ExecutionPolicy Bypass -File Scripts\build_and_test.ps1 [-SkipBuild] [-PythonScript <path>]
param(
	[switch]$SkipBuild,
	[string]$PythonScript = ""
)

$ErrorActionPreference = "Stop"
$Engine = "C:\Program Files\Epic Games\UE_5.9"
$Project = Join-Path $PSScriptRoot "..\Juked.uproject" | Resolve-Path
$Saved = Join-Path $PSScriptRoot "..\Saved" | Resolve-Path
$Editor = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"

if (-not $SkipBuild) {
	& (Join-Path $Engine "Engine\Build\BatchFiles\Build.bat") JukedEditor Win64 Development "-Project=$Project" -WaitMutex -NoHotReload *> "$Saved\build.log"
	$code = $LASTEXITCODE
	Select-String -Path "$Saved\build.log" -Pattern "error|warning C|Result:" | ForEach-Object { $_.Line } | Set-Content "$Saved\build_summary.txt"
	"build exit: $code" | Add-Content "$Saved\build_summary.txt"
	if ($code -ne 0) { Write-Output "BUILD FAILED"; exit $code }
}

if ($PythonScript) {
	& $Editor "$Project" -run=pythonscript "-script=$PythonScript" -unattended -nosplash -stdout *> "$Saved\python.log"
	Select-String -Path "$Saved\python.log" -Pattern "LogPython|Error" | ForEach-Object { $_.Line } | Set-Content "$Saved\python_summary.txt"
}

& $Editor "$Project" "-ExecCmds=Automation RunTests Juked.Movement; Quit" -unattended -nullrhi -nosplash -NoSound -stdout *> "$Saved\test_run.txt"
Select-String -Path "$Saved\test_run.txt" -Pattern "Test Completed|Found \d+ automation|LogAutomationController: Error|Expected|Info:|Fatal" | ForEach-Object { $_.Line } | Set-Content "$Saved\test_summary.txt"
Write-Output "DONE"
