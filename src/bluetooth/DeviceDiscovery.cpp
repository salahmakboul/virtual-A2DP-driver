#include "DeviceDiscovery.h"
#include <sstream>
#include <iomanip>

#pragma comment(lib, "Bthprops.lib")

std::vector<BtDevice> EnumeratePairedDevices() {
    BLUETOOTH_DEVICE_SEARCH_PARAMS params = {};
    params.dwSize              = sizeof(params);
    params.fReturnAuthenticated = TRUE;
    params.fReturnRemembered    = TRUE;
    params.fReturnConnected     = TRUE;

    BLUETOOTH_DEVICE_INFO info = {};
    info.dwSize = sizeof(info);

    std::vector<BtDevice> devices;

    HBLUETOOTH_DEVICE_FIND hFind = BluetoothFindFirstDevice(&params, &info);
    if (!hFind)
        return devices;

    do {
        BtDevice dev;
        dev.address       = info.Address;
        dev.name          = info.szName;
        dev.connected     = !!info.fConnected;
        dev.authenticated = !!info.fAuthenticated;
        devices.push_back(dev);
    } while (BluetoothFindNextDevice(hFind, &info));

    BluetoothFindDeviceClose(hFind);
    return devices;
}

std::wstring FormatAddress(const BLUETOOTH_ADDRESS& addr) {
    const auto& b = addr.rgBytes;
    std::wostringstream ss;
    ss << std::uppercase << std::hex << std::setfill(L'0');
    // rgBytes is little-endian: index 5 is most significant
    for (int i = 5; i >= 0; --i) {
        ss << std::setw(2) << static_cast<unsigned>(b[i]);
        if (i > 0) ss << L':';
    }
    return ss.str();
}
