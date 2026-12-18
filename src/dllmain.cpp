#include "provider.h"
#include <shlobj.h>
#include <new>
#include <string>

static HMODULE g_module = nullptr;
static long g_objects = 0;

static const CLSID CLSID_PsdAiThumbnailProvider =
{ 0x7b42d8a1, 0x9f31, 0x4e2a, { 0x91, 0x6d, 0x5b, 0x22, 0x40, 0x8c, 0x11, 0x73 } };

class ClassFactory final : public IClassFactory {
    std::atomic<ULONG> refs_{1};
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IClassFactory) *ppv = this;
        else return E_NOINTERFACE;
        AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG n = --refs_; if (!n) delete this; return n;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID riid, void** ppv) override {
        if (outer) return CLASS_E_NOAGGREGATION;
        auto* obj = new (std::nothrow) ThumbnailProvider();
        if (!obj) return E_OUTOFMEMORY;
        HRESULT hr = obj->QueryInterface(riid, ppv);
        obj->Release();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override { return S_OK; }
};

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}

extern "C" HRESULT __declspec(dllexport) WINAPI DllGetClassObject(
    REFCLSID clsid, REFIID riid, void** ppv) {
    if (clsid != CLSID_PsdAiThumbnailProvider) return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory = new (std::nothrow) ClassFactory();
    if (!factory) return E_OUTOFMEMORY;
    HRESULT hr = factory->QueryInterface(riid, ppv);
    factory->Release();
    return hr;
}
extern "C" HRESULT __declspec(dllexport) WINAPI DllCanUnloadNow() {
    return S_FALSE; // Keep the in-process handler loaded; production version will track locks.
}

// ---- Self-registration (per user, HKCU) -------------------------------------------
// regsvr32 /s PsdAiThumbnailProvider.dll      -> register
// regsvr32 /s /u PsdAiThumbnailProvider.dll   -> unregister
// The installer calls these too, so no admin rights are needed.

static const wchar_t kClsidStr[]      = L"{7B42D8A1-9F31-4E2A-916D-5B22408C1173}";
static const wchar_t kThumbHandlerId[] = L"{E357FCCD-A995-4576-B01F-234630154E96}"; // IThumbnailProvider
static const wchar_t* const kExtensions[] = { L".psd", L".ai" };

static HRESULT SetString(const std::wstring& subKey, const wchar_t* valueName, const std::wstring& value) {
    LSTATUS rc = RegSetKeyValueW(HKEY_CURRENT_USER, subKey.c_str(), valueName, REG_SZ,
        value.c_str(), static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    return HRESULT_FROM_WIN32(rc);
}

static void DeleteTree(const std::wstring& subKey) {
    RegDeleteTreeW(HKEY_CURRENT_USER, subKey.c_str());   // missing key is fine
}

extern "C" HRESULT __declspec(dllexport) WINAPI DllRegisterServer() {
    wchar_t path[MAX_PATH] = {};
    if (!GetModuleFileNameW(g_module, path, MAX_PATH)) return HRESULT_FROM_WIN32(GetLastError());

    const std::wstring clsidKey = std::wstring(L"Software\\Classes\\CLSID\\") + kClsidStr;
    HRESULT hr = SetString(clsidKey, nullptr, L"PSD + AI Thumbnail Provider");
    if (SUCCEEDED(hr)) hr = SetString(clsidKey + L"\\InprocServer32", nullptr, path);
    if (SUCCEEDED(hr)) hr = SetString(clsidKey + L"\\InprocServer32", L"ThreadingModel", L"Apartment");
    for (const wchar_t* ext : kExtensions) {
        if (FAILED(hr)) break;
        std::wstring key = std::wstring(L"Software\\Classes\\") + ext + L"\\ShellEx\\" + kThumbHandlerId;
        hr = SetString(key, nullptr, kClsidStr);
    }
    if (SUCCEEDED(hr)) SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return hr;
}

extern "C" HRESULT __declspec(dllexport) WINAPI DllUnregisterServer() {
    for (const wchar_t* ext : kExtensions)
        DeleteTree(std::wstring(L"Software\\Classes\\") + ext + L"\\ShellEx\\" + kThumbHandlerId);
    DeleteTree(std::wstring(L"Software\\Classes\\CLSID\\") + kClsidStr);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return S_OK;
}
