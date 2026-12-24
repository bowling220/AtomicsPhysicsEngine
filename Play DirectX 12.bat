@echo off
rem Starts Atomics Physics Engine with DirectX 12, whatever the settings say
if not exist "%~dp0native\bin\AtomicsVoxelEngine.exe" (
  echo The game is not here. Unzip the whole folder first, then start this file again.
  pause
  exit /b 1
)
start "" /d "%~dp0native\bin" "%~dp0native\bin\AtomicsVoxelEngine.exe" --dx12 %*
