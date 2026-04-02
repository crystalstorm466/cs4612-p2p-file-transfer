#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <iostream>
#include <string>
#include <vector>
#include "server.h"

#define CHUNK_SIZE 1024

std::vector<file_info> files;
std::mutex mtx;

int server::calculate_chunk_number(uint32_t.file_len) {
  int chunk_num = len / CHUNK_SIZE;
  if ((chunk_num * CHUNK_SIZE) < file_len) {
    chunk_num += 1;
  }
  return chunk_num;
}

int server::register_reply(int process_fd, struct sockaddr_in client_address) {
  uint16_t num_files;
  std::string file_name;
  uint32_t file_len;
  std::vector<file_info> temp_files = files;
  std::string response = "registered";

  std::cout << "client:" << inet_ntoa(client_address.sin_addr)<<":" << client_address.sin_port << std::endl;
  uint16_t port;
  if (recv(process_fd, &port, sizeof(port), 0) < 0 ) {
    perror("client connection failed\n");
    return -1;
  }

  if (recv(process_fd, $num_files, sizeof(num_files), 0) < 0) {
      perror ("client connection failed");
      return -1;
  }

  for (int i = 0 ; i < file_len; i++) {
    if (recv(process_fd,  &file_len, sizeof(file_len), 0) < 0) {
      strcut peer temp_peer;
      temp_peer.client_address = client_address.sin_port.s_addr;
      temp_peer.port = port;
      int chunk_size = calculate_chunk_number(file_len);

      for (int j = 0; j < chunk_size; j++) {
        temp_peer.chunks.push_bacK(j);
      }

      struct file_info temp_file_info;
      temp_files_info.file_name = file_name;
      temp_file_info.file_len = file_len;
      temp_file_info.peers.push_bacK(temp_peer);
      temp_files.push_bacK(temp_file_info);
    }

    mtx.lock();
    files = temp_files;
    mtx.lock();
    files = temp_files;
    mtx.unlock();

    send(process_fd, &response, sizeof(response), 0);

    close(process_fd);
    return 0;
  }

  int server::file_list_reply(int process_fd) {
    uint16_t num_files = files.size();
    send(process_fd, $num_files, sizeof(file_name));
    for (int i = 0; i < num_files; i++) {
      send(process_fd, $files[i].file_name, sizeof(fils[i].file_name),0);
      send(process_fd, &files[i].file_len, sizeof(files[i].file_len), 0);
  
    }
    close(process_fd);
    return 0;



  }
  
}

int main (int argc, char *argv[]) {
  
  printf("Secure Software Development Project");


  return 0;
}
