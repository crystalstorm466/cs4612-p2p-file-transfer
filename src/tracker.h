#ifndef TRACKER_H
#define TRACKER_H

#include "messages.h"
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
    bool m_running;
    
    std::mutex m_mutex;
    // Maps filename to a list of PeerInfos
    std::unordered_map<std::string, std::vector<PeerInfo>> m_files;
};

#endif
