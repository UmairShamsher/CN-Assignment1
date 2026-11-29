# Computer Networks – Assignment 1

**Network Programming in C++ (Windows, Visual Studio)**

Group members: UMAIR SHAMSHER 251201041 - DS02

| Part | Marks | Content |
|---   |---|---|
| 1    | 4 | Run all server/client examples of the lab manual and save screenshots of every output |
| 2    | 5 | Multi-user chat system (Section 11 of the lab manual) |
| 3    | 1 | This public GitHub repository |

---

## Environment

| Item | Version |
|   ---|---|
| Operating system | Windows |
| Compiler | Microsoft Visual Studio 2026, MSVC 19.51 (x86) |
| Terminal | Developer Command Prompt for VS |
| Compile command | `cl /std:c++17 /EHsc <file>.cpp` |
| Test tools | Ncat 7.993 (Nmap), Windows telnet, PuTTY 0.85, curl.exe, PowerShell, Google Chrome |

## Repository layout

```
net.hpp                   portable socket layer (Tutorial 3) – used by every program after Tutorial 2
hello.cpp                 compiler test (Section 2.3)
daytime_server.cpp        Tutorial 1
daytime_client.cpp        Tutorial 2
daytime_server2.cpp       Tutorial 3 (with net.hpp)
daytime_client2.cpp       Tutorial 3 (with net.hpp)
echo_server.cpp           Tutorial 4
echo_client.cpp           Tutorial 4
web_server.cpp            Tutorial 5
www/                      web pages for the web server (index.html, about.html, style.css)
frame_server.cpp          Tutorial 6
frame_client.cpp          Tutorial 6
thread_server.cpp         Tutorial 8
web_server_threads.cpp    Tutorial 8, Section 10.1.4
select_server.cpp         Tutorial 9
chat_server.cpp           Part 2 – chat server
chat_client.cpp           Part 2 – chat client
screenshots/              all output screenshots
```

---

## Part 1 – Examples of the lab manual

| # | Program | Manual | Port | Tests | Screenshots |
|---|---|---|---|---|---|
| 0 | hello | 2.3 | – | compile and run | `00_hello` |
| 1 | Daytime server | Tutorial 1 | 1313 | ncat, telnet, PuTTY (Raw), netstat | `01a`–`01d` |
| 2 | Daytime client | Tutorial 2 | 1313 | IP address, host name, server stopped (error 10061) | `02a`, `02b` |
| 3 | net.hpp + daytime server2/client2 | Tutorial 3 | 1313 | own client, ncat, error message as text | `03a`, `03b` |
| 4 | Echo server + client | Tutorial 4 | 5000 | echo, disconnect, ncat | `04a`–`04c` |
| 5 | Web server | Tutorial 5 | 8080 | browser, 404, server log, curl (200/HEAD/404/405), path traversal (400), manual request, idle client | `05a`–`05g` |
| 6 | Frame server + client | Tutorial 6 | 5001 | `one two three` → `ONE TWO THREE`, server: 3, 3, 5 bytes | `06_frame` |
| 7 | Thread server + threaded web server | Tutorial 8 | 5000 / 8080 | two clients at the same time, idle client does not block the browser | `07a`, `07a2`, `07b` |
| 8 | Select server | Tutorial 9 | 5000 | two clients, one thread | `08a`, `08b` |

### Notes on Part 1

1. **net.hpp** contains the two additions that the manual asks for: `local_time()` (Section 5.5) and `send_msg()` / `recv_msg()` (Section 8.3).
2. **Thread server (page 41):** the manual prints the code of `frame_server.cpp` under the heading `thread_server.cpp`. We wrote `thread_server.cpp` from the rules in Section 10.1.2 (`std::thread`, `std::move` of the socket, `std::mutex` for the console, `std::atomic` counter, `detach()`). The output matches the expected `Active clients: 2`.
3. **Select server:** the program is listed on pages 3 and 7, but the manual has no code for it. We wrote `select_server.cpp` with one thread and `select()`, using only `net.hpp`.
4. **Threaded web server (Section 10.1.4):** saved as a separate file, `web_server_threads.cpp`, so that the original `web_server.cpp` stays unchanged.
5. **Web server Test 4:** the Windows telnet client sends hidden telnet negotiation bytes when it connects, so the server answered `400 Bad Request`. We used the Windows command from the manual instead (PowerShell + ncat), which gave `200 OK`.
6. **Not done:** daytime Test 6 (Linux only, port 13 with sudo) and daytime Test 4 (needs a second computer). The CMake file in Section 2.5.8 is an optional build method; we compiled every program with `cl`.

---

## Part 2 – Multi-user chat system

### How to run

```
cl /std:c++17 /EHsc chat_server.cpp
cl /std:c++17 /EHsc chat_client.cpp
chat_server                 (terminal 1, port 6000)
chat_client                 (terminal 2, 3, ...; default 127.0.0.1 6000)
chat_client HOST PORT       (connect to another computer)
```

Commands: `/nick NAME`, `/who`, `/quit`. Any other line is chat text.

### Design (Section 11.3)

**Server** – one thread and `select()`. Each loop builds an `fd_set` with the listener and all clients, waits in `select()`, accepts new clients, and reads data from ready clients into the input buffer of that client (`inbuf`). Each complete line (`\n`, or `\r\n`) is then handled as chat text or as a command. Incomplete data stays in the buffer for the next `recv()`. Closed clients are removed at the end of the loop, and the other clients get a leave message.

**Client** – two threads. The main thread reads the keyboard and sends each line. A second thread receives data from the server and prints it, so incoming text appears while the user types. At the end of input (Ctrl+Z) the client sends `/quit`.

Both files use only `net.hpp` and contain no `#ifdef`.

### Check table (Section 11.7)

| Check | Requirement | Pass | Screenshot |
|---|---|---|---|
| Three clients can chat at the same time | R1, R2, R4 | ✅ | `p2_05_three_clients` |
| A new client has a name userN | R3 | ✅ | `p2_01_join` |
| /nick, /who and /quit work | R5, R6, R7 | ✅ | `p2_02`, `p2_03`, `p2_04` |
| A bad or duplicate name gives an error | R5 | ✅ | `p2_03_who_errors` |
| Join and leave messages appear | R8 | ✅ | `p2_01_join`, `p2_04_quit` |
| A line that arrives in two parts is handled as one line | R9 | ✅ | `p2_07_partial_line` |
| Three lines that arrive in one block are handled as three lines | R9 | ✅ | `p2_08_merged_lines` |
| The client shows incoming text while you type | R10 | ✅ | `p2_06_typing` |
| Both programs compile on Windows and on Linux with no change | R11 | ✅ | `p2_01_join` (Windows) |

Other details:
- The server accepts at most 60 clients (R1). Client 61 gets `Error: the server is full`.
- Names have 1 to 16 letters, digits or `_` (R5).
- The maximum line length is 1024 bytes.
- **R9 test on Windows:** the manual's stress test uses `printf` and `nc` (Linux, WSL or Git Bash). On Windows we sent the same bytes with PowerShell: `Hel`, a 2-second pause, then `lo\n`. The other clients saw nothing for 2 seconds, then `user6: Hello`.

### Known limits (Section 11.8)
- The server uses a blocking `send_all()`. A client that does not read can block the server.
- No encryption and no login.
- IPv4 only.
- The client prints incoming text in the middle of a half-typed line.

  ---

## Bonus – Denial of service against the web server

The provided `web_server.cpp` serves one client at a time (Section 7.10).
Malformed input (huge requests, broken `%` codes, null bytes, connection
resets) did **not** crash it — the real weakness is the single-threaded design.

A **Slowloris** attack (`slowloris.ps1`, with a `slowloris.py` version) opens one
connection, starts an HTTP request and never finishes it, sending one short
header line every 3 seconds to stay under the server's 5-second read timeout.
The server stays busy with this single client and cannot serve anyone else, so
the browser cannot load the page. Stopping the script frees the server at once.

The threaded web server from Section 10.1.4 (`web_server_threads.cpp`) is **not**
affected, because each client runs in its own thread.

**Files:** `slowloris.ps1`, `slowloris.py`
**Screenshots:** `bonus_01_attack`, `bonus_02_threaded_resists`

