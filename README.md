# PSD + AI Thumbnail Explorer (Windows 10/11 x64)

Shows real thumbnails in File Explorer for **.psd** and **.ai** files.

| Format | How the thumbnail is made |
|---|---|
| PSD | 1) Photoshop's embedded preview (instant). 2) If missing / too small, decodes the merged image (Gray/RGB/CMYK, 8/16-bit, Raw/RLE) sub-sampled, so big files stay fast. |
| AI  | Illustrator files saved with **"Create PDF Compatible File"** are PDFs inside; page 1 is rendered with Windows' built-in `Windows.Data.Pdf` (no extra DLLs). |

Not supported: PSB, ZIP-compressed PSD, AI files saved without PDF compatibility (very old/PostScript-only) - Explorer just keeps the normal icon for those.

## Get the installer .exe

**Option A - local (Visual Studio 2022 "Desktop development with C++", CMake 3.20+, Inno Setup 6):**
Open "x64 Native Tools Command Prompt for VS 2022" in this folder and run `build.bat`.
Result: `dist\PSD_AI_Thumbnail_Explorer_Setup.exe`

**Option B - GitHub Actions (nothing to install):** push this folder to a GitHub repo,
open *Actions > build-installer*, download the `PSD_AI_Thumbnail_Explorer_Setup` artifact.

The installer needs no admin rights: it copies the DLL to
`%LOCALAPPDATA%\Programs\PsdAiThumbnailExplorer` and registers it for the current user.

## Without the installer
```bat
regsvr32 build\Release\PsdAiThumbnailProvider.dll        :: register
regsvr32 /u build\Release\PsdAiThumbnailProvider.dll     :: unregister
```
(`scripts\*.reg` are a manual alternative.)

## If thumbnails don't show
1. View > Large / Extra large icons.
2. Sign out/in or restart Explorer (it keeps the DLL loaded).
3. Clear the thumbnail cache: delete `%LOCALAPPDATA%\Microsoft\Windows\Explorer\thumbcache_*.db` (Explorer closed), or run Disk Cleanup > Thumbnails.
4. If Adobe or another handler owns `.psd`/`.ai`, check `HKEY_CLASSES_ROOT\.ai\ShellEx\{E357FCCD-A995-4576-B01F-234630154E96}` points to `{7B42D8A1-9F31-4E2A-916D-5B22408C1173}`.

## Tests
`tests/` has a portable test for the PSD composite decoder (generates raw/RLE/16-bit/gray/CMYK PSDs):
```
python3 tests/make_test_psds.py && g++ -std=c++17 -Isrc tests/psd_composite_test.cpp src/psd_composite.cpp -o t && ./t rgb_rle.psd 256
```

## Status
PSD decoder tested on Linux with generated files. The Windows parts (shell handler, registration, WIC) compile cleanly with MinGW, but the AI/PDF renderer (`pdf_render.cpp`, C++/WinRT) has **not been compiled or run** here - please build on Windows and report any error. For distribution outside your own PC, code-sign the DLL and installer to avoid SmartScreen warnings.
