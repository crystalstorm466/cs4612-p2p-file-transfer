#include "tracker.h"
#include "peer.h"
#include <iostream>
#include <string>

void run_tracker(int port) {
    try {
        Tracker tracker(port);
        tracker.start();
    } catch(const std::exception& e) {
        std::cerr << "[Error] Tracker failed: " << e.what() << "\n";
    }
}

void run_peer(const std::string& t_ip, int t_port, int local_port, const std::string& announce_ip) {
    try {
        Peer peer(t_ip, t_port, local_port, announce_ip);
        peer.start_seeder();

        std::string command;
        std::cout << std::unitbuf << "\n=== P2P File Transfer Peer ===\n";
        std::cout << std::unitbuf << "Connected to Tracker: " << t_ip << ":" << t_port << "\n";
        std::cout << std::unitbuf << "Local seeder port: " << local_port << "\n\n";
        std::vector<std::string> cached_files;
        bool menu = true;
        while (menu) {
            std::cout << std::unitbuf << "p2p> ";
            std::cin >> command;
            
            if (command == "share") {
                std::string filepath;
                std::getline(std::cin >> std::ws, filepath);
                peer.share_file(filepath);
            } 
            else if (command == "list") {
                cached_files = peer.list_files();
                if (cached_files.empty()) {
                    std::cout << std::unitbuf << "No files available on tracker.\n";
                } else {
                    std::cout << std::unitbuf << "Available files:\n";
                    for (size_t i = 0; i < cached_files.size(); ++i) {
                        std::cout << std::unitbuf << "  [" << (i + 1) << "] " << cached_files[i] << "\n";
                    }
                }
            }
            else if (command == "download") {
                std::string input;
                std::getline(std::cin >> std::ws, input);
                
                std::string filename = input;
                bool is_num = !input.empty();
                for (char c : input) {
                    if (!std::isdigit(c)) { is_num = false; break; }
                }

                if (is_num) {
                    size_t idx = std::stoull(input) - 1;
                    if (idx < cached_files.size()) {
                        filename = cached_files[idx];
                        std::cout << std::unitbuf << "[Selected cached file]: " << filename << "\n";
                    } else {
                        std::cout << std::unitbuf << "[Warn] Number not in last list output, assuming literal filename.\n";
                    }
                }
                
                peer.download_file(filename);
            }
            else if (command == "exit" || command == "quit") {
                menu = false;
                peer.stop();
                break;
            }
            else if (command == "help") {
                std::cout << std::unitbuf << "Available commands:\n";
                std::cout << std::unitbuf << "  share <filepath>    - Register a file to the tracker (paths with spaces supported)\n";
                std::cout << std::unitbuf << "  list                - List available files on tracker\n";
                std::cout << std::unitbuf << "  download <name|num> - Download a file by its literal name or number from the list\n";
                std::cout << std::unitbuf << "  exit                - Quit\n";
            }
            else {
                std::cout << std::unitbuf << "Unknown command. Type 'help' for options.\n";
            }
        }
    } catch(const std::exception& e) {
        std::cerr << "[Error] Peer failed: " << e.what() << "\n";
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << std::unitbuf << "Usage:\n";
        std::cout << std::unitbuf << "  " << argv[0] << " tracker <port>\n";
        std::cout << std::unitbuf << "  " << argv[0] << " peer <tracker_ip> <tracker_port> <local_port> [announce_ip]\n";
        return 1;
    }

    std::string mode = argv[1];
    if (mode == "tracker") {
        int port = (argc >= 3) ? std::stoi(argv[2]) : 8080;
        run_tracker(port);
    } 
    else if (mode == "peer") {
        if (argc < 5) {
             std::cout << std::unitbuf << "Usage: " << argv[0] << " peer <tracker_ip> <tracker_port> <local_port> [announce_ip]\n";
             return 1;
        }
        std::string t_ip = argv[2];
        int t_port = std::stoi(argv[3]);
        int local_port = std::stoi(argv[4]);
        std::string announce_ip = "";
        if (argc >= 6) { announce_ip = argv[5]; }
        run_peer(t_ip, t_port, local_port, announce_ip);
        return 1;
    }
    else {
        std::cout << std::unitbuf << "Invalid mode. Use 'tracker' or 'peer'.\n";
    }

    return 0;
}
