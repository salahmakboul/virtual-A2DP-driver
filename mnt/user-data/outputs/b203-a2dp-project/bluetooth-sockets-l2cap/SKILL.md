---
name: bluetooth-sockets-l2cap
description: Use this skill whenever writing code that opens raw Bluetooth sockets, discovers devices, or communicates over L2CAP on Windows for the B203 A2DP sink project. Covers Winsock AF_BTH sockets and the Windows Bluetooth API layers. Trigger for any device-discovery code, connection code, or L2CAP channel work.
---

# Bluetooth Sockets & L2CAP on Windows

This is the transport layer beneath AVDTP. AVDTP messages ride on top of L2CAP channels, which ride on top of the Bluetooth radio connection. Get this layer solid before writing any AVDTP logic — you need a reliable byte pipe first.

## Core concepts to understand before coding

- **L2CAP** = Logical Link Control and Adaptation Protocol — Bluetooth's equivalent of a socket/stream, identified by a Protocol/Service Multiplexer (PSM). AVDTP has a well-known PSM (0x0019 / 25) — you connect an L2CAP channel to that PSM on the target device.
- **SDP (Service Discovery Protocol)** — before connecting, you query the device to confirm it actually offers the A2DP sink/source service and get any service-specific parameters. You'll do this once per device, not per connection.
- **Windows exposes two API surfaces**: the modern `Windows.Devices.Bluetooth` (WinRT/UWP-style, higher level, easier for discovery) and raw **Winsock with `AF_BTH`** address family (lower level, needed for actual L2CAP socket control). You'll likely use WinRT APIs for discovery/pairing status and raw Winsock for the actual L2CAP data channel.

## Practical build order

1. **Device discovery**: enumerate paired/nearby Bluetooth devices, filter for your B203 by name or address. Use `Windows.Devices.Enumeration.DeviceInformation.FindAllAsync` with a Bluetooth selector, or `BluetoothDevice.FromIdAsync`.

2. **Confirm A2DP sink service is present**: query the device's advertised services (via `BluetoothDevice.GetRfcommServicesAsync` for RFCOMM-based checks, or a raw SDP query) — you're specifically checking for the Advanced Audio Distribution service class UUID.

3. **Open a raw L2CAP socket to PSM 0x19**: this is where you drop to Winsock directly.
   ```cpp
   SOCKET s = socket(AF_BTH, SOCK_SEQPACKET, BTHPROTO_L2CAP);
   SOCKADDR_BTH addr = {0};
   addr.addressFamily = AF_BTH;
   addr.btAddr = /* target device's 48-bit BT address */;
   addr.serviceClassId = /* AVDTP PSM here, platform-specific field setup */;
   connect(s, (SOCKADDR*)&addr, sizeof(addr));
   ```
   (Exact struct field usage varies by SDK version — verify against current `ws2bth.h` header, don't trust memorized field names.)

4. **Read/write loop**: once connected, `send()`/`recv()` raw bytes — these bytes ARE your AVDTP messages, which you hand off to the binary-protocol-parsing layer.

## Common pitfalls specific to this layer

- **Pairing vs connection are different states.** A device can be "paired" in Windows settings but you still need to establish your own socket-level connection for your custom L2CAP channel — Windows' native pairing doesn't automatically give your raw socket a connection.
- **Windows may have the native Bluetooth A2DP driver already grabbing the connection** — if Windows' built-in `microsoft_bluetooth_a2dp_src.inf` driver is active for this device, it may compete for the connection. You may need to either disable/prevent it from claiming the device, or specifically target the RFCOMM/L2CAP channel your code opens independently of what the native driver does. This needs empirical testing — expect friction here.
- **Firewall/permission prompts**: raw Bluetooth socket access sometimes requires app capability declarations if running under certain security contexts — plain admin desktop app should be fine, but keep this in mind if you hit unexplained permission errors.

## Exit criteria for this skill/phase

You're done with this layer when you can reliably: discover the B203, open an L2CAP connection to its AVDTP PSM, send a raw test byte sequence, and receive a raw response — even if you don't yet understand what the response *means*. That understanding is the next skill (binary-protocol-parsing applied specifically to AVDTP).

## Reference resources
- Microsoft Docs: "Bluetooth and Windows Sockets" (search docs.microsoft.com)
- `ws2bth.h` header file (part of Windows SDK) — the authoritative source for exact struct definitions, more reliable than any blog post
- Bluetooth SIG "Core Specification" Volume 3, Part A (L2CAP) — for understanding the underlying channel semantics
