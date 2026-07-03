---
name: avdtp-a2dp-implementation
description: Use this skill whenever designing or implementing the AVDTP state machine or A2DP signaling logic for the B203 sink project — this is the core, hardest part of the project. Trigger for any question about stream endpoint negotiation, codec configuration messages, or the connect/open/start/suspend stream lifecycle.
---

# AVDTP / A2DP Protocol Implementation

This is the hard core of the project. Everything else (sockets, audio output) is comparatively well-trodden; this state machine is where Intel's own driver failed in your original case, so treat it with real care and don't rush the design phase.

## The state machine, at a high level

AVDTP defines a signaling channel (control messages) separate from the media/streaming channel (actual audio bytes). Your sink implementation needs to handle this sequence, initiated by the SOURCE (the headset, in reverse of normal — wait, for a SINK role you are the one *receiving* audio, so the headset/phone acts as source and connects to you... but note: for THIS project, since B203 is a headset that receives audio from your PC, your PC is the SOURCE and B203 is the SINK. Confirm this direction explicitly before designing, since source and sink have different responsibilities in the spec and mixing them up early wastes significant time):

1. **Signaling channel connect** (L2CAP connection to PSM 0x19) — covered in the bluetooth-sockets-l2cap skill
2. **Discover** — source asks sink "what stream endpoints do you have?" (a headset usually has one: an audio sink endpoint)
3. **Get Capabilities** — source asks that endpoint "what codecs/configs do you support?" (sink responds with supported codecs — SBC is mandatory, so every device supports it, which is why building for SBC-only first is correct)
4. **Set Configuration** — source picks a codec + parameters (sample rate, channels, bitpool range for SBC) and tells the sink "we're using this"
5. **Open** — establishes the actual media transport channel (a second L2CAP channel, separate from signaling)
6. **Start** — signals "begin streaming now"
7. **Media data flows** — raw SBC-encoded audio frames sent over the media channel, NOT the signaling channel
8. **Suspend/Close/Abort** — various ways the stream can pause or end

## Design before code — required diagram

Before writing implementation code, produce (on paper, whiteboard, or a simple state diagram tool) an explicit state machine with:
- Named states: `Idle`, `SignalingConnected`, `Discovered`, `Configured`, `MediaChannelOpen`, `Streaming`, `Suspended`
- Every valid transition and what triggers it (message sent/received)
- Every error transition — what happens if a step times out, or the peer rejects a configuration

This diagram is your single source of truth during implementation. When something breaks during testing, your first move is checking whether the real device's behavior matches an edge of this diagram or reveals a case you didn't model.

## Direction-specific note for this project

Since your PC needs to be the audio SOURCE (sending music/system audio TO the B203 sink), you are implementing the SOURCE role of AVDTP, not the sink role. Double check this against Windows' own limitation you found earlier (Intel's documentation noting Windows' native stack doesn't support A2DP sink role, only source) — this actually confirms you want SOURCE, which is good news: it means you're not fighting an OS-level limitation, you're re-implementing what Intel's driver already does but failing to do correctly for your headset.

## Practical build order

1. Implement Discover + Get Capabilities first, and just print what the B203 reports — no streaming yet, just prove you can talk to it and parse a real response
2. Implement Set Configuration with hardcoded SBC parameters (44.1kHz, stereo, standard bitpool range) and confirm the device accepts it (watch for a rejection/error response — that tells you your parameter encoding is wrong)
3. Implement Open + Start, and at this point just log "media channel should be receiving nothing yet since we're not sending" — confirm the channel opens without dropping
4. Only then, feed actual encoded SBC audio (start with a pre-encoded test file, not live system audio) into the media channel and confirm the headset produces sound
5. Last: hook up live audio capture (WASAPI loopback capture from system audio) as the actual SBC encoder input

## Debugging this layer

- Capture the SAME negotiation from a device that already works with the B203 (your phone) using Android's Bluetooth HCI snoop log, and diff it against your implementation's message sequence byte-for-byte. This is far more valuable than reasoning about the spec in the abstract — real captures reveal parameter values, timing, and quirks specs describe ambiguously.
- If the B203 rejects your Set Configuration, the response includes an error code and which parameter was rejected — don't guess, parse that error field per spec and fix the specific parameter it names

## Reference resources
- Bluetooth SIG AVDTP specification (primary source, non-negotiable — read the actual PDF, don't rely on summaries)
- Bluetooth SIG A2DP specification (for SBC-specific codec parameter encoding — this is a separate document from AVDTP itself)
- BlueZ (Linux Bluetooth stack) source code, specifically its `profiles/audio/avdtp.c` — even though it's Linux, its AVDTP state machine implementation is a mature, spec-correct reference for the message flow logic, useful to cross check your own state machine design against
