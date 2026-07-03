---
name: audio-codec-fundamentals
description: Use this skill whenever working with SBC encoding/decoding, PCM audio concepts, or codec parameter negotiation for the B203 project. Trigger for any question about sample rates, bit depth, subbands, bitpool, or why decoded audio sounds wrong (distorted, wrong pitch, wrong channel).
---

# Audio Codec Fundamentals (SBC-focused)

You don't need DSP-engineer-level math for this project, but you need enough to: correctly negotiate codec parameters, correctly configure an SBC encoder, and diagnose audio-quality bugs by ear/waveform instead of guessing.

## Core PCM concepts (the "plain" format on both ends)

- **Sample rate**: how many amplitude measurements per second (44100 Hz = CD quality — this is what you'll use, matches what you saw in the working driver's config screenshot)
- **Bit depth**: how many bits represent each sample's amplitude (16-bit is standard, gives you the -32768 to 32767 integer range per sample)
- **Channels**: interleaved for stereo — sample order is Left, Right, Left, Right... in the raw buffer, not all-Left-then-all-Right
- PCM is what your final WASAPI buffer and what your SBC decoder's output both are — it's the "plain" intermediate format everything converts to/from

## SBC (Subband Coding) — why A2DP mandates it

SBC is deliberately simple and computationally cheap (designed for low-power Bluetooth headsets in the 1990s/2000s), which is exactly why it's the one codec every A2DP device must support. This makes it the right starting point for your project — AAC/aptX/LDAC are all "better quality" but proprietary/patent-encumbered/optional, adding real complexity for a marginal gain at this stage.

### Key SBC parameters you'll negotiate via AVDTP Set Configuration

- **Sampling frequency**: 16/32/44.1/48 kHz — use 44.1kHz to match standard music sources
- **Channel mode**: Mono / Dual Channel / Stereo / Joint Stereo — Joint Stereo is what you saw in the working driver's screenshot; it's a mild bandwidth-saving trick exploiting similarity between L/R channels, good default
- **Block length**: how many samples are grouped per encoding block (4/8/12/16) — 16 is common
- **Subbands**: 4 or 8 — 8 gives better quality, matches what you saw in the reference screenshot
- **Allocation method**: Loudness or SNR — affects how bits are distributed across subbands; Loudness is the more commonly used default and what you saw working
- **Bitpool**: controls overall bitrate/quality — higher = better quality + more bandwidth; there's a min/max range negotiated, and picking a value too high for the connection can cause dropouts

These aren't arbitrary — they must be encoded into specific bit-packed fields in the AVDTP Set Configuration message exactly per the A2DP spec's SBC Codec-Specific Information Elements table. This is where binary-protocol-parsing skill and this skill intersect directly.

## Decoding vs encoding — which direction you actually need

Since your PC is the AVDTP source (per the direction analysis in the AVDTP skill), you need an **SBC encoder** (PCM → SBC, to send to headset), not a decoder. This is the reverse of what a naive reading of "build a sink" might suggest — confirm this before spending time on the wrong direction of codec code.

## Practical approach — don't write an SBC codec from scratch

SBC encoding/decoding is well-specified but fiddly (subband filterbank math, quantization tables). Use an existing, well-tested open-source SBC library rather than reimplementing the codec math yourself:
- **libsbc** (used by BlueZ, PulseAudio) — mature, spec-compliant, permissively licensed
- Link it into your C++ project rather than reinventing subband filtering — this lets you focus your original engineering effort on the AVDTP state machine (the actually novel part of this project) rather than reproducing a 20-year-old solved codec

## Debugging audio-quality symptoms

- **Static/crackling**: usually a bitpool set too high for the actual radio link quality, or buffer underruns in the WASAPI stage — isolate by testing at a conservative low bitpool first
- **Pitch/speed wrong**: sample rate mismatch between what you told WASAPI vs. what you actually encoded — check both configuration points match
- **Only one channel / swapped channels**: interleaving bug in either your PCM capture or your encoder input — verify with a mono test tone panned hard left vs. hard right

## Reference resources
- Bluetooth SIG A2DP spec, Appendix B (SBC codec details, though the full SBC spec is technically a separate normative reference within it)
- `libsbc` source and its example encoder/decoder usage (part of the sbc project, also included in BlueZ source tree)
- A "SBC bitstream" explainer article (search "SBC codec bitstream Bluetooth explained") for a gentler intro before diving into the raw spec tables
