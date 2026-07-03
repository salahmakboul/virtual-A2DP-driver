#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <winsock2.h>
#include <ws2bth.h>
#include <bluetoothapis.h>
#include <cstdint>
#include <vector>

// RAII wrapper around a Winsock AF_BTH / BTHPROTO_L2CAP socket.
class L2capSocket {
public:
    L2capSocket(BLUETOOTH_ADDRESS addr, uint16_t psm);
    ~L2capSocket();

    L2capSocket(const L2capSocket&) = delete;
    L2capSocket& operator=(const L2capSocket&) = delete;

    void Connect();
    void Send(const std::vector<uint8_t>& data);
    // Returns received bytes; throws on socket error or graceful close.
    std::vector<uint8_t> Recv(int maxBytes = 4096);
    void Close();

    bool IsConnected() const { return m_connected; }
    SOCKET Native() const { return m_sock; }

private:
    BLUETOOTH_ADDRESS m_addr;
    uint16_t          m_psm;
    SOCKET            m_sock      = INVALID_SOCKET;
    bool              m_connected = false;
};
