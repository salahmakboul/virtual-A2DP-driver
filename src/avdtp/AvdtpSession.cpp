#include "AvdtpSession.h"
#include <stdexcept>
#include <string>
#include <cstring>

// ── AVDTP packet header byte ──────────────────────────────────────────────
// bits 7-4  Transaction label (0-15, rolls over)
// bits 3-2  Packet type  00=single  01=start  10=continue  11=end
// bits 1-0  Message type 00=command  10=accept  11=reject

static constexpr uint8_t AVDTP_PSM = 0x19;

// Signal identifiers
static constexpr uint8_t SIG_DISCOVER          = 0x01;
static constexpr uint8_t SIG_GET_CAPABILITIES  = 0x02;
static constexpr uint8_t SIG_SET_CONFIGURATION = 0x03;
static constexpr uint8_t SIG_OPEN              = 0x06;
static constexpr uint8_t SIG_START             = 0x07;
static constexpr uint8_t SIG_CLOSE             = 0x08;

// Service category IDs
static constexpr uint8_t CAT_MEDIA_TRANSPORT = 0x01;
static constexpr uint8_t CAT_MEDIA_CODEC     = 0x07;

// Codec types
static constexpr uint8_t CODEC_SBC = 0x00;

// ─────────────────────────────────────────────────────────────────────────

AvdtpSession::AvdtpSession(L2capSocket& sigChannel)
    : m_sig(sigChannel) {}

// ── helpers ──────────────────────────────────────────────────────────────

void AvdtpSession::SendCommand(uint8_t signalId,
                               const std::vector<uint8_t>& params) {
    std::vector<uint8_t> pkt;
    pkt.reserve(2 + params.size());
    // Header: single-packet (00) command (00)
    uint8_t hdr = static_cast<uint8_t>((m_txLabel & 0x0F) << 4) | 0x00;
    pkt.push_back(hdr);
    pkt.push_back(signalId & 0x3F);
    pkt.insert(pkt.end(), params.begin(), params.end());
    m_sig.Send(pkt);
    m_txLabel = (m_txLabel + 1) & 0x0F;
}

std::vector<uint8_t> AvdtpSession::RecvResponse(uint8_t expectedSignalId) {
    auto pkt = m_sig.Recv(512);
    if (pkt.size() < 2)
        throw std::runtime_error("AVDTP: response too short");

    uint8_t msgType = pkt[0] & 0x03;
    if (msgType == 0x03) {
        // Reject — byte 2 holds the error code
        uint8_t errCode = pkt.size() >= 3 ? pkt[2] : 0xFF;
        throw std::runtime_error("AVDTP reject on signal 0x"
            + std::to_string(expectedSignalId)
            + ", error=0x" + std::to_string(errCode));
    }
    if (msgType != 0x02)
        throw std::runtime_error("AVDTP: unexpected message type");

    uint8_t sig = pkt[1] & 0x3F;
    if (sig != expectedSignalId)
        throw std::runtime_error("AVDTP: unexpected signal in response");

    // Return payload after [header][signalId]
    return std::vector<uint8_t>(pkt.begin() + 2, pkt.end());
}

// ── Negotiate ─────────────────────────────────────────────────────────────

void AvdtpSession::Negotiate() {
    // 1. DISCOVER — find remote stream endpoints
    SendCommand(SIG_DISCOVER);
    auto discResp = RecvResponse(SIG_DISCOVER);

    // Each endpoint is 2 bytes: [SEID_INFO][ACP_SEID_INFO]
    uint8_t selectedSeid = 0;
    for (size_t i = 0; i + 1 < discResp.size(); i += 2) {
        uint8_t seid    = (discResp[i] >> 2) & 0x3F;
        bool    inUse   = (discResp[i] >> 1) & 0x01;
        uint8_t mediaType = (discResp[i + 1] >> 4) & 0x0F; // 0=audio
        uint8_t tsep      = (discResp[i + 1] >> 3) & 0x01; // 0=source, 1=sink

        if (!inUse && mediaType == 0 && tsep == 1) { // audio SINK (B203 receives audio)
            selectedSeid = seid;
            break;
        }
    }
    if (selectedSeid == 0)
        throw std::runtime_error("AVDTP: no usable audio-source endpoint found");

    m_remoteSeid = selectedSeid;

    // 2. GET_CAPABILITIES — verify remote supports SBC
    std::vector<uint8_t> capParams = { static_cast<uint8_t>(selectedSeid << 2) };
    SendCommand(SIG_GET_CAPABILITIES, capParams);
    auto capResp = RecvResponse(SIG_GET_CAPABILITIES);

    bool hasSbc = false;
    for (size_t i = 0; i + 1 < capResp.size(); ) {
        uint8_t cat  = capResp[i++];
        uint8_t losc = capResp[i++];
        if (cat == CAT_MEDIA_CODEC && losc >= 2) {
            uint8_t codecType = capResp[i + 1]; // byte 0 = media type, byte 1 = codec
            if (codecType == CODEC_SBC) hasSbc = true;
        }
        i += losc;
    }
    if (!hasSbc)
        throw std::runtime_error("AVDTP: remote does not offer SBC codec");

    // 3. SET_CONFIGURATION — select SBC with sensible defaults
    //    SBC codec element (4 bytes):
    //      [0] sampling freq bits | channel mode bits
    //      [1] block length bits  | subband bits | alloc method bits
    //      [2] min bitpool
    //      [3] max bitpool
    //
    //    Sampling freq: bit5=44100 Hz
    //    Channel mode:  bit0=Joint Stereo
    //    Block length:  bit4=16 blocks
    //    Subbands:      bit2=8 subbands
    //    Alloc method:  bit0=Loudness

    static constexpr uint8_t SBC_44100_JOINT = 0x21; // 44100Hz + JointStereo
    static constexpr uint8_t SBC_16B_8S_LOUD = 0x15; // 16blocks + 8sub + Loudness
    static constexpr uint8_t MIN_BITPOOL      = 2;
    static constexpr uint8_t MAX_BITPOOL      = 53;

    std::vector<uint8_t> cfgParams = {
        static_cast<uint8_t>(selectedSeid << 2), // ACP_SEID
        static_cast<uint8_t>(0x01 << 2),         // INT_SEID = 1 (our local SEID)
        // Media Transport capability (no data)
        CAT_MEDIA_TRANSPORT, 0x00,
        // Media Codec capability
        CAT_MEDIA_CODEC, 0x06,
          0x00,         // MediaType = Audio (upper 4 bits = 0)
          CODEC_SBC,
          SBC_44100_JOINT,
          SBC_16B_8S_LOUD,
          MIN_BITPOOL,
          MAX_BITPOOL,
    };
    SendCommand(SIG_SET_CONFIGURATION, cfgParams);
    RecvResponse(SIG_SET_CONFIGURATION);

    m_sbcCfg = { 44100, 2, 16, 8, MIN_BITPOOL, MAX_BITPOOL, true, true };
    m_state  = AvdtpState::Configured;

    // 4. OPEN
    std::vector<uint8_t> openParams = { static_cast<uint8_t>(selectedSeid << 2) };
    SendCommand(SIG_OPEN, openParams);
    RecvResponse(SIG_OPEN);

    m_state = AvdtpState::Open;
}

// ── Streaming ─────────────────────────────────────────────────────────────

// RTP/A2DP media packet layout:
//   Bytes 0-11  : RTP fixed header (RFC 3550)
//   Byte  12    : A2DP payload header
//                   bit7    = fragmentation
//                   bit6    = starting fragment
//                   bit5    = last fragment
//                   bit4    = reserved
//                   bits3-0 = number of SBC frames in this packet
//   Bytes 13+   : concatenated SBC frames

void AvdtpSession::ParseRtpPacket(const std::vector<uint8_t>& pkt,
                                   FrameCallback cb) {
    static constexpr size_t RTP_HEADER   = 12;
    static constexpr size_t A2DP_HEADER  = 1;
    static constexpr size_t MIN_PKT_SIZE = RTP_HEADER + A2DP_HEADER + 1;
    static constexpr uint8_t SBC_SYNC    = 0x9C;

    if (pkt.size() < MIN_PKT_SIZE) return;

    // Skip extension header if present (X bit in RTP header byte 0 bit4)
    size_t offset = RTP_HEADER;
    if (pkt[0] & 0x10) {
        if (offset + 4 > pkt.size()) return;
        uint16_t extLen;
        std::memcpy(&extLen, pkt.data() + offset + 2, 2);
        extLen = (extLen >> 8) | (extLen << 8); // big-endian
        offset += 4 + static_cast<size_t>(extLen) * 4;
    }

    if (offset >= pkt.size()) return;
    uint8_t numFrames = pkt[offset] & 0x0F;
    ++offset;

    // Walk SBC frames by sync word + length calculation
    for (uint8_t f = 0; f < numFrames && offset < pkt.size(); ++f) {
        if (pkt[offset] != SBC_SYNC) break;
        if (offset + 3 > pkt.size()) break;

        // Frame length formula (from Bluetooth A2DP spec Annex B):
        //   nrof_blocks     : bits3-0 of byte1 mapped {00→4, 01→8, 10→12, 11→16}
        //   channel_mode    : bits5-4 of byte1 mapped {00→1ch, else→2ch}
        //   join            : (channel_mode == JointStereo)
        //   nrof_subbands   : bit1 of byte1 {0→4, 1→8}
        //   bitpool         : byte2
        uint8_t b1 = pkt[offset + 1];
        uint8_t b2 = pkt[offset + 2];

        const uint8_t blkIdx = (b1 >> 4) & 0x03;
        static const uint8_t blockTable[] = {4, 8, 12, 16};
        uint8_t nBlocks   = blockTable[blkIdx];
        uint8_t chanMode  = (b1 >> 2) & 0x03; // 0=mono,1=dual,2=stereo,3=joint
        uint8_t nChan     = (chanMode == 0) ? 1 : 2;
        uint8_t nSub      = (b1 & 0x01) ? 8 : 4;
        uint8_t bitpool   = b2;
        bool    joint     = (chanMode == 3);

        // frame_length = 4 + (4*nrof_subbands*nrof_channels)/8
        //              + ceil((nrof_blocks * nrof_channels * bitpool) / 8)  [stereo/dual]
        //   or for joint stereo: ceil((join + nrof_blocks * bitpool) * nrof_subbands / 8)
        size_t frameLen;
        if (nChan == 1) {
            frameLen = 4 + (4 * nSub) / 8 + (nBlocks * bitpool + 7) / 8;
        } else if (joint) {
            frameLen = 4 + (4 * nSub * nChan) / 8
                         + (nSub + nBlocks * bitpool + 7) / 8;
        } else {
            frameLen = 4 + (4 * nSub * nChan) / 8
                         + (nBlocks * nChan * bitpool + 7) / 8;
        }

        if (offset + frameLen > pkt.size()) break;
        cb(pkt.data() + offset, frameLen);
        offset += frameLen;
    }
}

void AvdtpSession::StartStreaming(FrameCallback cb) {
    if (m_state != AvdtpState::Open)
        throw std::runtime_error("AVDTP: must be in Open state before streaming");

    // Open the media transport L2CAP channel — same device, same PSM.
    // The remote recognises this as the media channel because signaling is
    // already established on the first L2CAP connection.
    L2capSocket mediaChannel(m_sig.IsConnected()
        ? throw std::logic_error("need device address on media socket"),
        0 /* placeholder — see note below */);

    // NOTE: constructing a second L2capSocket needs the device address.
    // In main.cpp we pass it when building AvdtpSession; refactor as needed
    // to hold m_addr if you want the session to own the media socket.
    //
    // For now this method is intentionally left as a skeleton — the media
    // channel is wired up in main.cpp directly after Negotiate() succeeds.
    (void)cb;
    (void)mediaChannel;
}

void AvdtpSession::Close() {
    if (m_state == AvdtpState::Streaming || m_state == AvdtpState::Open) {
        m_running = false;
        try {
            std::vector<uint8_t> p = { static_cast<uint8_t>(m_remoteSeid << 2) };
            SendCommand(SIG_CLOSE, p);
            RecvResponse(SIG_CLOSE);
        } catch (...) {}
    }
    m_state = AvdtpState::Idle;
}
