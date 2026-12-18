#pragma once
#include <windows.h>
#include <objidl.h>
#include <vector>

// Reads Photoshop Image Resource Block 1036 (thumbnail) and returns its JPEG bytes.
// Returns HRESULT_FROM_WIN32(ERROR_NOT_FOUND) if the PSD has no embedded JPEG thumbnail.
HRESULT ExtractPsdThumbnailJpeg(IStream* stream, std::vector<BYTE>& jpeg);
