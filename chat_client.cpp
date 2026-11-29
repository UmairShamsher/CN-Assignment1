// chat_client.cpp - Assignment (Section 11): chat client
// Two threads (R10): the main thread reads the keyboard and sends each line;
// a second thread receives data from the server and prints it.
// Uses net.hpp only (no #ifdef here).
// Usage: chat_client [HOST] [PORT]      (default 127.0.0.1 6000)
#include <atomic>
#include <iostream>
#include <string>
#include <thread>
#include "net.hpp"

static std::atomic<bool> g_server_closed{false};
static std::atomic<bool> g_leaving{false};   // true after we send /quit

// Second thread: show everything that the server sends.
static void receive_loop(socket_t s) {
  char buf[1024];
  for (;;) {
    long long n = net::recv_some(s, buf, sizeof buf);
    if (n <= 0) break;                                   // server closed or error
    std::cout.write(buf, static_cast<std::streamsize>(n));
    std::cout.flush();
  }
  g_server_closed = true;
  if (g_leaving)
    std::cout << "[Disconnected.]" << std::endl;
  else
    std::cout << "[The server closed the connection. Press Enter to exit.]" << std::endl;
}

int main(int argc, char** argv) {
  const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
  const char* port = (argc > 2) ? argv[2] : "6000";
  try {
    net::Runtime runtime;
    net::Socket s = net::tcp_connect(host, port);
    std::cout << "Connected to " << host << ":" << port
              << ". Type a message and press Enter. Type /quit to leave." << std::endl;

    std::thread receiver(receive_loop, s.get());         // R10

    std::string line;
    bool sent_quit = false;
    while (!g_server_closed && std::getline(std::cin, line)) {
      if (g_server_closed) break;
      if (!line.empty() && line.back() == '\r') line.pop_back();
      std::string out = line + "\n";
      if (line == "/quit") { g_leaving = true; sent_quit = true; }
      if (!net::send_all(s.get(), out.data(), out.size())) break;
      if (sent_quit) break;
    }
    if (!sent_quit && !g_server_closed) {                // Ctrl+Z / Ctrl+D: leave politely
      g_leaving = true;
      const std::string q = "/quit\n";
      net::send_all(s.get(), q.data(), q.size());
    }
    net::shutdown_send(s.get());                         // no more data from us
    receiver.join();                                     // wait until the server closes
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
  }
}
