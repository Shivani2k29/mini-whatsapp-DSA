# Mini WhatsApp (DSA Course Project)

A small WhatsApp-style chat application written in **C++**, built to show data structures and algorithms in a real project. The C++ program runs as a web server, and the chat screen is a web page that opens in the browser, so friends can chat from their own devices.

## Features

- Register and log in with your own username and password
- Add friends by username, search contacts, sort contacts A-Z, delete contacts
- Send and receive messages (each person has their own chat screen)
- Delete your last message and undo it
- Search a word inside a chat
- Chats are saved automatically and come back when the server restarts
- Works on phone screens too

## DSA Concepts Used

| Concept | Used for |
|---|---|
| Array | Users, each user's contacts, login sessions, deleted-message stack |
| Doubly linked list | Messages in a chat (`prev`, `next`, `head`, `tail`) |
| Stack (LIFO) | Delete last message and undo |
| Linear search | Finding users, contacts, words in a chat, and login tokens |
| Bubble sort | Sorting contacts A-Z |
| Array delete (shift left) | Removing a contact |
| Hash function (djb2) | Storing passwords as numbers, not plain text |
| Dynamic memory (`new`, `delete`) | Creating and freeing message nodes |
| File organization | Saving and loading data from `users.txt` |

### Time complexity

| Operation | Time |
|---|---|
| Add message, delete last, undo | O(1) |
| Show last 50 messages | O(n) |
| Find a user, contact or word | O(n) |
| Delete a contact | O(n) |
| Sort contacts (bubble sort) | O(n²) |

## Project Structure

```
main.cpp          C++ server and all data structures
httplib.h         cpp-httplib library (HTTP server)
web/index.html    Chat page (HTML, CSS, JavaScript)
users.txt         Saved accounts and chats (created automatically, not in the repository)
```

## How It Works

1. The browser opens the page from `web/index.html`.
2. When you click Send, JavaScript sends a request such as `/api/send` to the server.
3. `httplib.h` receives the request and calls the matching function in `main.cpp`.
4. That function uses the arrays, linked list and stack, then sends a reply.
5. The page asks the server for new messages every 2 seconds.

## Requirements

- A C++17 compiler with thread support (for example MinGW-w64 / WinLibs on Windows, or g++ on Linux and macOS)
- `httplib.h` in the same folder as `main.cpp` (already included)

## Build and Run

**Windows (MinGW-w64):**

```
g++ -std=c++17 -D_WIN32_WINNT=0x0A00 main.cpp -o chat -lws2_32 -static
.\chat.exe
```

**Linux / macOS:**

```
g++ -std=c++17 main.cpp -o chat -pthread
./chat
```

Then open `http://localhost:8080` in your browser, register an account, and add a friend by username.

## Chatting With Friends Outside Your Wi-Fi

Run a tunnel such as Cloudflare Tunnel in a second terminal:

```
cloudflared tunnel --protocol http2 --url http://localhost:8080
```

Share the `https://...trycloudflare.com` link it prints. Friends register or log in on that link. The link changes every time you start the tunnel, and the server computer must stay on.

## Limitations

- Maximum 10 users, 20 contacts per user
- New messages appear by polling every 2 seconds, not instantly
- Passwords use a simple hash function, so this is a learning project and not secure for real use
- Delete and undo affect only your own screen
- Queue, trees and graphs are not used in this version

## Credits

- HTTP server library: [cpp-httplib](https://github.com/yhirose/cpp-httplib) by Yuji Hirose