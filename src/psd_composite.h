#pragma once
// Portable (no Windows dependency) decoder for the merged/composite image of a PSD.
// Used when the PSD has no embedded JPEG thumbnail, or the embedded one is too small.
#include <cstddef>
#include <cstdint>
#include <vector>

struct PsdByteSource {
    virtual ~PsdByteSource() = default;
    virtual bool ReadAt(uint64_t offset, void* dst, size_t n) = 0;
};

struct PsdBitmap {
    uint32_t width = 0, height = 0;          // decoded (already sub-sampled) size
    uint32_t srcWidth = 0, srcHeight = 0;    // original document size
    std::vector<uint8_t> bgra;               // width*height*4, alpha = 255
};

// Supports PSD (version 1), 8/16-bit, Grayscale / RGB / CMYK, Raw or RLE compression.
// Only every Nth row/column is decoded, so huge files stay fast and light.
// Result is roughly 2x targetEdge on its longest side (or full size if smaller).
bool PsdDecodeComposite(PsdByteSource& src, uint32_t targetEdge, PsdBitmap& out);
