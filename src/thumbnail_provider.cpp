#include "provider.h"
#include "psd_preview.h"
#include "psd_composite.h"
#include "pdf_render.h"
#include "wic_bitmap.h"
#include <new>
#include <cstring>

ThumbnailProvider::ThumbnailProvider() : refs_(1), stream_(nullptr) {}
ThumbnailProvider::~ThumbnailProvider() { if (stream_) stream_->Release(); }

HRESULT STDMETHODCALLTYPE ThumbnailProvider::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_IThumbnailProvider)
        *ppv = static_cast<IThumbnailProvider*>(this);
    else if (riid == IID_IInitializeWithStream)
        *ppv = static_cast<IInitializeWithStream*>(this);
    else return E_NOINTERFACE;
    AddRef();
    return S_OK;
}
ULONG STDMETHODCALLTYPE ThumbnailProvider::AddRef() { return ++refs_; }
ULONG STDMETHODCALLTYPE ThumbnailProvider::Release() {
    ULONG n = --refs_;
    if (!n) delete this;
    return n;
}
HRESULT STDMETHODCALLTYPE ThumbnailProvider::Initialize(IStream* stream, DWORD) {
    if (!stream) return E_INVALIDARG;
    if (stream_) return HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED);
    stream_ = stream;
    stream_->AddRef();
    return S_OK;
}

namespace {

// Random-access adapter so the portable PSD decoder can read from a shell IStream.
class StreamSource final : public PsdByteSource {
    IStream* s_;
public:
    explicit StreamSource(IStream* s) : s_(s) {}
    bool ReadAt(uint64_t offset, void* dst, size_t n) override {
        LARGE_INTEGER pos;
        pos.QuadPart = static_cast<LONGLONG>(offset);
        if (FAILED(s_->Seek(pos, STREAM_SEEK_SET, nullptr))) return false;
        BYTE* p = static_cast<BYTE*>(dst);
        while (n > 0) {
            ULONG want = n > (1u << 24) ? (1u << 24) : static_cast<ULONG>(n);
            ULONG got = 0;
            if (FAILED(s_->Read(p, want, &got)) || got == 0) return false;
            p += got; n -= got;
        }
        return true;
    }
};

enum class FileKind { Unknown, Psd, Ai };

// Detect by content: the shell gives us a stream, not a file name.
FileKind Sniff(IStream* s) {
    LARGE_INTEGER zero{};
    if (FAILED(s->Seek(zero, STREAM_SEEK_SET, nullptr))) return FileKind::Unknown;
    BYTE buf[1024];
    ULONG got = 0;
    if (FAILED(s->Read(buf, sizeof(buf), &got)) || got < 5) return FileKind::Unknown;
    if (memcmp(buf, "8BPS", 4) == 0) return FileKind::Psd;
    for (ULONG i = 0; i + 5 <= got; ++i)
        if (memcmp(buf + i, "%PDF-", 5) == 0) return FileKind::Ai;   // PDF-compatible Illustrator file
    return FileKind::Unknown;
}

HRESULT PsdThumbnail(IStream* stream, UINT edge, HBITMAP* bitmap, WTS_ALPHATYPE* alpha) {
    // 1) Photoshop's embedded preview: instant.
    HBITMAP embedded = nullptr;
    WTS_ALPHATYPE embeddedAlpha = WTSAT_RGB;
    UINT srcW = 0, srcH = 0;
    std::vector<BYTE> jpeg;
    HRESULT hrEmbedded = ExtractPsdThumbnailJpeg(stream, jpeg);
    if (SUCCEEDED(hrEmbedded))
        hrEmbedded = ImageBytesToHbitmap(jpeg, edge, &embedded, &embeddedAlpha, &srcW, &srcH);

    if (SUCCEEDED(hrEmbedded) && (srcW >= edge || srcH >= edge)) {
        *bitmap = embedded; *alpha = embeddedAlpha;
        return S_OK;
    }

    // 2) No preview (or too small for this icon size): decode the merged image.
    StreamSource src(stream);
    PsdBitmap composite;
    if (PsdDecodeComposite(src, edge, composite)) {
        HBITMAP big = nullptr;
        WTS_ALPHATYPE bigAlpha = WTSAT_RGB;
        if (SUCCEEDED(BgraToHbitmap(composite.bgra.data(), composite.width, composite.height,
                                    edge, &big, &bigAlpha))) {
            if (embedded) DeleteObject(embedded);
            *bitmap = big; *alpha = bigAlpha;
            return S_OK;
        }
    }

    // 3) Fall back to the small embedded preview if we have one.
    if (SUCCEEDED(hrEmbedded)) {
        *bitmap = embedded; *alpha = embeddedAlpha;
        return S_OK;
    }
    return FAILED(hrEmbedded) ? hrEmbedded : E_FAIL;
}

HRESULT AiThumbnail(IStream* stream, UINT edge, HBITMAP* bitmap, WTS_ALPHATYPE* alpha) {
    std::vector<BYTE> png;
    HRESULT hr = RenderPdfFirstPagePng(stream, edge, png);
    if (FAILED(hr)) return hr;
    return ImageBytesToHbitmap(png, edge, bitmap, alpha);
}

} // namespace

HRESULT STDMETHODCALLTYPE ThumbnailProvider::GetThumbnail(UINT edgeLength, HBITMAP* bitmap,
                                                            WTS_ALPHATYPE* alphaType) {
    if (!bitmap || !alphaType) return E_POINTER;
    *bitmap = nullptr;
    *alphaType = WTSAT_RGB;
    if (!stream_) return E_UNEXPECTED;
    if (edgeLength == 0) return E_INVALIDARG;

    try {
        switch (Sniff(stream_)) {
            case FileKind::Psd: return PsdThumbnail(stream_, edgeLength, bitmap, alphaType);
            case FileKind::Ai:  return AiThumbnail(stream_, edgeLength, bitmap, alphaType);
            default:            return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
        }
    } catch (...) {
        return E_FAIL;   // never let a C++ exception escape into Explorer
    }
}
