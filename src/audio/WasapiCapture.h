#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <cstdint>
#include <functional>

// Captures system audio (loopback from the default render device) and calls
// cb with interleaved 16-bit stereo PCM at 44100 Hz.
// This feeds the SBC encoder which then sends frames to the B203 headset.
using PcmCallback = std::function<void(const int16_t* samples, uint32_t count)>;

class WasapiCapture {
public:
    WasapiCapture();
    ~WasapiCapture();

    WasapiCapture(const WasapiCapture&) = delete;
    WasapiCapture& operator=(const WasapiCapture&) = delete;

    // Open the default render endpoint in loopback mode.
    // sampleRate and channels are set by AVDTP negotiation and must be
    // passed so we configure WASAPI to match what the B203 expects.
    void Init(uint32_t sampleRate = 44100, uint32_t channels = 2);

    // Start the capture loop on a background thread.
    // cb is called from that thread for each chunk of PCM data.
    void Start(PcmCallback cb);

    void Stop();

    uint32_t GetSampleRate() const { return m_sampleRate; }
    uint32_t GetChannels()   const { return m_channels;   }

private:
    void CaptureLoop(PcmCallback cb);
    void Release();

    IMMDeviceEnumerator* m_enumerator    = nullptr;
    IMMDevice*           m_device        = nullptr;
    IAudioClient*        m_client        = nullptr;
    IAudioCaptureClient* m_captureClient = nullptr;

    HANDLE   m_hEvent   = nullptr;
    HANDLE   m_hThread  = nullptr;
    bool     m_running  = false;
    uint32_t m_sampleRate = 44100;
    uint32_t m_channels   = 2;
};
