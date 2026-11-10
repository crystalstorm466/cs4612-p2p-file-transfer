#include "tracker.h"
#include "messages.h"
#include <iostream>
#include <cstring>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <thread>
#include <algorithm>

Tracker::Tracker(int port) : m_port(port), m_running(false) {
    m_server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (m_server_sock < 0) {
        throw std::runtime_error("Could not create tracker socket");
    }

    int opt = 1;
    setsockopt(m_server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(m_port);

    if (bind(m_server_sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        throw std::runtime_error("Tracker bind failed");
    }
}


struct TrackedPeer {
    PeerInfo info;
    std::chrono::steady_clock::time_point last_seen;

};

Tracker::~Tracker() {
    m_running = false;
    close(m_server_sock);
}

void Tracker::start() {
    if (listen(m_server_sock, 10) < 0) {
        throw std::runtime_error("Tracker listen failed");
    }

    m_running = true;
    std::cout << std::unitbuf << "[Tracker] Listening on port " << m_port << "\n";

    while (m_running) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        int client_sock = accept(m_server_sock, (struct sockaddr*)&client_addr, &client_len);

        if (client_sock < 0) {
            if (m_running) std::cerr << "[Tracker] Accept error\n";
            continue;
        }

        std::thread(&Tracker::handle_client, this, client_sock, client_addr).detach();
    }
}

void Tracker::handle_client(int client_sock, sockaddr_in client_addr) {
    TrackerReqHeader header;
    if (recv_all(client_sock, &header, sizeof(header))) {
        if (header.type == TrackerMsgType::REGISTER) {
            RegisterFileReq req;
            if (recv_all(client_sock, &req, sizeof(req))) {
                std::lock_guard<std::mutex> lock(m_mutex);
                std::string fname(req.filename);
                
                PeerInfo pinfo;
                if (strlen(req.announce_ip) > 0) {
                    strncpy(pinfo.ip, req.announce_ip, sizeof(pinfo.ip) - 1);
                    pinfo.ip[sizeof(pinfo.ip) - 1] = '\0';
                } else {
                    strncpy(pinfo.ip, inet_ntoa(client_addr.sin_addr), sizeof(pinfo.ip) - 1);
                    pinfo.ip[sizeof(pinfo.ip) - 1] = '\0';
                }
                pinfo.port = req.peer_port;

                // Avoid duplicates
                bool exists = false;
                for(const auto& p : m_files[fname]) {
                    if (strcmp(p.ip, pinfo.ip) == 0 && p.port == pinfo.port) {
                        exists = true;
                        break;
                    }
                }
                
                if (!exists) {
                    m_files[fname].push_back(pinfo);
                }
                std::cout << std::unitbuf << "[Tracker] Registered file: " << fname << " from " << pinfo.ip << ":" << pinfo.port << "\n";
            }
        } 
        else if (header.type == TrackerMsgType::FIND) {
            FindFileReq req;
            if (recv_all(client_sock, &req, sizeof(req))) {
                std::lock_guard<std::mutex> lock(m_mutex);
                std::string fname(req.filename);
                
                uint32_t num_peers = 0;
                auto it = m_files.find(fname);
                if (it != m_files.end()) {
                    num_peers = it->second.size();
                }

                send_all(client_sock, &num_peers, sizeof(num_peers));
                if (num_peers > 0) {
                    for (const auto& peer : it->second) {
                        send_all(client_sock, &peer, sizeof(PeerInfo));
                    }
                }
                std::cout << std::unitbuf << "[Tracker] Find request for " << fname << " (Found " << num_peers << " peers)\n";
            }
        }
        else if (header.type == TrackerMsgType::LIST) {
            std::lock_guard<std::mutex> lock(m_mutex);
            uint32_t num_files = m_files.size();
            send_all(client_sock, &num_files, sizeof(num_files));

            for (const auto& [fname, peers] : m_files) {
                FindFileReq file_rec{};
                strncpy(file_rec.filename, fname.c_str(), sizeof(file_rec.filename) - 1);
                send_all(client_sock, &file_rec, sizeof(file_rec));
            }
            std::cout << std::unitbuf << "[Tracker] List request served\n";
        } else if (header.type == TrackerMsgType::UNREGISTER) {
            RegisterFileReq req;
            if (recv_all(client_sock, &req, sizeof(req))) {
                req.filename[sizeof(req.filename) - 1] = '\0'; //dont trust wire input
                std::lock_guard<std::mutex> lock(m_mutex);
                std::string fname(req.filename);

                char peer_ip[64];
                if (strlen(req.announce_ip) > 0) {
                    strncpy(peer_ip, req.announce_ip, sizeof(peer_ip) - 1);
                } else {
                    inet_ntop(AF_INET, &client_addr.sin_addr, peer_ip, sizeof(peer_ip) - 1);
                }
                peer_ip[sizeof(peer_ip) - 1] = '\0';

                auto it = m_files.find(fname);
                if (it != m_files.end()) {
                    auto& peers = it->second;
                    peers.erase(
                        std::remove_if(peers.begin(), peers.end(),
                                       [&](const PeerInfo& p) {
                                           return p.port == req.peer_port && strcmp(p.ip, peer_ip) == 0;
                                       }),
                                peers.end()
                    );
                                if (peers.empty()) {
                                    m_files.erase(it); /// removes from list
                                }
                                std::cout << "[Tracker] Unreistered " << fname << " from " << peer_ip << ":" << req.peer_port << "\n";
                }
            }
        }
    }
    close(client_sock);
}
