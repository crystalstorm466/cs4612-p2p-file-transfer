#include "tracker.h"
#include "peer.h"
#include <iostream>
#include <string>
#include <sstream>

#include <readline/readline.h>
#include <readline/history.h>
#include <cstdlib>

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
        peer.set_status_callback([](const std::string& msg) {
            std::cout << std::unitbuf << msg << "\n";
        });
        if (!peer.start_seeder()) {
            std::cerr << "[Error] Cannot connect to tracker " << t_ip << ":" << t_port << "\n";
            return;
        }

        std::string command;
        std::cout << std::unitbuf << "\n=== P2P File Transfer Peer ===\n";
        std::cout << std::unitbuf << "Connected to Tracker: " << t_ip << ":" << t_port << "\n";
        std::cout << std::unitbuf << "Local seeder port: " << local_port << "\n\n";
        std::vector<std::string> cached_files;
        bool menu = true;
        while (menu) {
          char* input_c = readline("p2p> ");
//            std::cout << std::unitbuf << "p2p> ";
//            std::cin >> command;
           if (!input_c) {
             std::cout << "\n";
             peer.stop();
             break;
           }
           std::string input(input_c);
           free(input_c);

           if (!input.empty()) {
               add_history(input.c_str());
           }
           std::istringstream iss(input);
           std::string command;
           iss >> command;

            if (command == "share") {
                std::string filepath;
                std::getline(iss >> std::ws, filepath);

                if (!filepath.empty()) {
                    filepath.erase(filepath.find_last_not_of(" \n\r\t") + 1);
                }
                // 2. Remove surrounding quotes if the user typed them
                if (filepath.size() >= 2 &&
                    ((filepath.front() == '"' && filepath.back() == '"') ||
                    (filepath.front() == '\'' && filepath.back() == '\''))) {
                    filepath = filepath.substr(1, filepath.size() - 2);
                    }

                    // 3. Remove backslashes used by readline to escape spaces (e.g., "My\ File.txt" -> "My File.txt")
                    size_t pos = 0;
                while ((pos = filepath.find("\\ ", pos)) != std::string::npos) {
                    filepath.erase(pos, 1); // Erase the backslash
                }

                if (!filepath.empty() && filepath.front() == '~') {
                    const char* home_dir = std::getenv("HOME");
                    if (home_dir) {
                        filepath.replace(0, 1, home_dir);
                    }
                }

                if (!filepath.empty()) {
                    peer.share_file(filepath);
                } else {
                    std::cout << "Usage: share <filepath>\n";
                }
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
                std::string arg;
                std::getline(iss >> std::ws, arg);

                if (arg.empty()) {
                    std::cout << "Usage: download <name|num>\n";
                    continue;
                }

                std::string filename = arg;
                bool is_num = true;
                for (char c : arg) {
                    if (!std::isdigit(c)) { is_num = false; break; }
                }

                if (is_num) {
                    size_t idx = std::stoull(arg) - 1;
                    if (idx < cached_files.size()) {
                        filename = cached_files[idx];
                        std::cout << "[Selected cached file]: " << filename << "\n";
                    } else {
                        std::cout << "[Warn] Number not in last list output, assuming literal filename.\n";
                    }
                }

                peer.download_file(filename, "", [](uint64_t downloaded_size, uint64_t total_size) {
                    if (total_size == 0) return;
                    int percent = static_cast<int>((downloaded_size * 100) / total_size);
                    if (percent > 100) percent = 100;
                    int bars = percent / 2;
                    std::cout << "\r[";
                    for (int i = 0; i < 50; ++i) {
                        if (i < bars) std::cout << "=";
                        else if (i == bars) std::cout << ">";
                        else std::cout << " ";
                    }
                    std::cout << "] " << percent << "% (" << downloaded_size << "/"
                              << total_size << " bytes)" << std::flush;
                });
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
