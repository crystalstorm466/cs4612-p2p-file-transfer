#ifndef PEER_H
#define PEER_H

#include <condition_variable>
#include <cstdint>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <functional>
#include <netinet/in.h>
#include <cstddef>
#include <memory>


// Platform neutal interface for data that Peer can advertise and stream.
// Desktop is path-backed and Mobile implementations can wrap OS-provided descriptor or document URIC

class PeerFileReader {
public:
    virtual ~PeerFileReader() = default;
    virtual std::ptrdiff_t read(std::uint8_t *buffer, std::size_t capacity) = 0;
};


class PeerFileSource {
public:
    virtual ~PeerFileSource() = default;
    //Tracker key and the name requested by downloading PeerFileSource
    virtual const std::string &key() const = 0;
    virtual uint64_t size() const = 0;
    virtual std::unique_ptr<PeerFileReader> open() const = 0;

};
class Peer {
public:
    using StatusFn = std::function<void(const std::string&)>;
    using ProgressFn = std::function<void(uint64_t done, uint64_t total)>;

    Peer(const std::string& tracker_ip, int tracker_port, int local_port, const std::string& announce_ip = "");
    ~Peer();

    using LogCallback = std::function<void(const std::string&)>;
    void set_log_callback(LogCallback callback);
    void set_status_callback(StatusFn status);

    bool start_seeder();
    void stop();
    bool share_file(const std::string& filepath);
    bool share_file(std::shared_ptr<const PeerFileSource> source);
    std::vector<std::string> list_files();
    bool download_file(const std::string& filename, const std::string& save_path = "",
                       ProgressFn progress = {});
    //bool download_file(std::shared_ptr<const PeerFileSource> source, const std::string& save_path, ProgressFn progress = {});
    void cancel_download();

    bool unregister_file(const std::string& path);
    void unregister_all();
    void heartbeat_loop();

private:
    LogCallback m_log_callback;
    void log_debug(const std::string& message) const;
    void emit_status(const std::string& msg) const;
    void seeder_loop();
    void handle_peer_connection(int sock);

    //bool register_file(const std::string& path, bool announce);
    bool register_file(std::shared_ptr<const PeerFileSource> source, bool announce);
    // Connects to tracker and returns socket, or -1
    int connect_to_tracker();

    std::string m_tracker_ip;
    int m_tracker_port;
    int m_local_port;
    std::vector<std::shared_ptr<const PeerFileSource>> m_shared_files; //guarded by m_shared_mutex
    std::string m_announce_ip;

    //std::vector<std::string> m_shared_files; //guarded by m_shared_mutex
    std::mutex m_shared_mutex;
    std::thread m_heartbeat_thread;
    std::mutex m_heartbeat_mutex;
    std::condition_variable m_heartbeat_cv;


    int m_seeder_sock;
    std::atomic<bool> m_running;
    std::thread m_seeder_thread;

    mutable std::mutex m_status_mutex;
    StatusFn m_status;
    std::atomic<bool> m_cancel{false};
    std::atomic<int> m_download_sock{-1};
    static constexpr std::chrono::seconds kHeartbeatInterval{15};

};

#endif
