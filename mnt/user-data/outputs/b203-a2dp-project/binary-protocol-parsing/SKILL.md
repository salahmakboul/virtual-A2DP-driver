---
name: binary-protocol-parsing
description: Use this skill whenever implementing or debugging any binary wire protocol (AVDTP, L2CAP, A2DP signaling packets) for the B203 project. Covers how to translate a protocol spec's byte/bit tables into correct parsing and construction code. Trigger whenever the user pastes a spec excerpt, describes a packet format, or is debugging why a parsed field looks wrong.
---

# Binary Protocol Parsing

This is the skill that turns "I read the spec" into "I wrote code that matches the spec exactly." It's a distinct skill from general programming — most bugs in this project will come from small misreadings of a spec table, not from broken C++.

## The core workflow, every time

1. **Find the exact byte/bit table in the spec.** AVDTP/A2DP specs (Bluetooth SIG PDFs) describe packets as tables: byte offset, bit range, field name, meaning. Never guess a layout from memory or a blog post — always trace back to the actual spec table.

2. **Draw it out before coding.** For every new packet type, sketch:
   ```
   Byte 0: [Transaction Label: 4 bits][Packet Type: 2 bits][Message Type: 2 bits]
   Byte 1: [Signal Identifier: 6 bits][RFA: 2 bits]
   Byte 2+: payload, variable length depending on Signal Identifier
   ```
   This sketch is your source of truth while coding — refer back to it, don't trust your memory of it after the first pass.

3. **Write a parser function per packet type**, not one giant generic parser. Small, named functions (`parse_avdtp_header`, `parse_stream_end_point_discovery_response`) are far easier to verify against the spec table one at a time.

4. **Verify against a known-good capture**, not just logic. This is the single highest-leverage step: capture a real negotiation (e.g., your phone connecting to the B203) with Wireshark + a Bluetooth HCI snoop log, then confirm your parser produces identical field values for that exact byte sequence. Logic review alone misses subtle bit-order mistakes; a real capture catches them immediately.

## Common failure patterns to watch for specifically

- **Off-by-one in bit position**: "bits 4-7" vs "bits 3-6" — always double check whether the spec numbers bits 0-7 or 1-8, and whether bit 0 is the most or least significant
- **Confusing "byte order in the field" with "byte order of the whole message"**: some multi-byte fields are big-endian even inside an otherwise little-endian-oriented capture
- **Variable-length fields**: many AVDTP capability fields have a length byte immediately followed by that many bytes — a classic off-by-one here corrupts every field after it
- **Optional/conditional fields**: some fields only appear if a preceding flag bit is set — your parser must branch, not assume a fixed layout

## Practical tools

- **Wireshark with Bluetooth support** — capture real Bluetooth traffic (requires either a supported adapter in monitor mode, or Windows' built-in Bluetooth HCI logging enabled via `btvs` / `netsh bth` logging, or capturing from an Android phone's built-in "Bluetooth HCI snoop log" developer option, which is often the easiest path)
- **A hex dump habit**: whenever a field parses wrong, print the raw bytes in hex first, manually work out what the value *should* be by hand, then compare against what your code produced — never debug a "wrong value" without seeing the raw bytes first

## Self-check exercise before starting AVDTP specifically

Pick a simpler, shorter binary format to practice on first — a BMP file header or a WAV file header are both short, well-documented, and let you practice the exact skill (spec table → parser function → verify against real file) without Bluetooth's complexity layered on top. If you can correctly parse a WAV header's sample rate/bit depth/channel fields from raw bytes without looking at example code, you're ready for AVDTP.

## Reference resources
- Bluetooth SIG official AVDTP specification PDF (bluetooth.com — free, look for "Audio/Video Distribution Transport Protocol")
- Bluetooth SIG A2DP specification PDF (defines SBC codec parameter encoding specifically)
- Wireshark's Bluetooth protocol dissector source code (github.com/wireshark/wireshark) — reading their existing AVDTP parser is one of the best references for exact field layouts, since it's a working, spec-verified implementation
