@echo off
setlocal
if not defined UE58_ROOT set "UE58_ROOT=%ProgramFiles%\Epic Games\UE_5.8"
set "LabEditor=%UE58_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%LabEditor%" goto missing
if not exist "%~dp0Binaries\Win64\UnrealEditor-PhysiologyLab.dll" goto missing
if not exist "%~dp0Content\Lab\M_InjuryOverlay.uasset" goto missing
if not exist "%~dp0Content\Characters\Mannequins\Meshes\SKM_Quinn_Simple.uasset" goto missing
set "MonitorRole="
if /I "%~1"=="learner" set "MonitorRole=-LabLearner -LabRole=3"
if /I "%~1"=="instructor" set "MonitorRole=-LabInstructor -LabRole=3"
start "Physiology Lab" "%LabEditor%" "%~dp0PhysiologyLab.uproject" -game -windowed -ResX=1280 -ResY=800 -ForceRes -NoSplash -nosound -NoLiveCoding %MonitorRole%
exit /b 0
:missing
echo Check UE58_ROOT and run Setup PhysiologyLab.cmd first.
pause
exit /b 1
