#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <cstdint>

// Writes interleaved 16-bit stereo PCM to the default Windows audio output
// using WASAPI shared mode.  Thread-safe: Write() may be called from any
// thread after Start().
class WasapiRenderer {
public:
    WasapiRenderer();
    ~WasapiRenderer();

    WasapiRenderer(const WasapiRenderer&) = delete;
    WasapiRenderer& operator=(const WasapiRenderer&) = delete;

    // Initialize WASAPI and open the default render endpoint.
    // sampleRate / channels must match the SBC decoder output.
    void Init(uint32_t sampleRate = 44100, uint32_t channels = 2);

    void Start();

    // Write interleaved PCM samples.  Blocks if the WASAPI buffer is full.
    // Returns false if the device was lost (caller should call Stop + Init).
    bool Write(const int16_t* samples, uint32_t sampleCount);

    void Stop();

private:
    void Release();

    IMMDeviceEnumerator* m_enumerator    = nullptr;
    IMMDevice*           m_device        = nullptr;
    IAudioClient*        m_client        = nullptr;
    IAudioRenderClient*  m_renderClient  = nullptr;

    uint32_t m_sampleRate  = 44100;
    uint32_t m_channels    = 2;
    uint32_t m_bufferFrames = 0;
    bool     m_started     = false;
};
