@echo off
rem Builds bin\AtomicsVoxelEngine.exe with MSVC (Visual Studio 2022 Build Tools). Release, AVX (Ivy Bridge+), fast float.
setlocal enabledelayedexpansion
cd /d "%~dp0"
set VCVARS=
for %%E in (BuildTools Community Professional Enterprise) do (
  if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvars64.bat" set VCVARS="%ProgramFiles(x86)%\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvars64.bat"
  if exist "%ProgramFiles%\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvars64.bat" set VCVARS="%ProgramFiles%\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvars64.bat"
)
if not defined VCVARS ( echo Visual Studio 2022 C++ build tools not found. & exit /b 1 )
call %VCVARS% >nul
if not exist bin mkdir bin
if not exist obj mkdir obj
rem The planet (beach\): its shaders are compiled with the Vulkan SDK and put inside the program. -O0: the driver does the real
rem optimizing when the game starts; -O here only took minutes.
if not defined VULKAN_SDK ( echo Vulkan SDK not found. & exit /b 1 )
> obj\shaders.h echo #pragma once
>> obj\shaders.h echo #include ^<cstdint^>
>> obj\shaders.h echo namespace spv {
for %%F in (beach\shaders\*.comp beach\shaders\*.vert beach\shaders\*.frag) do (
  "%VULKAN_SDK%\Bin\glslc.exe" --target-env=vulkan1.3 -O0 -I beach\shaders -mfmt=c "%%F" -o "obj\%%~nxF.inc" || set BAD=1
  set N=%%~nF_%%~xF
  set N=!N:_.=_!
  >> obj\shaders.h echo inline constexpr uint32_t !N![] =
  >> obj\shaders.h echo #include "%%~nxF.inc"
  >> obj\shaders.h echo ;
)
>> obj\shaders.h echo }
if defined BAD ( echo A beach shader has an error. & exit /b 1 )
cl /nologo /c /O2 /std:c++20 /EHsc /W3 /fp:fast /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I obj /I sandbox /I dlss /I "%VULKAN_SDK%\Include" /Foobj\ beach\beachmap.cpp || exit /b 1
rem the pictures behind the start menu
rc /nologo /fo obj\menu.res menu\menu.rc || exit /b 1
rem The headless sandbox module: pure C++ (no Vulkan or window dependency), used by the bridge in beach\sandbox.inc
for %%F in (sandbox\adapter.cpp sandbox\edit_store.cpp sandbox\geology.cpp sandbox\interaction.cpp sandbox\inventory.cpp sandbox\raycast.cpp sandbox\recipes.cpp) do (
  cl /nologo /c /O2 /std:c++20 /EHsc /W3 /fp:fast /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I sandbox /Foobj\ "%%F" || exit /b 1
)
cl /nologo /O2 /Oi /GL /arch:AVX /fp:fast /std:c++17 /EHsc /MP /W3 /wd4244 /wd4267 /wd4305 /wd4996 /DNDEBUG /Foobj\ ^
   src\main.cpp src\glload.cpp obj\beachmap.obj obj\menu.res ^
   obj\adapter.obj obj\edit_store.obj obj\geology.obj obj\interaction.obj obj\inventory.obj obj\raycast.obj obj\recipes.obj ^
   /Fe:bin\AtomicsVoxelEngine.exe /link /LTCG /SUBSYSTEM:WINDOWS /LIBPATH:"%VULKAN_SDK%\Lib" /LIBPATH:dlss /DELAYLOAD:vulkan-1.dll winmm.lib nvsdk_ngx_s.lib advapi32.lib user32.lib shell32.lib ole32.lib
if errorlevel 1 exit /b 1
rem NVIDIA DLSS is looked for next to the program
copy /y dlss\nvngx_dlss.dll bin\ >nul
exit /b %errorlevel%
