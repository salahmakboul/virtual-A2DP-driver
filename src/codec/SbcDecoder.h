#pragma once
#include <cstdint>
#include <vector>

// Minimal SBC frame info decoded from the frame header (sync word 0x9C).
struct SbcFrameInfo {
    uint32_t sampleRate;
    uint8_t  channels;
    uint8_t  blocks;
    uint8_t  subbands;
    uint8_t  bitpool;
    size_t   frameBytes; // total frame size including header and CRC
};

// Parse the SBC frame header at data[0..].  Returns false if sync word is
// missing or data is too short to contain a complete header.
bool ParseSbcFrameHeader(const uint8_t* data, size_t len, SbcFrameInfo& out);

// Wraps an SBC decoder library.
//
// TO INTEGRATE A REAL DECODER:
//   1. Add the SBC library (e.g. BlueZ sbc, ffmpeg libavcodec) to
//      third_party/ and link it in CMakeLists.txt.
//   2. Replace the stub body of Decode() in SbcDecoder.cpp with calls
//      to the library's decode function.
//   3. The interface below remains unchanged.
class SbcDecoder {
public:
    SbcDecoder();
    ~SbcDecoder();

    // Decode one SBC frame (frameData[0..frameBytes-1]) into interleaved
    // 16-bit PCM samples.  Returns number of samples written (0 on error).
    int Decode(const uint8_t* frameData, size_t frameBytes,
               int16_t* pcmOut,          size_t pcmOutSamples);

    // Number of PCM samples produced per SBC frame given the config.
    static int SamplesPerFrame(uint8_t blocks, uint8_t subbands);

private:
    // opaque decoder state goes here once a library is integrated
};
