// select_server.cpp - Tutorial 9: echo server, ONE thread, many clients, select()
// NOTE: The manual lists this program (pages 3 and 7) but does not print its code.
// This version uses only net.hpp and the ideas from Sections 9 and 11.
#include <iostream>
#include <string>
#include <vector>
#include "net.hpp"

struct Client {
  net::Socket sock;
  std::string name;
};

int main(int argc, char** argv) {
  const char* port = (argc > 1) ? argv[1] : "5000";
  try {
    net::Runtime runtime;
    net::Socket listener = net::tcp_listen(port);
    std::cout << "Select echo server on port " << port << std::endl;

    std::vector<Client> clients;
    for (;;) {
      // 1. Build the set of sockets to watch: the listener + every client.
      fd_set readable;
      FD_ZERO(&readable);
      FD_SET(listener.get(), &readable);
      socket_t highest = listener.get();
      for (const Client& c : clients) {
        FD_SET(c.sock.get(), &readable);
        if (c.sock.get() > highest) highest = c.sock.get();
      }

      // 2. Wait until at least one socket is ready. (Windows ignores the first argument.)
      if (select(static_cast<int>(highest) + 1, &readable, nullptr, nullptr, nullptr) < 0) {
        std::cerr << "select failed: " << net::error_text(net::last_error()) << "\n";
        break;
      }

      // 3. A new client is waiting: accept() will not block now.
      if (FD_ISSET(listener.get(), &readable)) {
        sockaddr_storage peer{};
        sock_len peer_len = sizeof peer;
        net::Socket s(accept(listener.get(), reinterpret_cast<sockaddr*>(&peer), &peer_len));
        if (s.valid()) {
          std::string who = net::peer_name(reinterpret_cast<sockaddr*>(&peer), peer_len);
          if (clients.size() >= 60) {
            std::cout << "Too many clients. Refused " << who << std::endl;
          } else {
            clients.push_back(Client{std::move(s), who});
            std::cout << "Client " << who << " connected. Active clients: "
                      << clients.size() << std::endl;
          }
        }
      }

      // 4. Data from a client: recv() will not block now. Echo it back.
      for (size_t i = 0; i < clients.size();) {
        Client& c = clients[i];
        bool closed = false;
        if (FD_ISSET(c.sock.get(), &readable)) {
          char buf[1024];
          long long n = net::recv_some(c.sock.get(), buf, sizeof buf);
          if (n <= 0 || !net::send_all(c.sock.get(), buf, static_cast<size_t>(n)))
            closed = true;
        }
        if (closed) {
          std::string who = c.name;
          clients.erase(clients.begin() + static_cast<long>(i));  // destructor closes it
          std::cout << "Client " << who << " disconnected. Active clients: "
                    << clients.size() << std::endl;
        } else {
          ++i;
        }
      }
    }
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }
}
