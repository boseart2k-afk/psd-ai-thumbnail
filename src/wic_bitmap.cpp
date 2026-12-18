#include "wic_bitmap.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <cstring>

using Microsoft::WRL::ComPtr;

static HRESULT SourceToHbitmap(IWICImagingFactory* factory, IWICBitmapSource* frame,
                               UINT edge, HBITMAP* bitmap, WTS_ALPHATYPE* alphaType) {
    UINT width = 0, height = 0;
    HRESULT hr = frame->GetSize(&width, &height);
    if (FAILED(hr)) return hr;
    if (!width || !height || !edge) return E_FAIL;

    double scale = (double)edge / (double)((width > height) ? width : height);
    if (scale > 1.0) scale = 1.0;
    UINT outW = (UINT)(width * scale);
    UINT outH = (UINT)(height * scale);
    if (outW < 1) outW = 1;
    if (outH < 1) outH = 1;

    ComPtr<IWICBitmapSource> source;
    if (outW != width || outH != height) {
        ComPtr<IWICBitmapScaler> scaler;
        hr = factory->CreateBitmapScaler(&scaler);
        if (FAILED(hr)) return hr;
        hr = scaler->Initialize(frame, outW, outH, WICBitmapInterpolationModeFant);
        if (FAILED(hr)) return hr;
        source = scaler;
    } else {
        source = frame;
    }

    ComPtr<IWICFormatConverter> converter;
    hr = factory->CreateFormatConverter(&converter);
    if (FAILED(hr)) return hr;
    hr = converter->Initialize(source.Get(), GUID_WICPixelFormat32bppBGRA,
        WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) return hr;

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = (LONG)outW;
    bi.bmiHeader.biHeight = -(LONG)outH;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HDC dc = GetDC(nullptr);
    HBITMAP hbmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    if (!hbmp || !bits) return E_OUTOFMEMORY;

    hr = converter->CopyPixels(nullptr, outW * 4, outW * outH * 4, static_cast<BYTE*>(bits));
    if (FAILED(hr)) { DeleteObject(hbmp); return hr; }

    // Our sources are opaque (PSD previews / PDF page on white): force alpha = 255.
    BYTE* p = static_cast<BYTE*>(bits);
    for (size_t i = 0, n = (size_t)outW * outH; i < n; ++i) p[i * 4 + 3] = 255;

    *bitmap = hbmp;
    *alphaType = WTSAT_RGB;
    return S_OK;
}

HRESULT ImageBytesToHbitmap(const std::vector<BYTE>& bytes, UINT edge,
                            HBITMAP* bitmap, WTS_ALPHATYPE* alphaType,
                            UINT* srcWidth, UINT* srcHeight) {
    if (!bitmap || !alphaType || bytes.empty()) return E_INVALIDARG;
    *bitmap = nullptr;
    *alphaType = WTSAT_RGB;

    ComPtr<IWICImagingFactory> factory;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
        CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    if (FAILED(hr)) return hr;

    ComPtr<IWICStream> stream;
    hr = factory->CreateStream(&stream);
    if (FAILED(hr)) return hr;
    hr = stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data()), (DWORD)bytes.size());
    if (FAILED(hr)) return hr;

    ComPtr<IWICBitmapDecoder> decoder;
    hr = factory->CreateDecoderFromStream(stream.Get(), nullptr,
        WICDecodeMetadataCacheOnDemand, &decoder);
    if (FAILED(hr)) return hr;

    ComPtr<IWICBitmapFrameDecode> frame;
    hr = decoder->GetFrame(0, &frame);
    if (FAILED(hr)) return hr;

    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    if (srcWidth) *srcWidth = w;
    if (srcHeight) *srcHeight = h;

    return SourceToHbitmap(factory.Get(), frame.Get(), edge, bitmap, alphaType);
}

HRESULT BgraToHbitmap(const uint8_t* pixels, UINT width, UINT height, UINT edge,
                      HBITMAP* bitmap, WTS_ALPHATYPE* alphaType) {
    if (!pixels || !width || !height || !bitmap || !alphaType) return E_INVALIDARG;
    *bitmap = nullptr;
    *alphaType = WTSAT_RGB;

    ComPtr<IWICImagingFactory> factory;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
        CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    if (FAILED(hr)) return hr;

    ComPtr<IWICBitmap> wicBitmap;
    hr = factory->CreateBitmapFromMemory(width, height, GUID_WICPixelFormat32bppBGRA,
        width * 4, width * height * 4, const_cast<BYTE*>(pixels), &wicBitmap);
    if (FAILED(hr)) return hr;

    return SourceToHbitmap(factory.Get(), wicBitmap.Get(), edge, bitmap, alphaType);
}
