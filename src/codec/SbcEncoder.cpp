#include "SbcEncoder.h"
#include <cstring>

SbcEncoder::SbcEncoder(const SbcEncodeParams& params)
    : m_params(params) {
    // TODO: initialise the SBC library here, e.g.:
    //   sbc_init(&m_sbc, 0);
    //   m_sbc.frequency  = (params.sampleRate == 44100) ? SBC_FREQ_44100 : SBC_FREQ_48000;
    //   m_sbc.channels   = (params.channels == 1) ? SBC_CHANNEL_MONO : SBC_CHANNEL_JOINT_STEREO;
    //   m_sbc.blocks     = SBC_BLK_16;
    //   m_sbc.subbands   = SBC_SB_8;
    //   m_sbc.allocation = SBC_AM_LOUDNESS;
    //   m_sbc.bitpool    = params.bitpool;
}

SbcEncoder::~SbcEncoder() {
    // TODO: sbc_finish(&m_sbc);
}

int SbcEncoder::SamplesPerFrame() const {
    return static_cast<int>(m_params.blocks) * static_cast<int>(m_params.subbands);
}

std::vector<uint8_t> SbcEncoder::Encode(const int16_t* pcm, size_t sampleCount) {
    // ── STUB: return a zero-filled SBC frame of the correct size ─────────
    // Replace with a real encode call, e.g.:
    //
    //   size_t outLen = /* max frame size */ 512;
    //   std::vector<uint8_t> out(outLen);
    //   ssize_t written = sbc_encode(&m_sbc,
    //       pcm, sampleCount * sizeof(int16_t),
    //       out.data(), out.size(), (ssize_t*)&outLen);
    //   out.resize(outLen);
    //   return out;
    // ─────────────────────────────────────────────────────────────────────

    // Approximate frame size formula (same as in the frame-length calc):
    // 4 + (4 * subbands * channels)/8 + ceil((subbands + blocks * bitpool) / 8)
    uint8_t sb  = m_params.subbands;
    uint8_t blk = m_params.blocks;
    uint8_t bp  = m_params.bitpool;
    uint8_t ch  = m_params.channels;
    size_t approxSize = 4 + (4 * sb * ch) / 8
                          + (sb + blk * bp + 7) / 8;

    std::vector<uint8_t> frame(approxSize, 0x00);
    frame[0] = 0x9C; // SBC sync word — receiver needs this to find frame boundaries
    return frame;
}
