#pragma once
#include "debug.hpp"
#include "ldn_layout.h"
#include <cstddef>
#include <functional>

enum class LANPacketType : u8 {
    Scan,
    ScanResp,
    Connect,
    SyncNetwork,
    RelayHeartbeat,
    /* Same payload as RelayHeartbeat. */
    RelayBye,
};

typedef std::function<int(LANPacketType, const void *, size_t)> ReplyFunc;
typedef std::function<int(LANPacketType, const void *, size_t, ReplyFunc)> MessageCallback;

constexpr int LanSocketPeerClosed = -0xFD23;

class Pollable {
    public:
        virtual int getFd() = 0;
        virtual int onRead() = 0;
        virtual void onClose() = 0;
        static int Poll(Pollable *fds[], size_t nfds, int timeout = 100);
};

struct LANPacketHeader {
    u32 magic;
    LANPacketType type;
    u8 compressed;
    u16 length;
    u16 decompress_length;
    /* Per-socket send counter; 0 = unstamped (stock builds). */
    u16 seq;
};

/* The overlay's UDP room scanner (overlay/source/monitor.cpp) decodes this
   header from raw bytes, so its layout is part of the shared contract. */
static_assert(sizeof(LANPacketHeader) == LDN_PACKET_HEADER_SIZE);
static_assert(offsetof(LANPacketHeader, magic) == LDN_PKT_OFF_MAGIC);
static_assert(offsetof(LANPacketHeader, type) == LDN_PKT_OFF_TYPE);
static_assert(offsetof(LANPacketHeader, compressed) == LDN_PKT_OFF_COMPRESSED);
static_assert(offsetof(LANPacketHeader, length) == LDN_PKT_OFF_LENGTH);
static_assert(offsetof(LANPacketHeader, decompress_length) == LDN_PKT_OFF_DECOMP_LENGTH);
static_assert(offsetof(LANPacketHeader, seq) == LDN_PKT_OFF_SEQ);
static_assert(static_cast<u8>(LANPacketType::Scan) == LDN_PKT_TYPE_SCAN);
static_assert(static_cast<u8>(LANPacketType::ScanResp) == LDN_PKT_TYPE_SCAN_RESP);
static_assert(static_cast<u8>(LANPacketType::Connect) == LDN_PKT_TYPE_CONNECT);
static_assert(static_cast<u8>(LANPacketType::SyncNetwork) == LDN_PKT_TYPE_SYNC_NETWORK);
static_assert(static_cast<u8>(LANPacketType::RelayHeartbeat) == LDN_PKT_TYPE_RELAY_HEARTBEAT);
static_assert(static_cast<u8>(LANPacketType::RelayBye) == LDN_PKT_TYPE_RELAY_BYE);
class LanSocket {
    protected:
        static const int BufferSize = 2048;
        static const u32 LANMagic = 0x11451400;
        static_assert(LANMagic == LDN_PACKET_MAGIC);
        int fd;
        u8 buffer[BufferSize];
        u16 recvSize;
        u16 txSeq = 0;
        u16 rxSeq = 0;
        void resetRecvSize();
        void prepareHeader(LANPacketHeader &header, LANPacketType type);
        int compress(const void *input, size_t input_size, uint8_t *output, size_t *output_size);
        int decompress(const void *input, size_t input_size, uint8_t *output, size_t *output_size);
        int recvPartPacket(u8 *buffer, size_t bufLen, struct sockaddr_in *addr);
        virtual ssize_t recvfrom(void *buf, size_t len, struct sockaddr_in *addr) = 0;
        virtual int sendto(const void *buf, size_t len, struct sockaddr_in *addr) = 0;
    public:
        LanSocket(int fd) : fd(fd), recvSize(0) {};
        ~LanSocket();
        int sendPacket(LANPacketType type, const void *data, size_t size);
        int sendPacket(LANPacketType type, const void *data, size_t size, struct sockaddr_in *addr);
        int recvPacket(MessageCallback callback);
        u16 lastRecvSeq() const { return this->rxSeq; };
        void close();
        bool isClosed() { return this->fd == -1; };
        int getFd() { return this->fd; };
};
class TcpLanSocketBase : public LanSocket {
    protected:
        virtual ssize_t recvfrom(void *buf, size_t len, struct sockaddr_in *addr);
        virtual int sendto(const void *buf, size_t len, struct sockaddr_in *addr);
    public:
        TcpLanSocketBase(int fd) : LanSocket(fd) {};
};
class UdpLanSocketBase : public LanSocket {
    protected:
        virtual u32 getBroadcast() = 0;
        virtual ssize_t recvfrom(void *buf, size_t len, struct sockaddr_in *addr);
        virtual int sendto(const void *buf, size_t len, struct sockaddr_in *addr);
        u16 listenPort;
    public:
        int sendBroadcast(LANPacketType type, const void *data, size_t size);
        int sendBroadcast(LANPacketType type);
        UdpLanSocketBase(int fd, u16 listenPort) : LanSocket(fd), listenPort(listenPort) {};
};
