#pragma once
#include <cstdint>
#include <functional>
#include <vector>
#include "bluetooth/L2capSocket.h"

enum class AvdtpState { Idle, Configured, Open, Streaming };

// SBC codec parameters selected during negotiation.
struct SbcConfig {
    uint32_t sampleRate    = 44100;
    uint8_t  channels      = 2;
    uint8_t  blocks        = 16;
    uint8_t  subbands      = 8;
    uint8_t  minBitpool    = 2;
    uint8_t  maxBitpool    = 53;
    bool     jointStereo   = true;
    bool     loudnessAlloc = true;
};

// Raw SBC frames extracted from an RTP packet.
using FrameCallback = std::function<void(const uint8_t* data, size_t bytes)>;

class AvdtpSession {
public:
    // sigChannel must already exist; AvdtpSession does NOT own it.
    explicit AvdtpSession(L2capSocket& sigChannel);

    // Runs DISCOVER → GET_CAPABILITIES → SET_CONFIGURATION → OPEN on the
    // signaling channel.  Selects the first SBC-capable audio-source SEID.
    // Throws std::runtime_error on protocol failure.
    void Negotiate();

    // Opens the media transport L2CAP channel and sends AVDTP_START.
    // Blocks, calling cb for each SBC frame received until Close() is called.
    void StartStreaming(FrameCallback cb);

    void Close();

    AvdtpState GetState()   const { return m_state;   }
    SbcConfig  GetConfig()  const { return m_sbcCfg;  }

private:
    void     SendCommand(uint8_t signalId, const std::vector<uint8_t>& params = {});
    std::vector<uint8_t> RecvResponse(uint8_t expectedSignalId);

    // Parse RTP/A2DP media packet; calls cb for each SBC frame contained.
    // Public so main.cpp can call it on the raw media-channel socket.
    static void ParseRtpPacket(const std::vector<uint8_t>& pkt, FrameCallback cb);

    L2capSocket& m_sig;
    uint8_t      m_txLabel    = 0;   // 4-bit rolling counter
    uint8_t      m_remoteSeid = 0;   // ACP_SEID selected during negotiation
    SbcConfig    m_sbcCfg;
    AvdtpState   m_state      = AvdtpState::Idle;
    bool         m_running    = false;
};
