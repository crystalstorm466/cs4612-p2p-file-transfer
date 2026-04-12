#include "peer.h"
#include "messages.h"
#include "crypto_utils.h"

#include <iostream>
#include <fstream>
#include <filesystem>
#include <cstring>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netdb.h>

Peer::Peer(const std::string& tracker_ip, int tracker_port, int local_port, const std::string& announce_ip)
    : m_tracker_ip(tracker_ip), m_tracker_port(tracker_port), m_local_port(local_port), m_announce_ip(announce_ip), m_running(false) {
    m_seeder_sock = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(m_seeder_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in seeder_addr{};
    seeder_addr.sin_family = AF_INET;
    seeder_addr.sin_addr.s_addr = INADDR_ANY;
    seeder_addr.sin_port = htons(m_local_port);

    if (bind(m_seeder_sock, (struct sockaddr*)&seeder_addr, sizeof(seeder_addr)) < 0) {
        throw std::runtime_error("Peer seeder bind failed");
    }
}

// Peer::~Peer() {
//     m_running = false;
//     close(m_seeder_sock);
//     if (m_seeder_thread.joinable()) {
//         m_seeder_thread.join();
//     }
// }

Peer::~Peer() {
    stop();
}
void Peer::stop() {
    // Only run if we are actually running
    if (!m_running) return;
    m_running = false;

    // 1. Trigger shutdown to stop new connections at the OS level
    shutdown(m_seeder_sock, SHUT_RDWR);

    // 2. The "Wakeup Call": Connect to ourselves to unblock accept()
    int dummy_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (dummy_sock >= 0) {
        sockaddr_in loopback{};
        loopback.sin_family = AF_INET;
        loopback.sin_addr.s_addr = inet_addr("127.0.0.1");
        loopback.sin_port = htons(m_local_port);

        // Set a tiny timeout so connect doesn't hang if the port is already closed
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 100000; // 100ms
        setsockopt(dummy_sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&tv, sizeof tv);

        connect(dummy_sock, (struct sockaddr*)&loopback, sizeof(loopback));
        close(dummy_sock);
    }

    // 3. Join the thread
    if (m_seeder_thread.joinable()) {
        m_seeder_thread.join();
    }

    // 4. Final cleanup
    if (m_seeder_sock >= 0) {
        close(m_seeder_sock);
        m_seeder_sock = -1;
    }
}
int Peer::connect_to_tracker() {
    struct addrinfo hints{}, *res;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(m_tracker_ip.c_str(), std::to_string(m_tracker_port).c_str(), &hints, &res) != 0) {
        return -1;
    }

    int sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (sock < 0) {
        freeaddrinfo(res);
        return -1;
    }

    if (connect(sock, res->ai_addr, res->ai_addrlen) < 0) {
        close(sock);
        freeaddrinfo(res);
        return -1;
    }

    freeaddrinfo(res);
    return sock;
}

void Peer::start_seeder() {
    if (listen(m_seeder_sock, 10) < 0) {
        throw std::runtime_error("Peer seeder listen failed");
    }
    m_running = true;
    m_seeder_thread = std::thread(&Peer::seeder_loop, this);
}

void Peer::seeder_loop() {
    while (m_running) {
        sockaddr_in peer_addr{};
        socklen_t peer_len = sizeof(peer_addr);
        int peer_sock = accept(m_seeder_sock, (struct sockaddr*)&peer_addr, &peer_len);
        if (!m_running) {
            if (peer_sock < 0) close(peer_sock);
            break;
        }
        if (peer_sock < 0 ) continue;
        std::thread(&Peer::handle_peer_connection, this, peer_sock).detach();
    }
}

void Peer::handle_peer_connection(int sock) {
    auto crypto = std::make_unique<P2PCrypto>();

    PeerHeader header;
    if (!recv_all(sock, &header, sizeof(header)) || header.type != PeerMsgType::HANDSHAKE) {
        close(sock); return;
    }

    std::vector<uint8_t> peer_pub(header.length);
    if (!recv_all(sock, peer_pub.data(), header.length)) {
        close(sock); return;
    }

    auto my_pub = crypto->get_public_key();
    header.type = PeerMsgType::HANDSHAKE;
    header.length = my_pub.size();
    send_all(sock, &header, sizeof(header));
    send_all(sock, my_pub.data(), my_pub.size());

    crypto->derive_shared_secret(peer_pub);

    // Receive download request (Encrypted)
    uint32_t enc_req_len = 0;
    if (!recv_all(sock, &enc_req_len, sizeof(enc_req_len))) { close(sock); return; }
    
    std::vector<uint8_t> req_data(enc_req_len);
    if (!recv_all(sock, req_data.data(), enc_req_len)) { close(sock); return; }

    if (!crypto->decrypt(req_data, 1)) { close(sock); return; }

    std::string filename(reinterpret_cast<char*>(req_data.data()), req_data.size());
    std::cout << std::unitbuf << "\n[Seeder] Peer requested file: " << filename << "\n";

    std::ifstream fs(filename, std::ios::binary);
    if (!fs) {
        header.type = PeerMsgType::FILE_NOT_FOUND;
        header.length = 0;
        send_all(sock, &header, sizeof(header));
        close(sock);
        return;
    }

    uint64_t file_size = std::filesystem::file_size(filename);
    header.type = PeerMsgType::FILE_SIZE;
    header.length = sizeof(file_size);
    send_all(sock, &header, sizeof(header));
    send_all(sock, &file_size, sizeof(file_size));

    header.type = PeerMsgType::CHUNK_DATA;
    uint64_t nonce_counter = 2;
    std::vector<uint8_t> buffer(4096);
    
    while (fs.good()) {
        fs.read(reinterpret_cast<char*>(buffer.data()), buffer.size());
        size_t bytes_read = fs.gcount();
        if (bytes_read == 0) break;

        std::vector<uint8_t> chunk(buffer.begin(), buffer.begin() + bytes_read);
        crypto->encrypt(chunk, nonce_counter++);
        
        header.length = chunk.size();
        send_all(sock, &header, sizeof(header));
        send_all(sock, chunk.data(), chunk.size());
    }

    header.type = PeerMsgType::CHUNK_END;
    header.length = 0;
    send_all(sock, &header, sizeof(header));

    close(sock);
}

void Peer::share_file(const std::string& filepath) {
    if (!std::filesystem::exists(filepath)) {
        std::cout << std::unitbuf << "[Error] File does not exist.\n";
        return;
    }

    int sock = connect_to_tracker();
    if (sock < 0) {
        std::cout << std::unitbuf << "[Error] Cannot connect to tracker.\n";
        return;
    }

    TrackerReqHeader header{TrackerMsgType::REGISTER};
    send_all(sock, &header, sizeof(header));

    RegisterFileReq req{};
    strncpy(req.filename, filepath.c_str(), sizeof(req.filename) - 1);
    req.filesize = std::filesystem::file_size(filepath);
    req.peer_port = m_local_port;
    if (!m_announce_ip.empty()) {
        strncpy(req.announce_ip, m_announce_ip.c_str(), sizeof(req.announce_ip) - 1);
    }

    send_all(sock, &req, sizeof(req));
    close(sock);
    
    std::cout << std::unitbuf << "[Shared] " << filepath << " is now available on tracker.\n";
}

std::vector<std::string> Peer::list_files() {
    std::vector<std::string> files;
    int sock = connect_to_tracker();
    if (sock < 0) {
         std::cout << std::unitbuf << "[Error] Cannot connect to tracker.\n";
         return files;
    }

    TrackerReqHeader header{TrackerMsgType::LIST};
    send_all(sock, &header, sizeof(header));

    uint32_t num_files = 0;
    if (recv_all(sock, &num_files, sizeof(num_files))) {
        for (uint32_t i = 0; i < num_files; ++i) {
            FindFileReq rec{};
            if (recv_all(sock, &rec, sizeof(rec))) {
                files.push_back(rec.filename);
            }
        }
    }
    close(sock);
    return files;
}

void Peer::download_file(const std::string& filename) {
    int tracker_sock = connect_to_tracker();
    if (tracker_sock < 0) {
        std::cout << std::unitbuf << "[Error] Tracker unreachable.\n"; return;
    }

    TrackerReqHeader header{TrackerMsgType::FIND};
    send_all(tracker_sock, &header, sizeof(header));
    
    FindFileReq req{};
    strncpy(req.filename, filename.c_str(), sizeof(req.filename) - 1);
    send_all(tracker_sock, &req, sizeof(req));

    uint32_t num_peers = 0;
    if (!recv_all(tracker_sock, &num_peers, sizeof(num_peers)) || num_peers == 0) {
        std::cout << std::unitbuf << "[Error] File not found or no peers available.\n";
        close(tracker_sock);
        return;
    }

    PeerInfo target_peer{};
    recv_all(tracker_sock, &target_peer, sizeof(target_peer));
    close(tracker_sock);

    std::cout << std::unitbuf << "[Info] Downloading from " << target_peer.ip << ":" << target_peer.port << "...\n";

    struct addrinfo hints{}, *res;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(target_peer.ip, std::to_string(target_peer.port).c_str(), &hints, &res) != 0) {
        std::cout << std::unitbuf << "[Error] Could not resolve peer IP.\n";
        return;
    }

    int sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (sock < 0) {
        freeaddrinfo(res);
        return;
    }

    if (connect(sock, res->ai_addr, res->ai_addrlen) < 0) {
        std::cout << std::unitbuf << "[Error] Could not connect to peer.\n";
        close(sock);
        freeaddrinfo(res);
        return;
    }
    freeaddrinfo(res);

    auto crypto = std::make_unique<P2PCrypto>();
    auto my_pub = crypto->get_public_key();

    PeerHeader pheader{PeerMsgType::HANDSHAKE, static_cast<uint32_t>(my_pub.size())};
    send_all(sock, &pheader, sizeof(pheader));
    send_all(sock, my_pub.data(), my_pub.size());

    if (!recv_all(sock, &pheader, sizeof(pheader)) || pheader.type != PeerMsgType::HANDSHAKE) {
        close(sock); return; 
    }

    std::vector<uint8_t> peer_pub(pheader.length);
    if (!recv_all(sock, peer_pub.data(), pheader.length)) { close(sock); return; }

    crypto->derive_shared_secret(peer_pub);
    std::cout << std::unitbuf << "[Info] ECDH Key exchange successful. AES connection established.\n";

    // Send encrypted filename request
    std::vector<uint8_t> enc_filename(filename.begin(), filename.end());
    crypto->encrypt(enc_filename, 1);
    
    uint32_t enc_req_len = enc_filename.size();
    send_all(sock, &enc_req_len, sizeof(enc_req_len));
    send_all(sock, enc_filename.data(), enc_req_len);

    std::string out_filename = "downloaded_" + std::filesystem::path(filename).filename().string();
    std::ofstream os(out_filename, std::ios::binary);
    uint64_t nonce_counter = 2;
    
    uint64_t total_size = 0;
    uint64_t downloaded_size = 0;

    while (true) {
        if (!recv_all(sock, &pheader, sizeof(pheader))) break;
        if (pheader.type == PeerMsgType::FILE_NOT_FOUND) {
             std::cout << std::unitbuf << "[Error] Peer says file not found.\n";
             break;
        }
        if (pheader.type == PeerMsgType::FILE_SIZE) {
             if (pheader.length == sizeof(total_size)) {
                 recv_all(sock, &total_size, sizeof(total_size));
             }
             continue;
        }
        if (pheader.type == PeerMsgType::CHUNK_END) {
             std::cout << std::unitbuf << "\n[Success] Download complete: " << out_filename << "\n";
             break;
        }
        if (pheader.type == PeerMsgType::CHUNK_DATA) {
             std::vector<uint8_t> chunk(pheader.length);
             if (!recv_all(sock, chunk.data(), pheader.length)) break;

             if (!crypto->decrypt(chunk, nonce_counter++)) {
                 std::cout << std::unitbuf << "\n[Error] Data integrity check failed during transfer!\n";
                 break;
             }
             os.write(reinterpret_cast<char*>(chunk.data()), chunk.size());
             
             downloaded_size += chunk.size();
             if (total_size > 0) {
                 int percent = (downloaded_size * 100) / total_size;
                 if (percent > 100) percent = 100;
                 int bars = percent / 2;
                 std::cout << "\r[";
                 for (int i=0; i<50; ++i) {
                     if (i < bars) std::cout << "=";
                     else if (i == bars) std::cout << ">";
                     else std::cout << " ";
                 }
                 std::cout << "] " << percent << "% (" << downloaded_size << "/" << total_size << " bytes)" << std::flush;
             }
        }
    }

    close(sock);
}
