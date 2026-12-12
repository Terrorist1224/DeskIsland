#include "model.h"
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <winrt/base.h>
using namespace winrt;
// PolicyConfigClient vtable slots from AudioDeviceCmdlets, MIT. Only slot 10 is used.
struct __declspec(uuid("f8679f50-850a-41cf-9c72-430f290290c8")) Policy : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Mix() = 0;
    virtual HRESULT STDMETHODCALLTYPE Format() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reset() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetFormat() = 0;
    virtual HRESULT STDMETHODCALLTYPE Period() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPeriod() = 0;
    virtual HRESULT STDMETHODCALLTYPE Mode() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMode() = 0;
    virtual HRESULT STDMETHODCALLTYPE Property() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProperty() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(LPCWSTR, ERole) = 0;
};
struct __declspec(uuid("870af99c-171d-4f9e-af0d-e63df40c2bc9")) PolicyClient;
static com_ptr<IMMDeviceEnumerator> devices() {
    return create_instance<IMMDeviceEnumerator>(__uuidof(MMDeviceEnumerator));
}
static std::wstring idOf(IMMDevice* d) {
    LPWSTR s = nullptr;
    if (!d || FAILED(d->GetId(&s)))
        return {};
    std::wstring id = s;
    CoTaskMemFree(s);
    return id;
}
static std::wstring current(IMMDeviceEnumerator* e, int flow, ERole role) {
    com_ptr<IMMDevice> d;
    e->GetDefaultAudioEndpoint(EDataFlow(flow), role, d.put());
    return idOf(d.get());
}
AudioState readAudio() {
    auto e = devices();
    AudioState result;
    for (int f = 0; f < 2; f++) {
        auto& r = result[f];
        r.selected = current(e.get(), f, f ? eCommunications : eMultimedia);
        com_ptr<IMMDeviceCollection> c;
        check_hresult(e->EnumAudioEndpoints(EDataFlow(f), DEVICE_STATE_ACTIVE, c.put()));
        UINT n = 0;
        c->GetCount(&n);
        for (UINT i = 0; i < n; i++) {
            com_ptr<IMMDevice> d;
            com_ptr<IPropertyStore> p;
            PROPVARIANT v{};
            if (SUCCEEDED(c->Item(i, d.put())) && SUCCEEDED(d->OpenPropertyStore(STGM_READ, p.put())) &&
                SUCCEEDED(p->GetValue(PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR)
                r.list.push_back({idOf(d.get()), v.pwszVal});
            PropVariantClear(&v);
        }
    }
    return result;
}
bool selectAudio(int f, const std::wstring& id) {
    try {
        auto e = devices();
        auto p = create_instance<Policy>(__uuidof(PolicyClient));
        std::array<std::wstring, 3> old;
        for (int i = 0; i < 3; i++)
            old[i] = current(e.get(), f, ERole(i));
        return setRoles(old, id, [&](int i, const std::wstring& v) {
            return SUCCEEDED(p->SetDefaultEndpoint(v.c_str(), ERole(i)));
        });
    } catch (...) {
        return false;
    }
}
struct Listener : implements<Listener, IMMNotificationClient> {
    HWND target;
    UINT msg;
    Listener(HWND h, UINT m) : target(h), msg(m) {}
    HRESULT post() {
        PostMessage(target, msg, 0, 0);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override {
        return post();
    }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override {
        return post();
    }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override {
        return post();
    }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override {
        return post();
    }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override {
        return post();
    }
};
void watchAudio(HWND h, UINT m) {
    static com_ptr<IMMDeviceEnumerator> e;
    static com_ptr<IMMNotificationClient> l;
    if (e && l)
        e->UnregisterEndpointNotificationCallback(l.get());
    e = nullptr;
    l = nullptr;
    if (h) {
        e = devices();
        l = make<Listener>(h, m);
        check_hresult(e->RegisterEndpointNotificationCallback(l.get()));
    }
}
