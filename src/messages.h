#ifndef MESSAGES_H
#define MESSAGES_H

#include <cstdint>
#include <sys/socket.h>
#include <unistd.h>

// Message types for Tracker
enum class TrackerMsgType : uint8_t {
    REGISTER = 1,
    FIND = 2,
    LIST = 3,
    UNREGISTER = 4
};

struct TrackerReqHeader {
    TrackerMsgType type;
};

struct RegisterFileReq {
    char filename[256];
    uint32_t filesize;
    uint16_t peer_port;
    char announce_ip[64];
};

struct FindFileReq {
    char filename[256];
};

struct PeerInfo {
    char ip[64];
    uint16_t port;
};

// Message types for Peer-to-Peer
enum class PeerMsgType : uint8_t {
    HANDSHAKE = 1,
    DOWNLOAD_REQ = 2,
    CHUNK_DATA = 3,
    CHUNK_END = 4,
    FILE_NOT_FOUND = 5,
    FILE_SIZE = 6,
    HANDSHAKE_INIT = 7,
    HANDSHAKE_RESP = 8,
};

struct PeerHeader {
    PeerMsgType type;
    uint32_t length; // Length of following payload
};

inline bool send_all(int socket, const void* buffer, size_t length) {
    const char* ptr = static_cast<const char*>(buffer);
    while (length > 0) {
        ssize_t i = send(socket, ptr, length, 0);
        if (i < 1) return false;
        ptr += i;
        length -= i;
    }
    return true;
}

inline bool recv_all(int socket, void* buffer, size_t length) {
    char* ptr = static_cast<char*>(buffer);
    while (length > 0) {
        ssize_t i = recv(socket, ptr, length, 0);
        if (i < 1) return false;
        ptr += i;
        length -= i;
    }
    return true;
}

#endif
