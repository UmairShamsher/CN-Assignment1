// chat_server.cpp - Assignment (Section 11): multi-user chat server
// One thread, select(), up to 60 clients. Uses net.hpp only (no #ifdef here).
// Usage: chat_server [PORT]      (default port 6000)
#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "net.hpp"

constexpr size_t MAX_CLIENTS = 60;    // R1
constexpr size_t MAX_LINE = 1024;     // longest line that we accept (Section 11.3)

struct Client {
  net::Socket sock;
  std::string name;     // R3: user1, user2, ... until /nick
  std::string inbuf;    // R9: bytes that do not make a full line yet
  bool closing = false; // true: remove this client after this round
};

static std::vector<Client> g_clients;
static int g_next_user = 1;

// ---- Helpers -------------------------------------------------------------
static void send_line(Client& c, const std::string& text) {
  if (c.closing) return;
  std::string line = text + "\n";
  if (!net::send_all(c.sock.get(), line.data(), line.size())) c.closing = true;
}

// Send a line to every client except "skip" (nullptr = send to all).
static void broadcast(const std::string& text, const Client* skip) {
  for (Client& c : g_clients)
    if (&c != skip) send_line(c, text);
}

static bool name_in_use(const std::string& name) {
  for (const Client& c : g_clients)
    if (!c.closing && c.name == name) return true;
  return false;
}

// R5: 1 to 16 letters, digits, or _.
static bool valid_name(const std::string& name) {
  if (name.empty() || name.size() > 16) return false;
  for (unsigned char ch : name)
    if (!std::isalnum(ch) && ch != '_') return false;
  return true;
}

static std::string new_default_name() {
  std::string name;
  do {
    name = "user" + std::to_string(g_next_user++);
  } while (name_in_use(name));
  return name;
}

// ---- One complete line from one client -------------------------------------
static void handle_line(Client& c, const std::string& line) {
  if (line.empty()) return;

  if (line[0] != '/') {                                   // R4: chat text
    broadcast(c.name + ": " + line, &c);
    return;
  }

  std::istringstream in(line);
  std::string cmd, arg, extra;
  in >> cmd >> arg >> extra;

  if (cmd == "/nick") {                                   // R5
    if (arg.empty() || !extra.empty()) {
      send_line(c, "Error: use /nick NAME");
    } else if (!valid_name(arg)) {
      send_line(c, "Error: a name has 1 to 16 letters, digits, or _");
    } else if (arg == c.name) {
      send_line(c, "Error: that is already your name");
    } else if (name_in_use(arg)) {
      send_line(c, "Error: that name is in use");
    } else {
      std::string old = c.name;
      c.name = arg;
      std::cout << old << " is now " << c.name << std::endl;
      broadcast(old + " is now " + c.name, nullptr);      // tell everybody
    }
  } else if (cmd == "/who") {                             // R6
    std::vector<const Client*> list;
    for (const Client& o : g_clients)
      if (!o.closing) list.push_back(&o);
    std::sort(list.begin(), list.end(), [](const Client* a, const Client* b) {
      return a->sock.get() < b->sock.get();               // order of the socket numbers
    });
    std::string text = "Users:";
    for (const Client* o : list) text += " " + o->name;
    send_line(c, text);
  } else if (cmd == "/quit") {                            // R7
    send_line(c, "Bye");
    c.closing = true;
  } else {
    send_line(c, "Error: unknown command " + cmd + " (use /nick, /who, /quit)");
  }
}

// ---- Main loop -------------------------------------------------------------
int main(int argc, char** argv) {
  const char* port = (argc > 1) ? argv[1] : "6000";
  try {
    net::Runtime runtime;
    net::Socket listener = net::tcp_listen(port);
    std::cout << "Chat server on port " << port << " (max " << MAX_CLIENTS
              << " clients). Press Ctrl+C to stop." << std::endl;

    for (;;) {
      // 1. Build the fd_set: the listener + all clients (R2).
      fd_set readable;
      FD_ZERO(&readable);
      FD_SET(listener.get(), &readable);
      socket_t highest = listener.get();
      for (const Client& c : g_clients) {
        FD_SET(c.sock.get(), &readable);
        if (c.sock.get() > highest) highest = c.sock.get();
      }

      // 2. Wait until a socket is ready. (Windows ignores the first argument.)
      if (select(static_cast<int>(highest) + 1, &readable, nullptr, nullptr, nullptr) < 0) {
        std::cerr << "select failed: " << net::error_text(net::last_error()) << std::endl;
        return 1;
      }

      // 3. Listener ready: a new client.
      if (FD_ISSET(listener.get(), &readable)) {
        sockaddr_storage peer{};
        sock_len peer_len = sizeof peer;
        net::Socket s(accept(listener.get(), reinterpret_cast<sockaddr*>(&peer), &peer_len));
        if (s.valid()) {
          std::string who = net::peer_name(reinterpret_cast<sockaddr*>(&peer), peer_len);
          if (g_clients.size() >= MAX_CLIENTS) {          // R1
            const std::string full = "Error: the server is full\n";
            net::send_all(s.get(), full.data(), full.size());
            std::cout << "Refused " << who << " (server full)" << std::endl;
          } else {
            Client c;
            c.sock = std::move(s);
            c.name = new_default_name();                  // R3
            g_clients.push_back(std::move(c));
            Client& added = g_clients.back();
            std::cout << added.name << " joined from " << who
                      << " (clients: " << g_clients.size() << ")" << std::endl;
            send_line(added, "Welcome, " + added.name +
                             ". Commands: /nick NAME, /who, /quit");
            broadcast(added.name + " joined", &added);    // R8
          }
        }
      }

      // 4. Client ready: read into its buffer, then handle each complete line (R9).
      for (Client& c : g_clients) {
        if (c.closing || !FD_ISSET(c.sock.get(), &readable)) continue;
        char buf[1024];
        long long n = net::recv_some(c.sock.get(), buf, sizeof buf);
        if (n <= 0) { c.closing = true; continue; }       // closed or error
        c.inbuf.append(buf, static_cast<size_t>(n));

        size_t pos;
        while (!c.closing && (pos = c.inbuf.find('\n')) != std::string::npos) {
          std::string line = c.inbuf.substr(0, pos);
          c.inbuf.erase(0, pos + 1);
          if (!line.empty() && line.back() == '\r') line.pop_back();   // accept \r\n
          if (line.size() > MAX_LINE) {
            send_line(c, "Error: the line is too long");
            continue;
          }
          handle_line(c, line);
        }
        if (c.inbuf.size() > MAX_LINE) {                  // no end of line in 1024 bytes
          send_line(c, "Error: the line is too long");
          c.closing = true;
        }
      }

      // 5. Remove closed clients and tell the others (R8).
      for (size_t i = 0; i < g_clients.size();) {
        if (g_clients[i].closing) {
          std::string name = g_clients[i].name;
          g_clients.erase(g_clients.begin() + static_cast<long>(i));  // destructor closes it
          std::cout << name << " left (clients: " << g_clients.size() << ")" << std::endl;
          broadcast(name + " left", nullptr);
          i = 0;              // a failed send can mark another client; check the list again
        } else {
          ++i;
        }
      }
    }
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
  }
}
