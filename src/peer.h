#ifndef PEER_H
#define PEER_H

#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <netinet/in.h>

class Peer {
public:
    Peer(const std::string& tracker_ip, int tracker_port, int local_port, const std::string& announce_ip = "");
    ~Peer();

    void start_seeder();
    void stop();
    void share_file(const std::string& filepath);
    std::vector<std::string> list_files();
    void download_file(const std::string& filename);

private:
    void seeder_loop();
    void handle_peer_connection(int sock);
    
    // Connects to tracker and returns socket, or -1
    int connect_to_tracker();

    std::string m_tracker_ip;
    int m_tracker_port;
    int m_local_port;
    std::string m_announce_ip;
    
    int m_seeder_sock;
    std::atomic<bool> m_running;
    std::thread m_seeder_thread;
};

#endif
