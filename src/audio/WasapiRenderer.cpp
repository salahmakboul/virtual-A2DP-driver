#include "WasapiRenderer.h"
#include <stdexcept>
#include <string>
#include <avrt.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "avrt.lib")

static void HR(HRESULT hr, const char* ctx) {
    if (FAILED(hr))
        throw std::runtime_error(std::string(ctx)
            + " (HRESULT 0x" + std::to_string(static_cast<unsigned>(hr)) + ")");
}

WasapiRenderer::WasapiRenderer() {
    HR(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "CoInitializeEx");
}

WasapiRenderer::~WasapiRenderer() {
    Stop();
    Release();
    CoUninitialize();
}

void WasapiRenderer::Release() {
    if (m_renderClient) { m_renderClient->Release(); m_renderClient = nullptr; }
    if (m_client)       { m_client->Release();       m_client       = nullptr; }
    if (m_device)       { m_device->Release();       m_device       = nullptr; }
    if (m_enumerator)   { m_enumerator->Release();   m_enumerator   = nullptr; }
}

void WasapiRenderer::Init(uint32_t sampleRate, uint32_t channels) {
    m_sampleRate = sampleRate;
    m_channels   = channels;

    HR(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                        IID_PPV_ARGS(&m_enumerator)),
       "MMDeviceEnumerator");

    HR(m_enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &m_device),
       "GetDefaultAudioEndpoint");

    HR(m_device->Activate(__uuidof(IAudioClient), CLSCTX_ALL,
                           nullptr, reinterpret_cast<void**>(&m_client)),
       "IAudioClient activate");

    // Request ~20 ms buffer in 100-ns units
    const REFERENCE_TIME bufDuration = 200000;

    WAVEFORMATEX fmt     = {};
    fmt.wFormatTag       = WAVE_FORMAT_PCM;
    fmt.nChannels        = static_cast<WORD>(channels);
    fmt.nSamplesPerSec   = sampleRate;
    fmt.wBitsPerSample   = 16;
    fmt.nBlockAlign      = fmt.nChannels * (fmt.wBitsPerSample / 8);
    fmt.nAvgBytesPerSec  = fmt.nSamplesPerSec * fmt.nBlockAlign;
    fmt.cbSize           = 0;

    HR(m_client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                            AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
                            bufDuration, 0, &fmt, nullptr),
       "IAudioClient::Initialize");

    HR(m_client->GetBufferSize(&m_bufferFrames), "GetBufferSize");

    HR(m_client->GetService(IID_PPV_ARGS(&m_renderClient)),
       "IAudioRenderClient");
}

void WasapiRenderer::Start() {
    if (m_started) return;

    // Boost thread priority for glitch-free audio
    DWORD taskIdx = 0;
    AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIdx);

    HR(m_client->Start(), "IAudioClient::Start");
    m_started = true;
}

bool WasapiRenderer::Write(const int16_t* samples, uint32_t sampleCount) {
    uint32_t remaining = sampleCount;
    const int16_t* src = samples;

    while (remaining > 0) {
        uint32_t padding;
        if (FAILED(m_client->GetCurrentPadding(&padding))) return false;

        uint32_t available = m_bufferFrames - padding;
        if (available == 0) {
            Sleep(1); // yield; buffer is full
            continue;
        }

        uint32_t toWrite = min(available, remaining);

        BYTE* buf;
        if (FAILED(m_renderClient->GetBuffer(toWrite, &buf))) return false;

        memcpy(buf, src, toWrite * m_channels * sizeof(int16_t));

        if (FAILED(m_renderClient->ReleaseBuffer(toWrite, 0))) return false;

        src       += toWrite * m_channels;
        remaining -= toWrite;
    }
    return true;
}

void WasapiRenderer::Stop() {
    if (!m_started) return;
    if (m_client) m_client->Stop();
    m_started = false;
}
