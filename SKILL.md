---
name: cpp-systems-programming
description: Use this skill whenever writing or reviewing C++ code for the B203 A2DP sink project (or any low-level Windows systems code involving raw sockets, manual buffers, or binary data). Covers the specific C++ subset needed for network/audio driver work — not general C++ app development. Trigger whenever the user is working on socket code, buffer parsing, struct-based protocol data, or asks "how do I do X in C++" in the context of this project.
---

# C++ for Systems/Protocol Programming

This project needs a specific, narrow slice of C++ — not the whole language. Don't over-invest in features you won't use (templates, exceptions-heavy design, STL containers everywhere). Focus on the list below.

## Core competencies required

### 1. Manual memory & buffers
- Raw pointers, `new`/`delete` (or better: `std::vector<uint8_t>` / `std::unique_ptr` for safety without losing control)
- Reading/writing byte buffers: `memcpy`, pointer arithmetic, `reinterpret_cast`
- Understanding a buffer as "just bytes" that you reinterpret as different types depending on protocol context

### 2. Fixed-width integer types
- Always use `uint8_t`, `uint16_t`, `uint32_t` (from `<cstdint>`) for protocol fields — never bare `int`/`char` where exact size matters
- Understand why: a Bluetooth packet field is defined as "exactly 2 bytes," not "however big `int` happens to be on this platform"

### 3. Bit manipulation
- Bitwise AND/OR/XOR/shift (`&`, `|`, `^`, `<<`, `>>`) to pack/unpack fields smaller than a byte
- Example pattern you WILL use constantly:
  ```cpp
  uint8_t byte0 = buffer[0];
  uint8_t message_type = (byte0 >> 4) & 0x0F;  // top 4 bits
  uint8_t packet_type  = byte0 & 0x0F;          // bottom 4 bits
  ```

### 4. Endianness
- Network/Bluetooth protocols are often big-endian; x86 Windows is little-endian
- Know how to convert: `ntohs`/`htons` (from Winsock) for 16-bit, manual shifting for anything non-standard
- This is a classic silent-bug source — a field will "look wrong" and it's almost always a byte-order mistake

### 5. Structs for protocol layout (with caution)
- You CAN define a struct matching a packet layout and use `#pragma pack(push, 1)` to prevent compiler padding — but treat this as a shortcut, not a crutch. Always verify actual byte layout with a debugger/hex dump before trusting it.
- Prefer explicit byte-by-byte parsing functions over struct-overlay when correctness matters more than convenience (it usually does here).

### 6. Windows API calling conventions
- Comfortable reading MSDN-style signatures: `HRESULT`, `LPCWSTR`, `DWORD`, out-parameters via pointers
- Error handling pattern: check return codes / `HRESULT`, use `GetLastError()`, don't assume success

### 7. Basic concurrency
- You'll need at least one background thread (reading the Bluetooth socket continuously while the rest of the app does other things)
- `std::thread`, basic mutex/lock usage (`std::mutex`, `std::lock_guard`) — just enough to safely pass decoded audio buffers between threads

## What you do NOT need deep mastery of
- Template metaprogramming
- Complex STL algorithms
- Modern C++20/23 features (coroutines, ranges) — nice but not required
- Exception-heavy architecture — prefer explicit error codes/returns for driver-adjacent code, it's the idiomatic style in this domain anyway

## Self-check exercise before starting the real project
Write a small standalone program that:
1. Defines a fake 4-byte "packet": `[type:4bits][flags:4bits][length:1byte][payload:2bytes]`
2. Packs it into a `uint8_t` buffer manually with bit shifting
3. Parses it back out into separate variables
4. Prints both to confirm round-trip correctness

If this feels awkward or you have to look up bit-shift syntax repeatedly, spend 2-3 more days on plain C++ bit manipulation exercises before touching AVDTP — this operation happens dozens of times in real protocol code.

## Reference resources
- learncpp.com — sections on bitwise operators, pointers, and structs specifically
- Microsoft's C++ Winsock tutorial (docs.microsoft.com, search "Winsock client tutorial") for the calling-convention style you'll be reading constantly
