#include "pdf_render.h"
#include <unknwn.h>
#include <shcore.h>
#include <shlwapi.h>
#include <algorithm>
#include <thread>
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.Data.Pdf.h>

using namespace winrt;
using namespace winrt::Windows::Data::Pdf;
using namespace winrt::Windows::Storage::Streams;

static HRESULT RenderImpl(const std::vector<BYTE>& file, UINT edge, std::vector<BYTE>& png) {
    // Private in-memory IStream created on this thread, wrapped as a WinRT stream.
    com_ptr<IStream> mem;
    mem.attach(SHCreateMemStream(file.data(), static_cast<UINT>(file.size())));
    if (!mem) return E_OUTOFMEMORY;
    IRandomAccessStream ras{ nullptr };
    check_hresult(CreateRandomAccessStreamOverStream(
        mem.get(), BSOS_DEFAULT, guid_of<IRandomAccessStream>(), put_abi(ras)));

    PdfDocument doc = PdfDocument::LoadFromStreamAsync(ras).get();
    if (doc.PageCount() == 0) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    PdfPage page = doc.GetPage(0);
    auto size = page.Size();
    if (size.Width <= 0 || size.Height <= 0) return E_FAIL;

    double longest = size.Width > size.Height ? size.Width : size.Height;
    double scale = (double)edge / longest;
    UINT w = (UINT)(size.Width * scale + 0.5);
    UINT h = (UINT)(size.Height * scale + 0.5);
    if (w < 1) w = 1;
    if (h < 1) h = 1;

    PdfPageRenderOptions options;
    options.DestinationWidth(w);
    options.DestinationHeight(h);
    options.BackgroundColor(Windows::UI::Colors::White());

    InMemoryRandomAccessStream out;
    page.RenderToStreamAsync(out, options).get();

    const uint32_t total = static_cast<uint32_t>(out.Size());
    if (total == 0) return E_FAIL;
    DataReader reader(out.GetInputStreamAt(0));
    reader.LoadAsync(total).get();
    png.resize(total);
    reader.ReadBytes(array_view<uint8_t>(png.data(), png.data() + png.size()));
    return S_OK;
}

static HRESULT ReadWholeStream(IStream* stream, std::vector<BYTE>& data) {
    const ULONGLONG kMaxBytes = 300ull * 1024 * 1024;
    STATSTG st{};
    HRESULT hr = stream->Stat(&st, STATFLAG_NONAME);
    if (FAILED(hr)) return hr;
    if (st.cbSize.QuadPart == 0 || st.cbSize.QuadPart > kMaxBytes) return E_FAIL;
    LARGE_INTEGER zero{};
    hr = stream->Seek(zero, STREAM_SEEK_SET, nullptr);
    if (FAILED(hr)) return hr;
    data.resize(static_cast<size_t>(st.cbSize.QuadPart));
    size_t done = 0;
    while (done < data.size()) {
        ULONG got = 0;
        ULONG want = static_cast<ULONG>(std::min<size_t>(data.size() - done, 1u << 20));
        hr = stream->Read(data.data() + done, want, &got);
        if (FAILED(hr) || got == 0) return FAILED(hr) ? hr : E_FAIL;
        done += got;
    }
    return S_OK;
}

HRESULT RenderPdfFirstPagePng(IStream* stream, UINT edge, std::vector<BYTE>& png) {
    if (!stream || !edge) return E_INVALIDARG;
    png.clear();

    // Copy on the calling thread: shell streams must not be touched from other apartments.
    std::vector<BYTE> file;
    HRESULT hr = ReadWholeStream(stream, file);
    if (FAILED(hr)) return hr;

    // Dedicated MTA thread so blocking .get() calls are always legal,
    // whatever apartment the shell calls us from.
    HRESULT result = E_FAIL;
    std::thread worker([&] {
        try {
            init_apartment(apartment_type::multi_threaded);
            try { result = RenderImpl(file, edge, png); }
            catch (hresult_error const& e) { result = e.code(); }
            catch (...) { result = E_FAIL; }
            uninit_apartment();
        } catch (...) { result = E_FAIL; }
    });
    worker.join();
    return result;
}
