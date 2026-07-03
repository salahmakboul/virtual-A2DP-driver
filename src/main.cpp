#include <iostream>
#include <string>
#include <vector>
#include <atomic>
#include <stdexcept>
#include <cstring>

#include "bluetooth/DeviceDiscovery.h"
#include "bluetooth/L2capSocket.h"
#include "avdtp/AvdtpSession.h"
#include "codec/SbcEncoder.h"
#include "audio/WasapiCapture.h"

// Pipeline:
//   WasapiCapture (loopback from PC speakers)
//     → SbcEncoder (PCM → SBC frames)
//       → AVDTP media channel (RTP packets sent to B203 headset)

static constexpr uint16_t AVDTP_PSM = 0x0019;

// ── RTP packet builder ────────────────────────────────────────────────────
// Wraps one SBC frame in a minimal RTP/A2DP packet ready to send on the
// media L2CAP channel.

static uint16_t s_rtpSeq  = 0;
static uint32_t s_rtpTs   = 0;
static uint32_t s_rtpSsrc = 0xDEADBEEF;

static std::vector<uint8_t> BuildRtpPacket(const std::vector<uint8_t>& sbcFrame,
                                            uint32_t samplesInFrame) {
    std::vector<uint8_t> pkt;
    pkt.reserve(13 + sbcFrame.size());

    // RTP fixed header (12 bytes)
    pkt.push_back(0x80);                                   // V=2, P=0, X=0, CC=0
    pkt.push_back(0x60);                                   // M=0, PT=96 (dynamic)
    pkt.push_back(static_cast<uint8_t>(s_rtpSeq >> 8));
    pkt.push_back(static_cast<uint8_t>(s_rtpSeq & 0xFF));
    ++s_rtpSeq;
    pkt.push_back(static_cast<uint8_t>(s_rtpTs >> 24));
    pkt.push_back(static_cast<uint8_t>(s_rtpTs >> 16));
    pkt.push_back(static_cast<uint8_t>(s_rtpTs >> 8));
    pkt.push_back(static_cast<uint8_t>(s_rtpTs & 0xFF));
    s_rtpTs += samplesInFrame;
    pkt.push_back(static_cast<uint8_t>(s_rtpSsrc >> 24));
    pkt.push_back(static_cast<uint8_t>(s_rtpSsrc >> 16));
    pkt.push_back(static_cast<uint8_t>(s_rtpSsrc >> 8));
    pkt.push_back(static_cast<uint8_t>(s_rtpSsrc & 0xFF));

    // A2DP payload header: 1 SBC frame in this packet
    pkt.push_back(0x01);

    pkt.insert(pkt.end(), sbcFrame.begin(), sbcFrame.end());
    return pkt;
}

// ── device picker ─────────────────────────────────────────────────────────

static BtDevice PickDevice() {
    auto devices = EnumeratePairedDevices();
    if (devices.empty())
        throw std::runtime_error("No paired Bluetooth devices found. "
                                 "Pair your B203 in Windows Settings first.");

    std::wcout << L"\nPaired Bluetooth devices:\n";
    for (size_t i = 0; i < devices.size(); ++i) {
        std::wcout << L"  [" << i << L"] "
                   << devices[i].name
                   << L"  (" << FormatAddress(devices[i].address) << L")"
                   << (devices[i].connected ? L"  [connected]" : L"")
                   << L'\n';
    }

    size_t choice = 0;
    if (devices.size() > 1) {
        std::wcout << L"\nSelect device number: ";
        std::wcin >> choice;
        if (choice >= devices.size())
            throw std::runtime_error("Invalid device selection");
    }
    return devices[choice];
}

// ── main streaming loop ───────────────────────────────────────────────────

static void RunStreaming(BLUETOOTH_ADDRESS addr) {
    // 1. Open AVDTP signaling channel
    L2capSocket sigSock(addr, AVDTP_PSM);
    sigSock.Connect();
    std::cout << "[AVDTP] Signaling channel open\n";

    // 2. Negotiate: DISCOVER → GET_CAPS → SET_CONFIG → OPEN
    AvdtpSession session(sigSock);
    session.Negotiate();
    const SbcConfig& cfg = session.GetConfig();
    std::cout << "[AVDTP] Negotiated SBC: "
              << cfg.sampleRate << " Hz, "
              << static_cast<int>(cfg.channels) << " ch, "
              << "bitpool=" << static_cast<int>(cfg.maxBitpool) << "\n";

    // 3. Open media transport channel (second L2CAP connection, same PSM)
    L2capSocket mediaSock(addr, AVDTP_PSM);
    mediaSock.Connect();
    std::cout << "[AVDTP] Media transport channel open\n";

    // 4. Send AVDTP_START on the signaling channel
    //    (exposes RemoteSeid; add GetRemoteSeid() to AvdtpSession if needed)
    // session.SendStart();   // TODO: expose this method on AvdtpSession

    // 5. Start WASAPI loopback capture from system audio
    WasapiCapture capture;
    capture.Init(cfg.sampleRate, cfg.channels);

    // 6. Set up SBC encoder matching negotiated params
    SbcEncodeParams encParams;
    encParams.sampleRate  = cfg.sampleRate;
    encParams.channels    = cfg.channels;
    encParams.blocks      = cfg.blocks;
    encParams.subbands    = cfg.subbands;
    encParams.bitpool     = cfg.maxBitpool;
    encParams.jointStereo = cfg.jointStereo;
    encParams.loudness    = cfg.loudnessAlloc;

    SbcEncoder encoder(encParams);
    const int samplesPerFrame = encoder.SamplesPerFrame();

    std::vector<int16_t> pcmAccum;   // accumulate until we have one full SBC frame
    std::atomic<bool>    running{true};

    std::cout << "[running] Streaming system audio to B203. Press ENTER to stop.\n";

    // 7. Capture → encode → send loop
    capture.Start([&](const int16_t* samples, uint32_t count) {
        if (!running) return;

        pcmAccum.insert(pcmAccum.end(), samples, samples + count);

        // Emit one RTP packet per complete SBC frame
        const int frameSamples = samplesPerFrame * cfg.channels;
        while (static_cast<int>(pcmAccum.size()) >= frameSamples) {
            auto sbcFrame = encoder.Encode(pcmAccum.data(),
                                           static_cast<size_t>(frameSamples));
            pcmAccum.erase(pcmAccum.begin(),
                           pcmAccum.begin() + frameSamples);

            if (!sbcFrame.empty()) {
                auto pkt = BuildRtpPacket(sbcFrame,
                                          static_cast<uint32_t>(samplesPerFrame));
                try {
                    mediaSock.Send(pkt);
                } catch (const std::exception& e) {
                    std::cerr << "[media] " << e.what() << "\n";
                    running = false;
                }
            }
        }
    });

    // Wait for ENTER
    std::cin.ignore();
    std::cin.get();
    running = false;

    capture.Stop();
    session.Close();
    std::cout << "[done]\n";
}

// ─────────────────────────────────────────────────────────────────────────

int main() {
    try {
        std::wcout << L"=== Virtual A2DP Source — B203 Headset ===\n";
        BtDevice dev = PickDevice();
        std::wcout << L"\nConnecting to: " << dev.name << L'\n';
        RunStreaming(dev.address);
    } catch (const std::exception& e) {
        std::cerr << "\n[ERROR] " << e.what() << '\n';
        return 1;
    }
    return 0;
}
