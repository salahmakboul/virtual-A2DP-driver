# Project: B203 A2DP Source Driver (Open-Source Windows A2DP Sink Companion)

## What this project is

A user-mode Windows application that acts as a Bluetooth A2DP **source**, implementing
the AVDTP/A2DP protocol directly (bypassing the buggy native Intel Bluetooth A2DP driver
stack), to reliably stream PC system audio to a Bluetooth headset (B203) over Bluetooth,
using an existing virtual audio driver (VB-CABLE) as the Windows-facing audio endpoint.

This is a from-scratch, original implementation based on the **public Bluetooth SIG
AVDTP/A2DP specifications**. It is not a reverse-engineering or patch of any specific
existing commercial product — do not reference, port, or adapt code from proprietary/
paid tools. Reference open-source, spec-based implementations (e.g. BlueZ, libsbc) for
architecture guidance, cite what's borrowed vs. original, and respect their licenses if
code is ever directly reused rather than used as a design reference.

## Why this project exists (context for architectural decisions)

The native Windows/Intel Bluetooth A2DP driver fails to complete stream negotiation
with this specific headset (confirmed via extensive diagnosis: PnP layer healthy,
MMDevices registration stuck at DeviceState 8/Unplugged, reproducible across full
driver reinstalls). The fault is isolated to the Intel driver's A2DP negotiation
implementation specifically — not the Bluetooth radio hardware, not Windows' generic
audio subsystem. This project reimplements that negotiation independently to route
around the broken component, similar in spirit to how third-party alternative A2DP
drivers solve this class of problem.

## Architecture (decided, do not revisit without strong justification)

```
[System Audio] -> [WASAPI Loopback Capture] -> [SBC Encoder (libsbc)]
     -> [AVDTP Media Channel] -> [L2CAP Socket] -> [Bluetooth Radio] -> [B203 Headset]

[AVDTP Signaling Channel] handles: Discover, Get Capabilities, Set Configuration,
Open, Start, Suspend, Close — over a separate L2CAP channel from media data.
```

- **Role**: this PC is the AVDTP **SOURCE**. The B203 headset is the **SINK**.
  Do not confuse source/sink responsibilities when implementing the state machine —
  they have different message-initiation rules per spec.
- **Codec**: SBC only, for v1. Do not add AAC/aptX/LDAC until SBC path is fully
  working end-to-end and stable.
- **Audio output to Windows**: via VB-CABLE (existing signed virtual audio driver).
  Do NOT attempt a custom kernel driver / APO in v1 — that's an explicit later-phase
  decision, not part of the current scope.
- **Language**: C++ (raw sockets, Winsock AF_BTH, WASAPI all require this natively).

## Build order (do not skip ahead)

1. Bluetooth device discovery + confirm A2DP sink service present on B203
2. L2CAP socket connection to AVDTP PSM (0x19) — prove raw byte send/recv works
3. AVDTP signaling: Discover + Get Capabilities — parse and log real responses
4. AVDTP Set Configuration with hardcoded SBC params (44.1kHz/stereo/JointStereo/
   8 subbands/16 blocks/Loudness) — confirm device accepts, don't proceed on rejection
5. AVDTP Open + Start — confirm media channel opens cleanly with no data yet
6. Feed a pre-encoded static SBC test file through the media channel — confirm
   audible output on the headset before touching live audio capture
7. WASAPI loopback capture of system audio -> live SBC encode -> live streaming
8. VB-CABLE integration as the user-facing Windows audio device

Each step must produce a verifiable result before moving to the next. Do not
implement steps 6-8 while step 3-5 is still unverified against a real device capture.

## Verification method (required, not optional)

Before trusting any AVDTP message-parsing or construction code, cross-check it
against a real packet capture of a KNOWN-WORKING negotiation (e.g. capture the
phone connecting to the B203 via Android's Bluetooth HCI snoop log, or Wireshark
with a Bluetooth-capable adapter). Do not consider protocol code "done" on the
basis of spec-reading alone — always validate against a real capture.

## Skills reference

When working on a specific layer of this project, consult the matching skill file
in this same directory for detailed guidance, common pitfalls, and reference links:

| Layer | Skill file |
|---|---|
| General C++ patterns needed | `cpp-systems-programming/SKILL.md` |
| Reading/writing any binary packet format | `binary-protocol-parsing/SKILL.md` |
| Bluetooth device discovery, L2CAP sockets | `bluetooth-sockets-l2cap/SKILL.md` |
| AVDTP state machine, A2DP signaling logic | `avdtp-a2dp-implementation/SKILL.md` |
| SBC codec parameters, PCM concepts | `audio-codec-fundamentals/SKILL.md` |
| WASAPI output, VB-CABLE integration | `windows-audio-output/SKILL.md` |

Load the relevant skill file before writing code in that layer — each contains
specific pitfalls this project is likely to hit, based on prior diagnosis of why
the native driver fails.

## Debugging philosophy for this project (carried over from original diagnosis)

- No repeating an action (reinstall, restart, re-pair) unless new evidence justifies it
- Each debugging step tests exactly one hypothesis about exactly one layer
- Before trying a fix, state what success/failure looks like and what the next
  branch is for each outcome
- When a whole approach is exhausted (e.g. multiple attempts at the same layer
  fail), say so explicitly and pivot to a structurally different approach rather
  than repeating variations of a failed idea

## Explicit non-goals for v1

- No AAC/aptX/LDAC codec support
- No custom kernel-mode audio driver / APO
- No GUI beyond a minimal device-selection + status display
- No support for A2DP sink role (receiving audio, not sending)
- No support for multiple simultaneous connected devices
