#include "WasapiCapture.h"
#include <stdexcept>
#include <string>
#include <thread>
#include <avrt.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "avrt.lib")

static void HR(HRESULT hr, const char* ctx) {
    if (FAILED(hr))
        throw std::runtime_error(std::string(ctx)
            + " (HRESULT 0x" + std::to_string(static_cast<unsigned>(hr)) + ")");
}

WasapiCapture::WasapiCapture() {
    HR(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "CoInitializeEx");
}

WasapiCapture::~WasapiCapture() {
    Stop();
    Release();
    CoUninitialize();
}

void WasapiCapture::Release() {
    if (m_captureClient) { m_captureClient->Release(); m_captureClient = nullptr; }
    if (m_client)        { m_client->Release();        m_client        = nullptr; }
    if (m_device)        { m_device->Release();        m_device        = nullptr; }
    if (m_enumerator)    { m_enumerator->Release();    m_enumerator    = nullptr; }
    if (m_hEvent)        { CloseHandle(m_hEvent);      m_hEvent        = nullptr; }
}

void WasapiCapture::Init(uint32_t sampleRate, uint32_t channels) {
    m_sampleRate = sampleRate;
    m_channels   = channels;

    HR(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                        IID_PPV_ARGS(&m_enumerator)),
       "MMDeviceEnumerator");

    // eRender + loopback = capture what is currently playing on the default speakers
    HR(m_enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &m_device),
       "GetDefaultAudioEndpoint");

    HR(m_device->Activate(__uuidof(IAudioClient), CLSCTX_ALL,
                           nullptr, reinterpret_cast<void**>(&m_client)),
       "IAudioClient activate");

    // Ask WASAPI what format the device natively uses
    WAVEFORMATEX* pMixFmt = nullptr;
    HR(m_client->GetMixFormat(&pMixFmt), "GetMixFormat");

    // We want 16-bit PCM at the negotiated rate; request format conversion if needed.
    WAVEFORMATEX fmt     = {};
    fmt.wFormatTag       = WAVE_FORMAT_PCM;
    fmt.nChannels        = static_cast<WORD>(channels);
    fmt.nSamplesPerSec   = sampleRate;
    fmt.wBitsPerSample   = 16;
    fmt.nBlockAlign      = fmt.nChannels * (fmt.wBitsPerSample / 8);
    fmt.nAvgBytesPerSec  = fmt.nSamplesPerSec * fmt.nBlockAlign;
    fmt.cbSize           = 0;
    CoTaskMemFree(pMixFmt);

    m_hEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!m_hEvent) throw std::runtime_error("CreateEvent failed");

    const REFERENCE_TIME bufDuration = 200000; // 20 ms in 100-ns units

    // AUDCLNT_STREAMFLAGS_LOOPBACK: capture what the speakers are playing
    // AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM: let Windows resample to our format
    HR(m_client->Initialize(
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK
            | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM,
        bufDuration, 0, &fmt, nullptr),
       "IAudioClient::Initialize (loopback)");

    HR(m_client->SetEventHandle(m_hEvent), "SetEventHandle");
    HR(m_client->GetService(IID_PPV_ARGS(&m_captureClient)), "IAudioCaptureClient");
}

void WasapiCapture::Start(PcmCallback cb) {
    if (m_running) return;
    m_running = true;

    HR(m_client->Start(), "IAudioClient::Start");

    // Launch capture loop on a dedicated thread
    std::thread([this, cb = std::move(cb)]() mutable {
        DWORD taskIdx = 0;
        AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIdx);
        CaptureLoop(std::move(cb));
    }).detach();
}

void WasapiCapture::CaptureLoop(PcmCallback cb) {
    while (m_running) {
        DWORD wait = WaitForSingleObject(m_hEvent, 200);
        if (wait == WAIT_TIMEOUT) continue;
        if (wait != WAIT_OBJECT_0) break;

        UINT32 packetSize = 0;
        if (FAILED(m_captureClient->GetNextPacketSize(&packetSize))) break;

        while (packetSize > 0) {
            BYTE*  data   = nullptr;
            UINT32 frames = 0;
            DWORD  flags  = 0;

            if (FAILED(m_captureClient->GetBuffer(&data, &frames, &flags,
                                                   nullptr, nullptr)))
                break;

            if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && frames > 0) {
                cb(reinterpret_cast<const int16_t*>(data),
                   frames * m_channels);
            }

            m_captureClient->ReleaseBuffer(frames);

            if (FAILED(m_captureClient->GetNextPacketSize(&packetSize))) {
                m_running = false;
                break;
            }
        }
    }
}

void WasapiCapture::Stop() {
    m_running = false;
    if (m_client) m_client->Stop();
    if (m_hEvent) SetEvent(m_hEvent); // wake the thread so it exits
}
