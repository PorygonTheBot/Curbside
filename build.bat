@echo off
rem Build Curbside for Windows with Visual Studio 2022 or its Build Tools.
rem
rem   build           release build  -> Curbside.exe, CurbsideCLI.exe
rem   build test      release build, then the 155 simulation checks
rem   build smoke     release build, then the GPU integration check
rem   build run       release build, then start the game
rem   build debug     unoptimised build with debug info -> build\windows-debug\
rem   build clean     remove the Windows build outputs
setlocal
cd /d "%~dp0"
set "ACTION=%~1"
set "CONFIG=Release"
set "DIR=build\windows"
set "BIN=."
if /i "%ACTION%"=="clean" goto :clean
if /i "%ACTION%"=="debug" (
    set "CONFIG=Debug"
    set "DIR=build\windows-debug"
    set "BIN=build\windows-debug"
)

rem Use the compiler already on PATH (a Developer Command Prompt), else find one.
where cl >nul 2>nul && goto :haveCompiler
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :noCompiler
set "VSDIR="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto :noCompiler
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || goto :noCompiler
:haveCompiler

where cmake >nul 2>nul || (
    echo CMake was not found. Add the "C++ CMake tools for Windows" component in the Visual Studio Installer.
    exit /b 1
)
set "GENERATOR=Ninja"
where ninja >nul 2>nul || set "GENERATOR=NMake Makefiles"
if not exist "%DIR%\CMakeCache.txt" (
    cmake -S . -B "%DIR%" -G "%GENERATOR%" -DCMAKE_BUILD_TYPE=%CONFIG% || exit /b 1
)
cmake --build "%DIR%" || exit /b 1

if /i "%ACTION%"=="test" "%BIN%\CurbsideCLI.exe" --test
if /i "%ACTION%"=="smoke" "%BIN%\CurbsideCLI.exe" --smoke
if /i "%ACTION%"=="run" start "" "%BIN%\Curbside.exe"
exit /b %ERRORLEVEL%

:clean
if exist build\windows rmdir /s /q build\windows
if exist build\windows-debug rmdir /s /q build\windows-debug
del /q Curbside.exe CurbsideCLI.exe 2>nul
exit /b 0

:noCompiler
echo Visual Studio 2022 with "Desktop development with C++" (or the Build Tools) is required.
echo https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio-2022
exit /b 1
