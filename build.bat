@echo off
REM Run from "x64 Native Tools Command Prompt for VS 2022" in this folder.
cmake -S . -B build -A x64 || exit /b 1
cmake --build build --config Release || exit /b 1

set ISCC="%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if exist %ISCC% (
  %ISCC% installer\setup.iss || exit /b 1
  echo.
  echo Installer: dist\PSD_AI_Thumbnail_Explorer_Setup.exe
) else (
  echo.
  echo DLL built: build\Release\PsdAiThumbnailProvider.dll
  echo Install Inno Setup 6 ^(https://jrsoftware.org/isinfo.php^) and re-run to get the installer .exe
)
