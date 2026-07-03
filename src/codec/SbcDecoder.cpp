#include "SbcDecoder.h"
#include <cstring>

// ── Frame header parsing ──────────────────────────────────────────────────
// SBC frame structure (Bluetooth A2DP spec Annex B):
//   Byte 0 : sync word (0x9C)
//   Byte 1 : [SamplingFreq(2)] [Blocks(2)] [ChannelMode(2)] [AllocMethod(1)] [Subbands(1)]
//   Byte 2 : bitpool
//   Byte 3 : CRC-8
//   Bytes 4+: scale factors + audio samples (variable length)

static const uint32_t kSampleRateTable[4] = { 16000, 32000, 44100, 48000 };
static const uint8_t  kBlockTable[4]      = { 4, 8, 12, 16 };

bool ParseSbcFrameHeader(const uint8_t* data, size_t len, SbcFrameInfo& out) {
    if (len < 4) return false;
    if (data[0] != 0x9C) return false;

    uint8_t b1 = data[1];
    uint8_t sfIdx    = (b1 >> 6) & 0x03;
    uint8_t blkIdx   = (b1 >> 4) & 0x03;
    uint8_t chanMode = (b1 >> 2) & 0x03; // 0=mono,1=dual,2=stereo,3=joint
    uint8_t allocMth = (b1 >> 1) & 0x01;
    uint8_t subBit   = b1 & 0x01;        // 0→4 subbands, 1→8

    out.sampleRate = kSampleRateTable[sfIdx];
    out.blocks     = kBlockTable[blkIdx];
    out.channels   = (chanMode == 0) ? 1 : 2;
    out.subbands   = subBit ? 8 : 4;
    out.bitpool    = data[2];

    bool joint = (chanMode == 3);

    // Frame length (bytes):
    size_t frameLen;
    if (out.channels == 1) {
        frameLen = 4 + (4 * out.subbands) / 8
                     + (out.blocks * out.bitpool + 7) / 8;
    } else if (joint) {
        frameLen = 4 + (4 * out.subbands * out.channels) / 8
                     + (out.subbands + out.blocks * out.bitpool + 7) / 8;
    } else {
        frameLen = 4 + (4 * out.subbands * out.channels) / 8
                     + (out.blocks * out.channels * out.bitpool + 7) / 8;
    }

    out.frameBytes = frameLen;
    return len >= frameLen;
}

int SbcDecoder::SamplesPerFrame(uint8_t blocks, uint8_t subbands) {
    return static_cast<int>(blocks) * static_cast<int>(subbands);
}

// ── SbcDecoder ────────────────────────────────────────────────────────────

SbcDecoder::SbcDecoder()  = default;
SbcDecoder::~SbcDecoder() = default;

int SbcDecoder::Decode(const uint8_t* frameData, size_t frameBytes,
                       int16_t* pcmOut,           size_t pcmOutSamples) {
    SbcFrameInfo info;
    if (!ParseSbcFrameHeader(frameData, frameBytes, info))
        return 0;

    int samplesPerFrame = SamplesPerFrame(info.blocks, info.subbands)
                          * info.channels;

    if (static_cast<int>(pcmOutSamples) < samplesPerFrame)
        return 0;

    // ── STUB: output silence ──────────────────────────────────────────────
    // Replace this block with a real SBC decode call, e.g.:
    //
    //   sbc_t sbc;  sbc_init(&sbc, 0);
    //   ssize_t written;
    //   sbc_decode(&sbc, frameData, frameBytes,
    //              pcmOut, pcmOutSamples * sizeof(int16_t), &written);
    //   return static_cast<int>(written / sizeof(int16_t));
    //
    // Libraries to consider:
    //   - BlueZ sbc (https://git.kernel.org/pub/scm/bluetooth/bluez.git)
    //   - ffmpeg libavcodec (--enable-decoder=sbc)
    // ──────────────────────────────────────────────────────────────────────
    std::memset(pcmOut, 0, static_cast<size_t>(samplesPerFrame) * sizeof(int16_t));
    return samplesPerFrame;
}
