#include "psd_composite.h"
#include <algorithm>
#include <cstring>

namespace {

uint32_t BE32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}
uint16_t BE16(const uint8_t* p) { return uint16_t((uint16_t(p[0]) << 8) | p[1]); }

bool UnPackBits(const uint8_t* in, size_t inLen, uint8_t* out, size_t outLen) {
    size_t i = 0, o = 0;
    while (o < outLen && i < inLen) {
        int n = static_cast<int8_t>(in[i++]);
        if (n >= 0) {
            size_t c = size_t(n) + 1;
            if (i + c > inLen) return false;
            size_t m = std::min(c, outLen - o);
            memcpy(out + o, in + i, m);
            o += m; i += c;
        } else if (n != -128) {
            size_t c = size_t(1 - n);
            if (i >= inLen) return false;
            size_t m = std::min(c, outLen - o);
            memset(out + o, in[i], m);
            o += m; i += 1;
        }
    }
    return o == outLen;
}

} // namespace

bool PsdDecodeComposite(PsdByteSource& src, uint32_t targetEdge, PsdBitmap& out) {
    if (targetEdge == 0) return false;

    uint8_t h[26];
    if (!src.ReadAt(0, h, sizeof(h))) return false;
    if (memcmp(h, "8BPS", 4) != 0 || BE16(h + 4) != 1) return false;   // PSB not supported

    const uint32_t channels = BE16(h + 12);
    const uint32_t height   = BE32(h + 14);
    const uint32_t width    = BE32(h + 18);
    const uint32_t depth    = BE16(h + 22);
    const uint32_t mode     = BE16(h + 24);

    if (width == 0 || height == 0 || width > 30000 || height > 30000) return false;
    if (depth != 8 && depth != 16) return false;
    uint32_t need;
    switch (mode) {
        case 1: need = 1; break;   // grayscale
        case 3: need = 3; break;   // RGB
        case 4: need = 4; break;   // CMYK
        default: return false;
    }
    if (channels < need) return false;

    // Skip: color mode data, image resources, layer & mask info.
    uint64_t pos = 26;
    for (int i = 0; i < 3; ++i) {
        uint8_t lb[4];
        if (!src.ReadAt(pos, lb, 4)) return false;
        pos += 4 + uint64_t(BE32(lb));
    }

    uint8_t cb[2];
    if (!src.ReadAt(pos, cb, 2)) return false;
    const uint32_t compression = BE16(cb);
    pos += 2;
    if (compression != 0 && compression != 1) return false;           // ZIP not supported

    const uint32_t bps = depth / 8;
    const size_t rowBytes = size_t(width) * bps;

    // RLE: table of per-row compressed sizes, channel-major.
    std::vector<uint64_t> rowOff;
    std::vector<uint32_t> rowLen;
    uint64_t rawStart = pos;
    if (compression == 1) {
        const uint64_t totalRows = uint64_t(channels) * height;
        const uint64_t dataStart = pos + totalRows * 2;
        std::vector<uint8_t> tbl(size_t(need) * height * 2);
        if (!src.ReadAt(pos, tbl.data(), tbl.size())) return false;
        rowOff.resize(size_t(need) * height);
        rowLen.resize(size_t(need) * height);
        uint64_t off = dataStart;
        for (size_t i = 0; i < rowOff.size(); ++i) {
            rowOff[i] = off;
            rowLen[i] = BE16(&tbl[i * 2]);
            off += rowLen[i];
        }
    }

    const uint32_t step = std::max<uint32_t>(1, std::max(width, height) / (targetEdge * 2));
    const uint32_t outW = (width + step - 1) / step;
    const uint32_t outH = (height + step - 1) / step;

    out.width = outW; out.height = outH;
    out.srcWidth = width; out.srcHeight = height;
    out.bgra.assign(size_t(outW) * outH * 4, 255);

    std::vector<std::vector<uint8_t>> rows(need, std::vector<uint8_t>(rowBytes));
    std::vector<uint8_t> comp;

    for (uint32_t oy = 0; oy < outH; ++oy) {
        const uint32_t y = oy * step;
        for (uint32_t c = 0; c < need; ++c) {
            if (compression == 0) {
                uint64_t off = rawStart + (uint64_t(c) * height + y) * rowBytes;
                if (!src.ReadAt(off, rows[c].data(), rowBytes)) return false;
            } else {
                size_t idx = size_t(c) * height + y;
                comp.resize(rowLen[idx]);
                if (!comp.empty() && !src.ReadAt(rowOff[idx], comp.data(), comp.size())) return false;
                if (!UnPackBits(comp.data(), comp.size(), rows[c].data(), rowBytes)) return false;
            }
        }
        uint8_t* dst = &out.bgra[size_t(oy) * outW * 4];
        for (uint32_t ox = 0; ox < outW; ++ox) {
            const size_t s = size_t(ox) * step * bps;   // high byte for 16-bit (big endian)
            uint8_t r, g, b;
            if (mode == 1) {
                r = g = b = rows[0][s];
            } else if (mode == 3) {
                r = rows[0][s]; g = rows[1][s]; b = rows[2][s];
            } else {
                // Photoshop stores CMYK inverted (255 = no ink).
                const unsigned k = rows[3][s];
                r = uint8_t(rows[0][s] * k / 255);
                g = uint8_t(rows[1][s] * k / 255);
                b = uint8_t(rows[2][s] * k / 255);
            }
            dst[ox * 4 + 0] = b;
            dst[ox * 4 + 1] = g;
            dst[ox * 4 + 2] = r;
            dst[ox * 4 + 3] = 255;
        }
    }
    return true;
}
