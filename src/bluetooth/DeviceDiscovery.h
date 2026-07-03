#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <bluetoothapis.h>
#include <string>
#include <vector>

struct BtDevice {
    BLUETOOTH_ADDRESS address;
    std::wstring name;
    bool connected;
    bool authenticated;
};

// Returns all paired/remembered Bluetooth devices.
std::vector<BtDevice> EnumeratePairedDevices();

// Formats a Bluetooth address as "XX:XX:XX:XX:XX:XX".
std::wstring FormatAddress(const BLUETOOTH_ADDRESS& addr);
