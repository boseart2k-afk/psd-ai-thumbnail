#pragma once
#include <windows.h>
#include <thumbcache.h>
#include <shobjidl.h>
#include <objidl.h>
#include <atomic>

class ThumbnailProvider final :
    public IThumbnailProvider,
    public IInitializeWithStream {
public:
    ThumbnailProvider();
    ~ThumbnailProvider();

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    HRESULT STDMETHODCALLTYPE Initialize(IStream* stream, DWORD mode) override;
    HRESULT STDMETHODCALLTYPE GetThumbnail(UINT edgeLength, HBITMAP* bitmap,
                                             WTS_ALPHATYPE* alphaType) override;

private:
    std::atomic<ULONG> refs_;
    IStream* stream_;
};
