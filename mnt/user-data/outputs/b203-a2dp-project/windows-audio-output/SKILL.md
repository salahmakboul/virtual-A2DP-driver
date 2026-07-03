---
name: windows-audio-output
description: Use this skill whenever writing code that outputs decoded PCM audio to a Windows playback device for the B203 project, including WASAPI usage and virtual audio cable integration. Trigger for any audio-buffer-writing code, device enumeration for playback, or questions about getting sound to actually play on Windows.
---

# Windows Audio Output (WASAPI + Virtual Cable)

This is the last stage of the pipeline: decoded PCM samples need to become actual sound Windows plays. Per the project's architecture decision, we route through an existing virtual audio driver (VB-CABLE) rather than writing a custom driver — this skill covers exactly that path.

## Core concept: WASAPI is just "write bytes to a buffer, repeatedly"

WASAPI (Windows Audio Session API) is the modern low-level audio API. Once you have a target device (VB-CABLE's virtual input), the pattern is always:

1. Enumerate audio render devices, find "CABLE Input"
2. Activate an `IAudioClient` on that device
3. Negotiate a format (sample rate, bit depth, channel count) — must match or be convertible to what your decoded PCM produces
4. Get an `IAudioRenderClient` buffer interface
5. In a loop: get available buffer space, write your PCM samples into it, release the buffer
6. Handle timing — WASAPI buffers are finite size; you must keep feeding them at the right rate or you'll get underruns (silence gaps) or need to throttle if you produce data faster than playback consumes it

## Practical build order

1. **Install VB-CABLE** (free, from vb-audio.com) — confirm "CABLE Input" and "CABLE Output" appear in Windows Sound settings first, before writing any code
2. **Write a minimal WASAPI test**: play a pre-recorded WAV file's raw PCM data into CABLE Input, confirm you can hear it by setting CABLE Output as your default playback device temporarily (or route it via Windows' "Listen to this device" on CABLE Output's Recording-tab equivalent)
3. **Only after that works**, replace "read PCM from WAV file" with "read PCM from your SBC decoder's output buffer" — same WASAPI code, different data source

## Buffer format matching — the detail that trips people up

Your SBC decoder will output PCM at whatever sample rate/channel config was negotiated during AVDTP setup (commonly 44.1kHz stereo, 16-bit). WASAPI wants you to either:
- Match that exact format when you initialize the audio client (`IAudioClient::Initialize` with a matching `WAVEFORMATEX`), or
- Let WASAPI's engine do format conversion (shared mode with `AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM`)

For this project, matching the format exactly (no conversion) is simpler and avoids a whole class of subtle resampling bugs — configure your `WAVEFORMATEX` to exactly mirror what your AVDTP negotiation agreed to with the headset.

## Threading consideration

Your Bluetooth receive loop, SBC decoder, and WASAPI write loop are three different rate-dependent processes. Use a thread-safe ring buffer (or simple mutex-protected queue) between "decoder produces PCM" and "WASAPI consumes PCM" — don't try to call WASAPI directly from your Bluetooth receive thread, keep them decoupled so a network hiccup doesn't directly stall your audio output timing.

## Common pitfalls

- **Forgetting `CoInitializeEx`**: WASAPI is COM-based; every thread that touches it needs COM initialized first, or calls silently fail or crash
- **Wrong sharing mode**: use shared mode (not exclusive) so your program doesn't lock out all other audio on the system — exclusive mode is for pro-audio low-latency use cases you don't need here
- **Buffer underrun from a slow decode loop**: if your SBC decode + AVDTP receive can't keep up with real-time audio rate, you'll hear stutter — profile this early, don't assume it's fast enough

## Reference resources
- Microsoft Docs: "WASAPI" render client tutorial (docs.microsoft.com, search "Rendering a Stream")
- VB-CABLE documentation (vb-audio.com/Cable) for install/config specifics
- Microsoft's `RenderSharedTimerDriven` sample (part of Windows-classic-samples on GitHub) — a complete, working minimal WASAPI render example worth reading end to end before writing your own
