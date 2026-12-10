@echo off
setlocal
rem Resolve a caller-relative SDK path before changing to the repository root.
set "SDL2_OVERRIDE=%~f1"
set "SDL2_OVERRIDE_SET=%~1"
pushd "%~dp0"
if errorlevel 1 exit /b 1

rem Use the existing x64 MSVC development configuration. Assertions remain on.
where msbuild.exe >nul 2>&1
if errorlevel 1 (
  echo Open a Visual Studio Developer Command Prompt with Desktop development with C++ installed. 1>&2
  goto failed
)
set "SDL2DIR=%CD%\third_party\SDL2-2.28.2"
if not "%SDL2_OVERRIDE_SET%"=="" set "SDL2DIR=%SDL2_OVERRIDE%"
if not exist "%SDL2DIR%\include\SDL.h" goto missing_sdl
if not exist "%SDL2DIR%\lib\x64\SDL2.lib" goto missing_sdl
if not exist "%SDL2DIR%\lib\x64\SDL2.dll" goto missing_sdl

python tools\ast\check_windows_build.py
if errorlevel 1 goto failed

msbuild Zelda3.sln /m /t:Build /p:Configuration=Debug /p:Platform=x64 "/p:SDL2Dir=%SDL2DIR%" /verbosity:minimal
if errorlevel 1 goto failed
python tools\ast\check_windows_build.py --sdk "%SDL2DIR%"
if errorlevel 1 goto failed
echo Built bin\x64-Debug\zelda3.exe
echo See docs\ast\WINDOWS-DEVELOPMENT.md for private inputs and play commands.
popd
exit /b 0

:missing_sdl
echo Missing SDL2 Visual C++ development SDK in "%SDL2DIR%". 1>&2
echo Extract SDL2-devel-2.28.2-VC.zip there, or pass its directory as the first argument. 1>&2
:failed
popd
exit /b 1
