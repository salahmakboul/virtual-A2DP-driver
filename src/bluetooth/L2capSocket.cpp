#include "L2capSocket.h"
#include <stdexcept>
#include <string>

#pragma comment(lib, "Ws2_32.lib")

namespace {

void EnsureWsa() {
    static bool initialized = false;
    if (initialized) return;
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        throw std::runtime_error("WSAStartup failed");
    initialized = true;
}

std::string WsaError(const char* ctx) {
    return std::string(ctx) + " (WSAError " + std::to_string(WSAGetLastError()) + ")";
}

} // namespace

L2capSocket::L2capSocket(BLUETOOTH_ADDRESS addr, uint16_t psm)
    : m_addr(addr), m_psm(psm) {
    EnsureWsa();
}

L2capSocket::~L2capSocket() {
    Close();
}

void L2capSocket::Connect() {
    m_sock = socket(AF_BTH, SOCK_SEQPACKET, BTHPROTO_L2CAP);
    if (m_sock == INVALID_SOCKET)
        throw std::runtime_error(WsaError("socket() failed"));

    SOCKADDR_BTH sa   = {};
    sa.addressFamily  = AF_BTH;
    sa.btAddr         = m_addr.ullLong;
    sa.port           = m_psm;
    sa.serviceClassId = GUID_NULL;

    if (connect(m_sock, reinterpret_cast<SOCKADDR*>(&sa), sizeof(sa)) == SOCKET_ERROR)
        throw std::runtime_error(WsaError("L2CAP connect() failed"));

    m_connected = true;
}

void L2capSocket::Send(const std::vector<uint8_t>& data) {
    if (send(m_sock,
             reinterpret_cast<const char*>(data.data()),
             static_cast<int>(data.size()), 0) == SOCKET_ERROR)
        throw std::runtime_error(WsaError("L2CAP send() failed"));
}

std::vector<uint8_t> L2capSocket::Recv(int maxBytes) {
    std::vector<uint8_t> buf(maxBytes);
    int n = recv(m_sock, reinterpret_cast<char*>(buf.data()), maxBytes, 0);
    if (n == SOCKET_ERROR)
        throw std::runtime_error(WsaError("L2CAP recv() failed"));
    if (n == 0)
        throw std::runtime_error("L2CAP connection closed by remote");
    buf.resize(static_cast<size_t>(n));
    return buf;
}

void L2capSocket::Close() {
    if (m_sock != INVALID_SOCKET) {
        closesocket(m_sock);
        m_sock      = INVALID_SOCKET;
        m_connected = false;
    }
}
