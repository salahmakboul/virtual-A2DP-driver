# VirtualA2DP Source

> A user-mode Windows service that captures system audio and streams it to a Bluetooth headset — without relying on the broken native A2DP driver.

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue) ![Windows](https://img.shields.io/badge/Windows-10%2F11-blue) ![WASAPI](https://img.shields.io/badge/WASAPI-loopback-orange) ![AVDTP](https://img.shields.io/badge/AVDTP-1.3-orange) ![SBC](https://img.shields.io/badge/Codec-SBC-green)

---

## What this is

Windows' built-in Bluetooth audio driver fails silently on certain headsets — the Intel A2DP driver connects but produces no sound, drops randomly, or refuses to reconnect. This project re-implements the entire A2DP **source** stack in user-mode C++:

- Opens raw L2CAP sockets (`AF_BTH`) directly
- Runs the AVDTP signaling state machine from scratch
- Encodes PCM to SBC and wraps it in RTP packets
- Sends media to the headset — bypassing the OS driver entirely

**PC = A2DP Source · B203 Headset = A2DP Sink**

---

## Audio pipeline

```
 [PC System Audio]        [Encode]              [Transmit]          [B203 Headset]
 ┌───────────────┐      ┌───────────────┐      ┌───────────────┐    ┌─────────────┐
 │ WASAPI        │      │ SBC Encoder   │      │ AVDTP         │    │ A2DP Sink   │
 │ Loopback      │─PCM─▶│ 44100Hz 16-bt │─frm─▶│ RTP packets   │─L2─▶│ Decode+play │
 │ Capture       │      │ stereo        │      │ PSM 0x0019    │    │             │
 └───────────────┘      └───────────────┘      └───────────────┘    └─────────────┘

 Signaling (separate L2CAP channel):
 DISCOVER → GET_CAPABILITIES → SET_CONFIGURATION → OPEN → START → [media flows]
```

Two separate L2CAP connections to PSM 0x0019: one for AVDTP control, one for RTP/SBC media.

---

## Build phases

| # | Phase | Status |
|---|-------|--------|
| 01 | **Bluetooth transport** — device enumeration, L2CAP socket, AVDTP state machine | 🔶 In progress |
| 02 | **SBC encoder** — frame header parser done; encode stub ready for libsbc/ffmpeg | 🔷 Stub |
| 03 | **WASAPI loopback capture** — event-driven, Pro Audio thread, PCM callback | 🔶 In progress |
| 04 | **Tray service + UI** — device selector, reconnect logic, codec status | ⬜ Not started |

---

## Project structure

```
bluettoth-projet/
├── CMakeLists.txt
├── requirements.txt
└── src/
    ├── main.cpp                    # entry: pick device → negotiate → stream
    ├── bluetooth/
    │   ├── DeviceDiscovery.h/cpp   # enumerate paired BT devices
    │   └── L2capSocket.h/cpp       # RAII AF_BTH socket wrapper
    ├── avdtp/
    │   └── AvdtpSession.h/cpp      # AVDTP signaling + RTP parser
    ├── codec/
    │   └── SbcEncoder.h/cpp        # SBC frame builder (stub → wire to libsbc)
    └── audio/
        └── WasapiCapture.h/cpp     # loopback capture from default output device
```

---

## Requirements

### Tools to install

1. **Visual Studio 2022 Community** — [visualstudio.microsoft.com](https://visualstudio.microsoft.com/vs/community/)
   - Workload: *Desktop development with C++*
   - Component: *Windows 11 SDK (10.0.22621)*
   - Component: *C++ CMake tools for Windows*

2. **Git for Windows** — [git-scm.com](https://git-scm.com/download/win)

3. **Wireshark ≥ 4.0 + USBPcap** — [wireshark.org](https://www.wireshark.org/download/)

### SBC encoder library (pick one)

**Option A — vcpkg + ffmpeg** (fastest path):
```powershell
git clone https://github.com/microsoft/vcpkg
cd vcpkg
bootstrap-vcpkg.bat
vcpkg install ffmpeg:x64-windows
vcpkg integrate install
```
Then uncomment the 3 ffmpeg lines at the bottom of `CMakeLists.txt`.

**Option B — libsbc from BlueZ** (most spec-correct):
```bash
# In WSL2 (Ubuntu 22.04)
sudo apt install libtool autoconf gcc-mingw-w64
git clone https://git.kernel.org/pub/scm/bluetooth/bluez.git
cd bluez/sbc
# cross-compile for Windows with mingw64
# copy sbc.h + libsbc.a → project/third_party/sbc/
```

### Windows SDK libs (ship with the SDK — no extra install)

| Library | Purpose |
|---------|---------|
| `Ws2_32.lib` | Winsock2, AF_BTH sockets |
| `Bthprops.lib` | Device enumeration + pairing |
| `ole32.lib` | COM (required by WASAPI) |
| `avrt.lib` | Pro Audio thread priority |

---

## Build & run

```powershell
# Open: Developer Command Prompt for VS 2022
cd "C:\Users\LENOVO\Documents\bluettoth projet"

# Configure
cmake -B build -G "Visual Studio 17 2022" -A x64

# Build
cmake --build build --config Debug

# Run
build\Debug\VirtualA2DP.exe
```

**Expected Phase 1 output:**
```
=== Virtual A2DP Source — B203 Headset ===

Paired Bluetooth devices:
  [0] B203 Headset  (A4:11:6B:XX:XX:XX)

Connecting to: B203 Headset
[AVDTP] Signaling channel open
[AVDTP] Negotiated SBC: 44100 Hz, 2 ch, bitpool=53
[AVDTP] Media transport channel open
[running] Streaming system audio to B203. Press ENTER to stop.
```

---

## Known friction points

### Windows native A2DP driver conflict
If `connect()` returns `WSAEADDRINUSE` or the headset drops immediately:
> Device Manager → Bluetooth → B203 → Properties → Driver tab → **Disable**

Re-enable when not testing. The OS driver competes for the same L2CAP channel.

### Device must be paired first
`connect()` fails on unpaired devices. Verify the B203 shows as **Paired** in Windows Settings → Bluetooth. The blue LED should hold steady, not flash rapidly.

### AVDTP SET_CONFIGURATION rejection
The rejection response includes an error byte identifying which parameter field failed (AVDTP spec Table 8.14). Don't guess — parse the error code and fix the specific field it names. Use an Android HCI snoop log of a working connection to see what parameters the B203 actually accepts.

---

## Debugging strategy

The most valuable tool at the AVDTP layer is a real traffic capture.

**Android HCI snoop log:**
```bash
# Enable: Developer Options → Bluetooth HCI snoop log
# Connect phone to B203, then:
adb pull /sdcard/Android/data/com.android.bluetooth/files/btsnooplog
# Open in Wireshark → filter: bthci_acl
```

**Windows HCI logging:**
```powershell
netsh bth logging start
# run your test
netsh bth logging stop
# open the .etl file in Wireshark
```

---

## Reference specs & code

| Resource | Why |
|----------|-----|
| **Bluetooth SIG AVDTP 1.3 spec** | Signaling state machine, all packet formats, signal IDs |
| **Bluetooth SIG A2DP 1.4 spec** | SBC codec parameter bit layout for SET_CONFIGURATION |
| BlueZ `profiles/audio/avdtp.c` | Mature, spec-correct reference implementation |
| Microsoft Docs: `ws2bth.h` | Authoritative AF_BTH struct definitions |
| Microsoft Docs: *WASAPI Rendering a Stream* | Loopback capture walkthrough |
| Wireshark AVDTP dissector source | Working field-level parser — best reference for bit positions |

---

*VirtualA2DP · C++17 · Windows 10/11 · AVDTP 1.3 · A2DP 1.4 · SBC*
