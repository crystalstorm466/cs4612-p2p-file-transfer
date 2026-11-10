#ifndef TRACKER_H
#define TRACKER_H

#include "messages.h"
#include <chrono>
#include <atomic>
#include <string>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <thread>
#include <netinet/in.h>

class Tracker {
public:
    Tracker(int port);
    ~Tracker();
    void start();

private:
    void handle_client(int client_sock, sockaddr_in client_addr);

    int m_port;
    int m_server_sock;
   // bool m_running;
    std::atomic<bool> m_running; //read from the accept loop and would be read by the repear/destructor
    static constexpr std::chrono::seconds kPeerTtl{45};
    static constexpr std::chrono::seconds kHeartbeat{15};

    
    std::mutex m_mutex;
    // Maps filename to a list of PeerInfos

    struct TrackedPeer {
        ::PeerInfo info;
        std::chrono::steady_clock::time_point last_seen;
    };
    std::unordered_map<std::string, std::vector<TrackedPeer>> m_files;

};

#endif
