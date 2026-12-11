@echo off
REM Sorts the one-shots in this folder into Constellation categories and detects their pitch.
REM Your originals are copied, never moved. Result: "Constellation Samples" next to this folder.
cd /d "%~dp0"
python organize_one_shots.py "%~dp0." "%~dp0..\Constellation Samples"
if errorlevel 1 py organize_one_shots.py "%~dp0." "%~dp0..\Constellation Samples"
pause
