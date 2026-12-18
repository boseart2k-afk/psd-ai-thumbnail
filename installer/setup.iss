; Inno Setup script - builds PSD_AI_Thumbnail_Explorer_Setup.exe
; Build the DLL first:  cmake -S . -B build -A x64 && cmake --build build --config Release

#define AppName "PSD + AI Thumbnail Explorer"
#define AppVersion "2.0"

[Setup]
AppId={{7B42D8A1-9F31-4E2A-916D-5B22408C1173}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=PSD AI Thumbnail Explorer
DefaultDirName={localappdata}\Programs\PsdAiThumbnailExplorer
DisableProgramGroupPage=yes
DisableDirPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
OutputDir=..\dist
OutputBaseFilename=PSD_AI_Thumbnail_Explorer_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#AppName}

[Files]
; regserver = calls DllRegisterServer on install and DllUnregisterServer on uninstall.
; restartreplace = if Explorer still has the old DLL loaded, replace it after next restart.
Source: "..\build\Release\PsdAiThumbnailProvider.dll"; DestDir: "{app}"; \
  Flags: ignoreversion 64bit regserver restartreplace uninsrestartdelete

[Run]
; Refresh Explorer's icon/thumbnail view.
Filename: "{sys}\ie4uinit.exe"; Parameters: "-show"; Flags: runhidden nowait skipifdoesntexist

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssDone then
    MsgBox('Installed. If thumbnails do not appear immediately, sign out and back in ' +
           '(or restart Explorer) and use View > Large / Extra large icons.',
           mbInformation, MB_OK);
end;
