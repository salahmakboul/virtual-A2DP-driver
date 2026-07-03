#pragma once
#include <cstdint>
#include <vector>

// Wraps an SBC encoder library.
//
// TO INTEGRATE A REAL ENCODER (Option A — ffmpeg/libavcodec):
//   #include <libavcodec/avcodec.h>
//   1. Find the SBC encoder: avcodec_find_encoder(AV_CODEC_ID_SBC)
//   2. Open a codec context with your negotiated params
//   3. In Encode(), wrap AVFrame + avcodec_send_frame / avcodec_receive_packet
//
// TO INTEGRATE libsbc (Option B):
//   #include <sbc/sbc.h>
//   1. sbc_init(&sbc, 0);  configure sbc.frequency, sbc.channels, etc.
//   2. In Encode(): sbc_encode(&sbc, pcm, pcmBytes, out, outBytes, &written)

struct SbcEncodeParams {
    uint32_t sampleRate  = 44100;
    uint8_t  channels    = 2;
    uint8_t  blocks      = 16;
    uint8_t  subbands    = 8;
    uint8_t  bitpool     = 53;
    bool     jointStereo = true;
    bool     loudness    = true;
};

class SbcEncoder {
public:
    explicit SbcEncoder(const SbcEncodeParams& params);
    ~SbcEncoder();

    // Encode one block of interleaved 16-bit PCM samples into SBC.
    // Input must contain exactly SamplesPerFrame() * channels samples.
    // Returns the encoded frame as bytes (empty on error).
    std::vector<uint8_t> Encode(const int16_t* pcm, size_t sampleCount);

    // Number of PCM samples (per channel) that make one SBC frame.
    int SamplesPerFrame() const;

private:
    SbcEncodeParams m_params;
    // opaque encoder handle goes here once a library is integrated
};
