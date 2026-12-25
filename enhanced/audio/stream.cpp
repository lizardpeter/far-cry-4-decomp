#include "audio/stream.h"
#include "runtime/enhanced.h"

struct Guid {
    unsigned int a;
    unsigned short b, c;
    unsigned char d[8];
};
struct IUnknown_ {
    virtual long QueryInterface(const Guid&, void**) = 0;
    virtual unsigned long AddRef() = 0;
    virtual unsigned long Release() = 0;
};
struct PropertyKey {
    Guid id;
    unsigned long pid;
};
struct PropVariant {
    unsigned short type, reserved[3];
    wchar_t* text;
    void* more;
};
struct IPropertyStore : IUnknown_ {
    virtual long GetCount(unsigned long*) = 0;
    virtual long GetAt(unsigned long, PropertyKey*) = 0;
    virtual long GetValue(const PropertyKey&, PropVariant*) = 0;
};
struct IMMDevice : IUnknown_ {
    virtual long Activate(const Guid&, unsigned long context, void*, void**) = 0;
    virtual long OpenPropertyStore(unsigned long access, IPropertyStore**) = 0;
    virtual long GetId(wchar_t**) = 0;
    virtual long GetState(unsigned long*) = 0;
};
struct IMMDeviceCollection : IUnknown_ {
    virtual long GetCount(unsigned int*) = 0;
    virtual long Item(unsigned int, IMMDevice**) = 0;
};
struct IMMDeviceEnumerator : IUnknown_ {
    virtual long EnumAudioEndpoints(int flow, unsigned long states, IMMDeviceCollection**) = 0;
    virtual long GetDefaultAudioEndpoint(int flow, int role, IMMDevice**) = 0;
};
struct __attribute__((packed)) WaveFormat {
    unsigned short tag, channels;
    unsigned int rate, bytesASecond;
    unsigned short block, bits, extra;
    unsigned short validBits;
    unsigned int mask;
    Guid kind;
};
struct IAudioClient : IUnknown_ {
    virtual long Initialize(int share, unsigned long flags, long long buffer, long long period, const WaveFormat*, const Guid*) = 0;
    virtual long GetBufferSize(unsigned int*) = 0;
    virtual long GetStreamLatency(long long*) = 0;
    virtual long GetCurrentPadding(unsigned int*) = 0;
    virtual long IsFormatSupported(int, const WaveFormat*, WaveFormat**) = 0;
    virtual long GetMixFormat(WaveFormat**) = 0;
    virtual long GetDevicePeriod(long long* usual, long long* least) = 0;
    virtual long Start() = 0;
    virtual long Stop() = 0;
    virtual long Reset() = 0;
    virtual long SetEventHandle(void*) = 0;
    virtual long GetService(const Guid&, void**) = 0;
};
struct IAudioRenderClient : IUnknown_ {
    virtual long GetBuffer(unsigned int frames, float**) = 0;
    virtual long ReleaseBuffer(unsigned int frames, unsigned long flags) = 0;
};
struct IAudioCaptureClient : IUnknown_ {
    virtual long GetBuffer(float**, unsigned int* frames, unsigned long* flags, uint64*, uint64*) = 0;
    virtual long ReleaseBuffer(unsigned int frames) = 0;
};

static const Guid kEnumeratorClass = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
static const Guid kEnumerator = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
static const Guid kClient = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
static const Guid kRenderClient = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};
static const Guid kCaptureClient = {0xC8ADBD64, 0xE71E, 0x48A0, {0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17}};
static const Guid kFloat = {3, 0, 0x10, {0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71}};
static const PropertyKey kFriendlyName = {{0xA45C254E, 0xDF1C, 0x4EFD, {0x80, 0x20, 0x67, 0xD1, 0x46, 0xA8, 0x50, 0xE0}}, 14};

extern "C" {
__declspec(dllimport) long CoInitializeEx(void*, unsigned long);
__declspec(dllimport) void CoUninitialize();
__declspec(dllimport) long CoCreateInstance(const Guid&, void*, unsigned long, const Guid&, void**);
__declspec(dllimport) void CoTaskMemFree(void*);
__declspec(dllimport) long PropVariantClear(PropVariant*);
__declspec(dllimport) void* CreateThread(void*, uint64, unsigned long (*)(void*), void*, unsigned long, unsigned long*);
__declspec(dllimport) void* CreateEventA(void*, int manual, int set, const char*);
__declspec(dllimport) int SetEvent(void*);
__declspec(dllimport) unsigned long WaitForSingleObject(void*, unsigned long);
__declspec(dllimport) unsigned long WaitForMultipleObjects(unsigned long, void* const*, int all, unsigned long);
__declspec(dllimport) int CloseHandle(void*);
__declspec(dllimport) uint64 GetTickCount64();
__declspec(dllimport) void* AvSetMmThreadCharacteristicsW(const wchar_t*, unsigned long*);
__declspec(dllimport) int AvRevertMmThreadCharacteristics(void*);
}

template <class T>
static void Drop(T*& p) {
    if (p)
        p->Release();
    p = nullptr;
}

static bool Same(const wchar_t* a, const wchar_t* b) {
    while (*a && *a == *b)
        ++a, ++b;
    return *a == *b;
}
static bool Contains(const wchar_t* text, const wchar_t* part) {
    for (; *text; ++text) {
        const wchar_t *a = text, *b = part;
        while (*b && *a == *b)
            ++a, ++b;
        if (!*b)
            return true;
    }
    return false;
}
template <int N>
static void Copy(wchar_t (&to)[N], const wchar_t* from) {
    int i = 0;
    for (; from && from[i] && i < N - 1; ++i)
        to[i] = from[i];
    to[i] = 0;
}

bool AudioStream::Start(Kind kind, StreamUser* user, const wchar_t* device, int channels, const char* name) {
    m_kind = kind;
    m_user = user;
    m_name = name;
    m_wanted = channels;
    Copy(m_device, device);
    m_devices = nullptr;
    m_client = nullptr;
    m_render = nullptr;
    m_capture = nullptr;
    m_stop = CreateEventA(nullptr, 1, 0, nullptr);
    m_ready = CreateEventA(nullptr, 0, 0, nullptr);
    m_thread = CreateThread(nullptr, 0, ThreadMain, this, 0, nullptr);
    return m_thread != nullptr;
}

void AudioStream::Stop() {
    if (!m_thread)
        return;
    SetEvent(m_stop);
    WaitForSingleObject(m_thread, 0xFFFFFFFF);
    CloseHandle(m_thread);
    CloseHandle(m_stop);
    CloseHandle(m_ready);
    m_thread = nullptr;
}

unsigned long AudioStream::ThreadMain(void* self) {
    CoInitializeEx(nullptr, 0);
    unsigned long index = 0;
    void* task = AvSetMmThreadCharacteristicsW(L"Pro Audio", &index);  // Windows' own priority for sound
    ((AudioStream*)self)->Run();
    if (task)
        AvRevertMmThreadCharacteristics(task);
    CoUninitialize();
    return 0;
}

void AudioStream::Run() {
    const uint64 kLook = 1000;  // ms between looks at which device is the default, and between tries to get one
    void* events[] = {m_stop, m_ready};
    uint64 looked = 0, owed = 0;
    bool open = false, told = false;
    for (;;) {
        uint64 now = GetTickCount64();
        if (!open && (!looked || now - looked >= kLook)) {
            looked = now;
            open = Open();
            if (!open) {
                Close();
                if (!told)
                    EnhancedLog(m_kind == kSpeaker ? "sound: no speaker for " : "sound: no microphone for ");
                if (!told)
                    EnhancedLog(m_name);
                told = true;
            } else
                told = false;
            owed = GetTickCount64();
        }
        unsigned long event = WaitForMultipleObjects(2, events, 0, open ? 500 : 10);
        if (event == 0)
            break;
        now = GetTickCount64();
        if (open) {
            // No event for half a second: some drivers stop without a word when a device goes to sleep.
            bool works = event == 1 ? Turn() : false;
            if (works && now - looked >= kLook) {
                looked = now;
                works = IsStillDefault();
            }
            if (!works) {
                Close();
                open = false;
                looked = 0;
            }
        } else if (m_kind == kSpeaker) {
            static const int kSilent = 100;  // ms: more than that isn't made up for
            if (now - owed > kSilent)
                owed = now - kSilent;
            for (; now - owed >= 10; owed += 10) {
                float unheard[kSoundBlock * 8];
                m_user->Render(unheard, kSoundBlock, 2);
            }
        }
    }
    Close();
}

bool AudioStream::Open() {
    const int kConsole = 0, kRender = 0, kCaptureFlow = 1;  // not the "communications" role: that makes Windows turn others down
    const unsigned long kActive = 1, kAll = 23;
    const int flow = m_kind == kSpeaker ? kRender : kCaptureFlow;
    if (CoCreateInstance(kEnumeratorClass, nullptr, kAll, kEnumerator, (void**)&m_devices) < 0)
        return false;
    IMMDevice* device = nullptr;
    IMMDeviceCollection* all = nullptr;
    unsigned int count = 0;
    if (m_device[0] && m_devices->EnumAudioEndpoints(flow, kActive, &all) >= 0 && all->GetCount(&count) >= 0)
        for (unsigned int i = 0; i < count && !device; ++i) {
            IPropertyStore* properties = nullptr;
            PropVariant name = {};
            bool found = all->Item(i, &device) >= 0 && device->OpenPropertyStore(0, &properties) >= 0
                         && properties->GetValue(kFriendlyName, &name) >= 0 && name.type == 31 && name.text
                         && (Contains(m_device, name.text) || Contains(name.text, m_device));
            PropVariantClear(&name);
            Drop(properties);
            if (!found)
                Drop(device);
        }
    Drop(all);
    m_isDefault = !device;
    if (!device && m_devices->GetDefaultAudioEndpoint(flow, kConsole, &device) < 0)
        return false;
    wchar_t* id = nullptr;
    if (device->GetId(&id) >= 0)
        Copy(m_id, id);
    CoTaskMemFree(id);
    long result = device->Activate(kClient, kAll, nullptr, (void**)&m_client);
    Drop(device);
    WaveFormat* mix = nullptr;
    if (result < 0 || m_client->GetMixFormat(&mix) < 0)
        return false;
    m_channels = m_kind == kMicrophone ? 1 : mix->channels >= 4 ? m_wanted : 2;
    CoTaskMemFree(mix);
    const unsigned int masks[] = {0, 4, 3, 7, 0x33, 0x37, 0x3F};
    WaveFormat format = {0xFFFE, (unsigned short)m_channels, kSoundRate, (unsigned int)(kSoundRate * 4 * m_channels),
                         (unsigned short)(4 * m_channels), 32, 22, 32, masks[m_channels], kFloat};
    const unsigned long kEvents = 0x40000, kConvert = 0x80000000, kConvertWell = 0x08000000;
    if (m_client->Initialize(0, kEvents | kConvert | kConvertWell, 0, 0, &format, nullptr) < 0
        || m_client->SetEventHandle(m_ready) < 0 || m_client->GetBufferSize(&m_buffer) < 0)
        return false;
    long long usual = 0, least = 0;
    m_client->GetDevicePeriod(&usual, &least);
    unsigned int period = (unsigned int)(usual * kSoundRate / 10000000);
    if (!period || period > m_buffer)
        period = kSoundBlock;
    m_ahead = 2 * period < m_buffer ? 2 * period : m_buffer;
    if (m_client->GetService(m_kind == kSpeaker ? kRenderClient : kCaptureClient,
                             m_kind == kSpeaker ? (void**)&m_render : (void**)&m_capture) < 0)
        return false;
    if (m_kind == kSpeaker && !Turn())  // so that it starts with something in it
        return false;
    if (m_client->Start() < 0)
        return false;
    EnhancedLog(m_name);
    EnhancedLog("sound: opened, channels", m_channels);
    EnhancedLog("sound: frames waiting in the device", m_kind == kSpeaker ? m_ahead : m_buffer);
    return true;
}

void AudioStream::Close() {
    if (m_client)
        m_client->Stop();
    Drop(m_render);
    Drop(m_capture);
    Drop(m_client);
    Drop(m_devices);
}

// What the device wants now, or has. False if it is gone.
bool AudioStream::Turn() {
    if (m_kind == kSpeaker) {
        unsigned int waiting = 0;
        if (m_client->GetCurrentPadding(&waiting) < 0)
            return false;
        while (waiting < m_ahead) {
            unsigned int n = m_ahead - waiting < (unsigned int)kSoundBlock ? m_ahead - waiting : kSoundBlock;
            float* to = nullptr;
            if (m_render->GetBuffer(n, &to) < 0)
                return false;
            m_user->Render(to, (int)n, m_channels);
            if (m_render->ReleaseBuffer(n, 0) < 0)
                return false;
            waiting += n;
        }
        return true;
    }
    for (;;) {
        const unsigned long kSilent = 2;
        float* from = nullptr;
        unsigned int n = 0;
        unsigned long flags = 0;
        long result = m_capture->GetBuffer(&from, &n, &flags, nullptr, nullptr);
        if (result < 0)
            return false;
        if (!n)  // nothing more
            return true;
        static const float kNothing[kSoundBlock] = {};
        for (unsigned int at = 0; at < n; at += kSoundBlock) {
            int some = n - at < (unsigned int)kSoundBlock ? (int)(n - at) : kSoundBlock;
            m_user->Capture(flags & kSilent ? kNothing : from + at, some);
        }
        if (m_capture->ReleaseBuffer(n) < 0)
            return false;
    }
}

bool AudioStream::IsStillDefault() {
    if (!m_isDefault)
        return true;
    IMMDevice* device = nullptr;
    wchar_t* id = nullptr;
    bool same = m_devices->GetDefaultAudioEndpoint(m_kind == kSpeaker ? 0 : 1, 0, &device) >= 0 && device->GetId(&id) >= 0
                && Same(id, m_id);
    CoTaskMemFree(id);
    Drop(device);
    return same;
}
