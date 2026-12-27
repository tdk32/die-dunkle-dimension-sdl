@echo off
rem Stellt Compiler, CMake und Ninja aus Visual Studio bereit und fuehrt den Rest der Zeile damit aus.
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
if not defined VSCMD_VER for /f "usebackq tokens=*" %%i in (`vswhere -latest -property installationPath`) do (
    call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
    set "DDD_VS=%%i"
)
set "PATH=%DDD_VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%DDD_VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
%*
