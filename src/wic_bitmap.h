#pragma once
#include <windows.h>
#include <thumbcache.h>
#include <cstdint>
#include <vector>

// Decode any WIC-supported image (JPEG, PNG, ...) and scale it down so its longest
// side is <= edge (never upscales). Optionally reports the source size.
HRESULT ImageBytesToHbitmap(const std::vector<BYTE>& bytes, UINT edge,
                            HBITMAP* bitmap, WTS_ALPHATYPE* alphaType,
                            UINT* srcWidth = nullptr, UINT* srcHeight = nullptr);

// Same, but from raw top-down 32-bit BGRA pixels.
HRESULT BgraToHbitmap(const uint8_t* pixels, UINT width, UINT height, UINT edge,
                      HBITMAP* bitmap, WTS_ALPHATYPE* alphaType);
