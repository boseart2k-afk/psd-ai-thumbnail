#include "psd_preview.h"
#include <algorithm>
#include <cstdint>

static bool ReadExact(IStream* s, void* out, ULONG n) {
    ULONG got = 0;
    return SUCCEEDED(s->Read(out, n, &got)) && got == n;
}
static bool Skip(IStream* s, ULONGLONG n) {
    LARGE_INTEGER move{};
    move.QuadPart = static_cast<LONGLONG>(n);
    return SUCCEEDED(s->Seek(move, STREAM_SEEK_CUR, nullptr));
}
static uint32_t BE32(const BYTE* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}
static uint16_t BE16(const BYTE* p) {
    return (uint16_t(p[0]) << 8) | uint16_t(p[1]);
}

HRESULT ExtractPsdThumbnailJpeg(IStream* stream, std::vector<BYTE>& jpeg) {
    if (!stream) return E_INVALIDARG;
    LARGE_INTEGER zero{};
    HRESULT hr = stream->Seek(zero, STREAM_SEEK_SET, nullptr);
    if (FAILED(hr)) return hr;

    BYTE header[26];
    if (!ReadExact(stream, header, sizeof(header))) return E_FAIL;
    if (memcmp(header, "8BPS", 4) != 0 || BE16(header + 4) != 1)
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    BYTE lenBuf[4];
    // Color mode data section length
    if (!ReadExact(stream, lenBuf, 4)) return E_FAIL;
    if (!Skip(stream, BE32(lenBuf))) return E_FAIL;

    // Image resources section length
    if (!ReadExact(stream, lenBuf, 4)) return E_FAIL;
    uint32_t remaining = BE32(lenBuf);
    while (remaining >= 12) {
        BYTE blockHeader[6];
        if (!ReadExact(stream, blockHeader, 6)) return E_FAIL;
        remaining -= 6;
        if (memcmp(blockHeader, "8BIM", 4) != 0)
            return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

        uint16_t resourceId = BE16(blockHeader + 4);
        BYTE nameLen = 0;
        if (!ReadExact(stream, &nameLen, 1)) return E_FAIL;
        remaining -= 1;
        ULONGLONG nameField = 1 + nameLen;
        if ((nameField & 1) != 0) ++nameField; // Pascal string padded to even
        if (nameField > remaining || !Skip(stream, nameField - 1)) return E_FAIL;
        remaining -= static_cast<uint32_t>(nameField - 1);

        BYTE sizeBuf[4];
        if (!ReadExact(stream, sizeBuf, 4)) return E_FAIL;
        remaining -= 4;
        uint32_t dataSize = BE32(sizeBuf);
        uint32_t paddedSize = dataSize + (dataSize & 1);
        if (paddedSize > remaining) return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

        if (resourceId == 1036 && dataSize >= 4 && dataSize < 64u * 1024u * 1024u) {
            std::vector<BYTE> data(dataSize);
            if (!ReadExact(stream, data.data(), dataSize)) return E_FAIL;
            if (dataSize >= 28) {
                // Photoshop thumbnail resource header: format, width, height,
                // rowBytes, totalSize, compressedSize, bits, planes; JPEG is format 1.
                uint32_t format = BE32(data.data());
                if (format == 1) {
                    uint32_t compressed = BE32(data.data() + 20);
                    if (compressed > 0 && compressed <= dataSize - 28) {
                        jpeg.assign(data.begin() + 28, data.begin() + 28 + compressed);
                        return S_OK;
                    }
                }
            }
            if (paddedSize > dataSize && !Skip(stream, 1)) return E_FAIL;
            remaining -= paddedSize;
        } else {
            if (!Skip(stream, paddedSize)) return E_FAIL;
            remaining -= paddedSize;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}
