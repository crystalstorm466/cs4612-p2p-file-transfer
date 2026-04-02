#ifndef SERVER_H
#define SERVER_H

#include <cstdint>
#include <netinet/in.h>
#include <vector>

struct peer{
  uint32_t address;
  uint16_t port;
  std::vector<uint32_t> chunks;
};

struct file_info{
  std::string file_name;
  std::uint32_t file_len;
  std::vector<peer> peers;
};

class server {
  private:
    int calculate_chunk_member(uint32_t file_length);
    int register_reply(int process_fd, struct sockaddr_in client_address);
    int file_list_reply(int process_fd);
    int location_reply(int process_fd);
    int chunk_register_reply(int process_fd, struct sockaddr_in client_address);
    void handle_request(int new_sock, uint32_t request_type, struct sockaddr_in client_address);

  public:
    int execute(void);
};


#endif
