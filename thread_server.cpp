// thread_server.cpp - Tutorial 8: echo server with one thread for each client
// NOTE: The manual (page 41) prints frame_server.cpp here by mistake.
// This version follows the rules in Section 10.1.2: std::thread, std::move of the
// Socket, a std::mutex for std::cout, a std::atomic counter, and detach().
#include <atomic>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include "net.hpp"

static std::mutex g_log_mutex;            // one thread writes to the console at a time
static std::atomic<int> g_active{0};      // number of connected clients

static void log_line(const std::string& text) {
  std::lock_guard<std::mutex> lock(g_log_mutex);
  std::cout << text << std::endl;
}

// Runs in its own thread: echo everything from one client.
static void serve_client(net::Socket client, std::string who) {
  int now = ++g_active;
  log_line("Client " + who + " connected. Active clients: " + std::to_string(now));

  char buf[1024];
  for (;;) {
    long long n = net::recv_some(client.get(), buf, sizeof buf);
    if (n <= 0) break;                                     // closed or error
    if (!net::send_all(client.get(), buf, static_cast<size_t>(n))) break;
  }

  now = --g_active;
  log_line("Client " + who + " disconnected. Active clients: " + std::to_string(now));
}  // the Socket destructor closes the client socket here

int main(int argc, char** argv) {
  const char* port = (argc > 1) ? argv[1] : "5000";
  try {
    net::Runtime runtime;
    net::Socket listener = net::tcp_listen(port);
    log_line(std::string("Thread echo server on port ") + port);

    for (;;) {
      sockaddr_storage peer{};
      sock_len peer_len = sizeof peer;
      net::Socket client(accept(listener.get(),
                                reinterpret_cast<sockaddr*>(&peer), &peer_len));
      if (!client.valid()) continue;
      std::string who = net::peer_name(reinterpret_cast<sockaddr*>(&peer), peer_len);
      std::thread(serve_client, std::move(client), who).detach();  // new thread
    }
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }
}
