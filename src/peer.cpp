#include "peer.h"
#include "messages.h"
#include "crypto_utils.h"
#include <cstdint>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <cstring>
#include <arpa/inet.h>
#include <memory>
#include <mutex>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <netdb.h>
#include <algorithm>
#include <utility>


namespace {
    class FilesystemFileReader final : public PeerFileReader {
        public:
            explicit FilesystemFileReader(const std::string &path) : m_file (path, std::ios::binary) {}
                bool is_open() const { return m_file.is_open(); }

                std::ptrdiff_t read(std::uint8_t *buffer, std::size_t capacity) override {
                    m_file.read(reinterpret_cast<char *>(buffer), static_cast<std::streamsize>(capacity));
                     auto count = m_file.gcount();
                    if (count == 0 && m_file.bad()) return -1;
                    return static_cast<std::ptrdiff_t>(count);
                }
        private:
            std::ifstream m_file;
    };

    class FilesystemFileSource final : public PeerFileSource {
    public:
        explicit FilesystemFileSource(std::string path)
        : m_path(std::move(path)), m_size(std::filesystem::file_size(m_path)) {}

        const std::string &key() const override { return m_path; }
        uint64_t size() const override { return m_size; }

        std::unique_ptr<PeerFileReader> open() const override {
            auto reader = std::make_unique<FilesystemFileReader>(m_path);
            return reader->is_open() ? std::move(reader) : nullptr;
        }

    private:
        std::string m_path;
        uint64_t m_size;
    };
} //namespace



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
    if (m_seeder_sock >= 0) {
        close(m_seeder_sock);
        m_seeder_sock = -1;
    }
}

void Peer::set_log_callback(LogCallback callback)
{
    m_log_callback = std::move(callback);
}

void Peer::log_debug(const std::string& message) const
{
    if (m_log_callback)
        m_log_callback(message);
}
void Peer::set_status_callback(StatusFn status) {
    std::lock_guard<std::mutex> lock(m_status_mutex);
    m_status = std::move(status);
}

void Peer::emit_status(const std::string& msg) const {
    StatusFn callback;
    {
        std::lock_guard<std::mutex> lock(m_status_mutex);
        callback = m_status;
    }
    if (callback) {
        callback(msg);
    }
}

void Peer::stop() {
    // Only run if we are actually running
    if (!m_running) return;
    m_running = false;
    m_heartbeat_cv.notify_all();
    if (m_heartbeat_thread.joinable()) m_heartbeat_thread.join();
    unregister_all();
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

bool Peer::start_seeder() {
    int probe = connect_to_tracker();
    if (probe < 0) {
        return false;
    }
    close(probe);

    if (listen(m_seeder_sock, 10) < 0) {
        throw std::runtime_error("Peer seeder listen failed");
    }
    m_running = true;
    m_seeder_thread = std::thread(&Peer::seeder_loop, this);
    m_heartbeat_thread = std::thread(&Peer::heartbeat_loop, this);
    return true;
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
    emit_status("[Seeder] Peer requested file: " + filename);

    std::shared_ptr<const PeerFileSource> source; {
        std::lock_guard<std::mutex> lock(m_shared_mutex);
        const auto it = std::find_if(m_shared_files.begin(), m_shared_files.end(),
                                     [&filename](const auto &item) {

                                        // return item && item->key() == filename;

                                         std::filesystem::path itemPath(item->key());
                                         std::filesystem::path reqPath(filename);
                                         return itemPath.filename() == reqPath.filename();
                                    });
        if (m_shared_files.size() > 0) {
            emit_status("size of m_shared_files is more than 0.");
        } else {
            emit_status("size of m_shared_files is 0");
        }
        emit_status("The size of m_shared_files is: " + m_shared_files.size());
        if (it != m_shared_files.end()) {
            source = *it;

            std::filesystem::path reqPath(filename);
            std::filesystem::path itemPath((*it)->key());
            emit_status("Found matching file path: " + itemPath.filename().string());

        } else {
            emit_status("No match found for requested file: " + filename + " Requested path is: ");

        }

    }
    //auto reader = source ? source->open() : nullptr;
    if (!source) {
          emit_status("[CLIENT] No shared source matches request: " + filename);
        // header.type = PeerMsgType::FILE_NOT_FOUND;
        // header.length = 0;
        // send_all(sock, &header, sizeof(header));
        // close(sock);
        close(sock); //if you dont close it the app freezes lol
        return;
    }
    auto reader = source->open();
    if (!reader) {
        emit_status("[Seeder] Matched key but could not open source: " + filename);
        header.type = PeerMsgType::FILE_NOT_FOUND;
        header.length = 0;
        send_all(sock, &header, sizeof(header));
        close(sock);
        return;
    }
    // if (!source || !reader ) {
    //
    //     header.type = PeerMsgType::FILE_NOT_FOUND;
    //     header.length = 0;
    //     send_all(sock, &header, sizeof(header));
    //     close(sock);
    //     return;
    // }

    uint64_t file_size = source->size();
    header.type = PeerMsgType::FILE_SIZE;
    header.length = sizeof(file_size);
    send_all(sock, &header, sizeof(header));
    send_all(sock, &file_size, sizeof(file_size));

    header.type = PeerMsgType::CHUNK_DATA;
    uint64_t nonce_counter = 2;
    std::vector<uint8_t> buffer(4096);
    bool read_error = false;
    while (true) {
        const std::ptrdiff_t bytes_read = reader->read(buffer.data(), buffer.size());
        if (bytes_read < 0 ) {
            read_error = true;
            break;
        }
        if (bytes_read == 0) break;

        std::vector<uint8_t> chunk(buffer.begin(), buffer.begin() + bytes_read);
        crypto->encrypt(chunk, nonce_counter++);
        
        header.length = chunk.size();
        send_all(sock, &header, sizeof(header));
        send_all(sock, chunk.data(), chunk.size());
    }
    if (read_error) {
        emit_status("[Error] Failed while reading shared file: " + filename);
        close(sock);
        return;
    }
    header.type = PeerMsgType::CHUNK_END;
    header.length = 0;
    send_all(sock, &header, sizeof(header));

    close(sock);
}
bool Peer::register_file(std::shared_ptr<const PeerFileSource> source, bool announce) {
   if (!source || source->key().empty()) {
       emit_status("[Error] Invalid file source");
       return false;
   }

    RegisterFileReq req{};
    if (source->key().size() >= sizeof(req.filename)) {
        emit_status("[Error] Share name is too long");
        return false;
    }

    if (!source->open()) {
        emit_status("[Error] Could not open file source");
        return false;
    }


    int sock = connect_to_tracker();
    if (sock < 0) {
        emit_status("[Error] Cannot connect to tracker.");
        return false;
    }

    TrackerReqHeader header{TrackerMsgType::REGISTER};
    strncpy(req.filename, source->key().c_str(), sizeof(req.filename) - 1);
    req.filename[sizeof(req.filename) -1] = '\0';
    req.filesize = source->size();
    req.peer_port = static_cast<uint16_t>(m_local_port);
    if (!m_announce_ip.empty()) {
        strncpy(req.announce_ip, m_announce_ip.c_str(), sizeof(req.announce_ip) - 1);
        req.announce_ip[sizeof(req.announce_ip) - 1] = '\0';
    }
    bool sent = send_all(sock,  &header, sizeof(header) ) &&
                send_all(sock,  &req, sizeof(req) );
    close(sock);
    if (!sent) {
        if (announce ) emit_status("[Error] failed to register file");
        return false;
    }
    {
        std::lock_guard<std::mutex> g(m_shared_mutex);
        const auto it = std::find_if(m_shared_files.begin(),m_shared_files.end() ,
                                     [&source](const auto &item){
                                         return item && item->key() == source->key();
                                    });
        if (it == m_shared_files.end()) m_shared_files.push_back(source);
        else *it = source;

    }
    if (announce) emit_status("[Shared] " + source->key() + " is now available on tracker.");
    return true;
}
void Peer::heartbeat_loop() {
    std::unique_lock<std::mutex> lk(m_heartbeat_mutex);
    while (m_running.load()) {
        if (m_heartbeat_cv.wait_for(lk, kHeartbeatInterval,
                                   [this]{ return !m_running.load(); })) break;

        lk.unlock();


        std::vector<std::shared_ptr<const PeerFileSource>> local_files;
        { std::lock_guard<std::mutex> g(m_shared_mutex); local_files = m_shared_files; }
        for (const auto& f : local_files ) register_file(f, /*annouce=*/false);
        lk.lock();
    }
}

bool Peer::unregister_file(const std::string& path) {
    int sock = connect_to_tracker();

    if (sock < 0) {
        emit_status("[Error] Cannot connect to tracker.");
        return false;
    }

    TrackerReqHeader header{TrackerMsgType::UNREGISTER};

    RegisterFileReq req{};
    strncpy(req.filename, path.c_str(),
            sizeof(req.filename) - 1);

    req.peer_port = static_cast<uint16_t>(m_local_port);

    if (!m_announce_ip.empty()) {
        strncpy(req.announce_ip, m_announce_ip.c_str(),
                sizeof(req.announce_ip) - 1);
    }

    bool sent =
    send_all(sock, &header, sizeof(header)) &&
    send_all(sock, &req, sizeof(req));

    close(sock);

    if (!sent) {
        emit_status("[Error] Failed to unregister: " + path);
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(m_shared_mutex);

        m_shared_files.erase(
            std::remove_if(m_shared_files.begin(), m_shared_files.end(),
                           [&path](const auto &source) {
                               return source && source->key() == path;
                        }),
                        m_shared_files.end());

    }

    emit_status("[Unshared] " + path);
    return true;
}

void Peer::unregister_all() {
    std::vector<std::shared_ptr<const PeerFileSource>> files;

    {
        std::lock_guard<std::mutex> lock(m_shared_mutex);
        files = m_shared_files;
    }

    for (const auto& file : files) {
       if (file ) {
           unregister_file(file->key());
    }
    }
}
bool Peer::share_file(const std::string& filepath) {
        try {
            if (!std::filesystem::is_regular_file(filepath)) {
                emit_status("[Error] File does not exist or is not a regular file.");
                return false;

            }
            return register_file(std::make_shared<FilesystemFileSource>(filepath), true);
        } catch (const std::filesystem::filesystem_error& ) {
            emit_status("[Error] Could not inspect file.");
            return false;
        }
}

bool Peer::share_file(std::shared_ptr<const PeerFileSource> source) {
    return register_file(std::move(source), true);
}
std::vector<std::string> Peer::list_files() {
    std::vector<std::string> files;
    int sock = connect_to_tracker();
    if (sock < 0) {
        emit_status("[Error] Cannot connect to tracker.");
        return files;
    }

    TrackerReqHeader header{TrackerMsgType::LIST};
    send_all(sock, &header, sizeof(header));

    uint32_t num_files = 0;
    if (recv_all(sock, &num_files, sizeof(num_files))) {
        for (uint32_t i = 0; i < num_files; ++i) {
            FindFileReq rec{};
            if (recv_all(sock, &rec, sizeof(rec))) {
                rec.filename[sizeof(rec.filename) - 1] = '\0';
                files.push_back(rec.filename);
            }
        }
    }
    close(sock);
    return files;
}

void Peer::cancel_download() {
    m_cancel = true;
    int sock = m_download_sock.load();
    if (sock >= 0) {
        shutdown(sock, SHUT_RDWR);
    }
}

bool Peer::download_file(const std::string& filename, const std::string& save_path,
                         ProgressFn progress) {


    m_cancel = false;

    int tracker_sock = connect_to_tracker();
    if (tracker_sock < 0) {
        emit_status("[Error] Tracker unreachable.");
        return false;
    }

    TrackerReqHeader header{TrackerMsgType::FIND};
    send_all(tracker_sock, &header, sizeof(header));

    FindFileReq req{};
    strncpy(req.filename, filename.c_str(), sizeof(req.filename) - 1);
    req.filename[sizeof(req.filename) - 1] = '\0';
    send_all(tracker_sock, &req, sizeof(req));

    uint32_t num_peers = 0;
    if (!recv_all(tracker_sock, &num_peers, sizeof(num_peers)) || num_peers == 0) {
        emit_status("[Error] File not found or no peers available.");
        close(tracker_sock);
        return false;
    }

    PeerInfo target_peer{};
    recv_all(tracker_sock, &target_peer, sizeof(target_peer));
    close(tracker_sock);

    emit_status("[Info] Downloading from " + std::string(target_peer.ip) + ":" +
                std::to_string(target_peer.port) + "...");

    struct addrinfo hints{}, *res;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(target_peer.ip, std::to_string(target_peer.port).c_str(), &hints, &res) != 0) {
        emit_status("[Error] Could not resolve peer IP.");
        return false;
    }

    log_debug(std::string("The target peer IP is ") + target_peer.ip +
    " and the port is " + std::to_string(target_peer.port));
    int sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (sock < 0) {
        freeaddrinfo(res);
        return false;
    }

    if (connect(sock, res->ai_addr, res->ai_addrlen) < 0) {
        emit_status("[Error] Could not connect to peer. ");
        close(sock);
        freeaddrinfo(res);
        return false;
    }
    freeaddrinfo(res);

    m_download_sock = sock;

    auto crypto = std::make_unique<P2PCrypto>();
    auto my_pub = crypto->get_public_key();

    PeerHeader pheader{PeerMsgType::HANDSHAKE, static_cast<uint32_t>(my_pub.size())};
    send_all(sock, &pheader, sizeof(pheader));
    send_all(sock, my_pub.data(), my_pub.size());

    if (!recv_all(sock, &pheader, sizeof(pheader)) || pheader.type != PeerMsgType::HANDSHAKE) {
        close(sock);
        m_download_sock = -1;
        return false;
    }

    std::vector<uint8_t> peer_pub(pheader.length);
    if (!recv_all(sock, peer_pub.data(), pheader.length)) {
        close(sock);
        m_download_sock = -1;
        return false;
    }

    crypto->derive_shared_secret(peer_pub);
    emit_status("[Info] ECDH Key exchange successful. AES connection established.");

    // Send encrypted filename request
    std::vector<uint8_t> enc_filename(filename.begin(), filename.end());
    crypto->encrypt(enc_filename, 1);

    uint32_t enc_req_len = enc_filename.size();
    send_all(sock, &enc_req_len, sizeof(enc_req_len));
    send_all(sock, enc_filename.data(), enc_req_len);



    // std::string out_filename = save_path.empty()
    //     ? "downloaded_" + std::filesystem::path(filename).filename().string()
    //     : save_path;
    std::string out_filename;
    if (!save_path.empty()) {
        out_filename = save_path;
    } else {

        std::string base_name = "downloaded_" + std::filesystem::path(filename).filename().string();
        emit_status("Debug: line 621");

#if defined(P2P_BUILD_ANDROID) || defined(__ANDROID__)

        emit_status("Debug: line 625");
        std::string targetDir = "/data/data/com.cardinalsystem.p2pfiletransfer/files";
        std::filesystem::create_directories(targetDir);
        out_filename = targetDir + "/" + base_name;
        emit_status("Debug: " + out_filename);

#else
        out_filename = base_name;
#endif
        emit_status("Debug: line 634");
    }
    emit_status("[Info] Attempting to save download to: " + out_filename);
    std::ofstream os(out_filename, std::ios::binary);
        if (!os) {
            emit_status("[Error] Could not open output file: " + out_filename);
            close(sock);
            m_download_sock = -1;
            return false;
        }

    uint64_t nonce_counter = 2;
    uint64_t total_size = 0;
    uint64_t downloaded_size = 0;
    bool success = false;

    while (true) {
        if (m_cancel) {
            break;
        }

        if (!recv_all(sock, &pheader, sizeof(pheader))) break;
        if (pheader.type == PeerMsgType::FILE_NOT_FOUND) {
            emit_status("[Error] Peer says file not found.");
            break;
        }
        if (pheader.type == PeerMsgType::FILE_SIZE) {
            if (pheader.length == sizeof(total_size)) {
                recv_all(sock, &total_size, sizeof(total_size));
            }
            continue;
        }
        if (pheader.type == PeerMsgType::CHUNK_END) {
            emit_status("[Success] Download complete: " + out_filename);
            success = true;
            break;
        }
        if (pheader.type == PeerMsgType::CHUNK_DATA) {
            std::vector<uint8_t> chunk(pheader.length);
            if (!recv_all(sock, chunk.data(), pheader.length)) break;

            if (!crypto->decrypt(chunk, nonce_counter++)) {
                emit_status("[Error] Data integrity check failed during transfer!");
                break;
            }
            os.write(reinterpret_cast<char*>(chunk.data()), chunk.size());

            downloaded_size += chunk.size();
            if (progress) {
                progress(downloaded_size, total_size);
            }
        }
    }
    close(sock);
    m_download_sock = -1;

    if (m_cancel) {
        emit_status("[Cancelled] Download cancelled.");
    }


    return success;
}

