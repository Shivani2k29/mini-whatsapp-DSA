#include "httplib.h"     // must be the first include
#include <iostream>
#include <string>
#include <fstream>
#include <cctype>
#include <cstdlib>
#include <mutex>
#include <random>
using namespace std;

// ---------- One message = one node of the doubly linked list ----------
struct Message {
    string sender;
    string text;
    Message *prev, *next;
    Message(string s, string t) : sender(s), text(t), prev(nullptr), next(nullptr) {}
};

// ---------- What we remember about a deleted message (for undo) ----------
struct Deleted {
    string sender;
    string text;
};

// ---------- One chat = one contact + its messages ----------
class Chat {
public:
    string name;                       // the other person's username
    Message *head = nullptr, *tail = nullptr;
    int count = 0;

    Deleted stack[50];                 // stack of deleted messages
    int top = -1;

    void addMessage(string sender, string text) {
        Message* m = new Message(sender, text);
        if (tail == nullptr) {
            head = tail = m;
        } else {
            tail->next = m;
            m->prev = tail;
            tail = m;
        }
        count++;
    }

    bool deleteLast() {
        if (tail == nullptr) return false;
        if (top == 49) return false;
        stack[++top] = {tail->sender, tail->text};   // push
        Message* old = tail;
        tail = tail->prev;
        if (tail != nullptr) tail->next = nullptr;
        else head = nullptr;
        delete old;
        count--;
        return true;
    }

    bool undoDelete() {
        if (top == -1) return false;
        Deleted d = stack[top--];                    // pop
        addMessage(d.sender, d.text);
        return true;
    }
};

// ---------- Every user has their own array of chats ----------
const int MAX_CHATS = 20;
const int MAX_USERS = 10;

struct User {
    string name;
    unsigned long long pass = 0;       // password stored as a hash number
    Chat chats[MAX_CHATS];
    int chatCount = 0;
};

User users[MAX_USERS];                 // array of all users
int userCount = 0;

// ---------- Login sessions (token -> user number) ----------
struct Session {
    string token;
    int user;
};
Session sessions[200];
int sessionNext = 0;

string makeSession(int user) {
    static mt19937_64 rng(random_device{}());
    const char* hx = "0123456789abcdef";
    string t;
    for (int i = 0; i < 32; i++) t += hx[rng() % 16];
    sessions[sessionNext % 200] = {t, user};
    sessionNext++;
    return t;
}

// ---------- Helper functions ----------
// A simple hash function (djb2) for passwords
unsigned long long hashPass(const string& s) {
    unsigned long long h = 5381;
    for (char c : s) h = h * 33 + (unsigned char)c;
    return h;
}

string lower(string s) {
    for (size_t i = 0; i < s.length(); i++)
        s[i] = tolower((unsigned char)s[i]);
    return s;
}

bool validName(const string& s) {
    if (s.size() < 3 || s.size() > 15) return false;
    for (char c : s)
        if (!(isalnum((unsigned char)c) || c == '_')) return false;
    return true;
}

// Linear search: find a user by name
int findUser(const string& name) {
    string n = lower(name);
    for (int i = 0; i < userCount; i++)
        if (lower(users[i].name) == n) return i;
    return -1;
}

// Linear search: find a chat inside one user's contact array
int findChat(User& U, const string& name) {
    string n = lower(name);
    for (int i = 0; i < U.chatCount; i++)
        if (lower(U.chats[i].name) == n) return i;
    return -1;
}

int addChatTo(User& U, const string& name) {
    if (U.chatCount >= MAX_CHATS) return -1;
    U.chats[U.chatCount].name = name;
    return U.chatCount++;
}

string clean(string s) {
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == '\n' || s[i] == '\r' || s[i] == '\t') s[i] = ' ';
    if (s.size() > 500) s = s.substr(0, 500);
    return s;
}

// ---------- Delete a contact: free messages, shift the array left ----------
void deleteContact(User& U, int id) {
    Message* cur = U.chats[id].head;
    while (cur != nullptr) {
        Message* nx = cur->next;
        delete cur;
        cur = nx;
    }
    U.chats[id].head = U.chats[id].tail = nullptr;

    for (int i = id; i < U.chatCount - 1; i++)
        U.chats[i] = U.chats[i + 1];

    U.chats[U.chatCount - 1] = Chat();
    U.chatCount--;
}

// ---------- Bubble sort for one user's contacts ----------
void bubbleSortContacts(User& U) {
    for (int i = 0; i < U.chatCount - 1; i++) {
        bool swapped = false;
        for (int j = 0; j < U.chatCount - 1 - i; j++) {
            if (lower(U.chats[j].name) > lower(U.chats[j + 1].name)) {
                Chat temp = U.chats[j];
                U.chats[j] = U.chats[j + 1];
                U.chats[j + 1] = temp;
                swapped = true;
            }
        }
        if (!swapped) break;
    }
}

// ---------- File storage (users.txt) ----------
// U|name|passwordhash   then   C|contact   then   M|sender|text
void saveData() {
    ofstream f("users.txt");
    for (int u = 0; u < userCount; u++) {
        f << "U|" << users[u].name << "|" << users[u].pass << "\n";
        for (int i = 0; i < users[u].chatCount; i++) {
            Chat& c = users[u].chats[i];
            f << "C|" << c.name << "\n";
            for (Message* cur = c.head; cur != nullptr; cur = cur->next)
                f << "M|" << cur->sender << "|" << cur->text << "\n";
        }
    }
}

void loadData() {
    ifstream f("users.txt");
    if (!f) return;
    string line;
    while (getline(f, line)) {
        if (line.size() < 2) continue;
        if (line[0] == 'U' && userCount < MAX_USERS) {
            string rest = line.substr(2);
            size_t p = rest.find('|');
            if (p == string::npos) continue;
            users[userCount].name = rest.substr(0, p);
            users[userCount].pass = strtoull(rest.substr(p + 1).c_str(), nullptr, 10);
            userCount++;
        } else if (line[0] == 'C' && userCount > 0) {
            User& U = users[userCount - 1];
            if (U.chatCount < MAX_CHATS) U.chats[U.chatCount++].name = line.substr(2);
        } else if (line[0] == 'M' && userCount > 0) {
            User& U = users[userCount - 1];
            if (U.chatCount == 0) continue;
            size_t p = line.find('|', 2);
            if (p == string::npos) continue;
            U.chats[U.chatCount - 1].addMessage(line.substr(2, p - 2), line.substr(p + 1));
        }
    }
}

// ---------- JSON helpers ----------
string esc(const string& s) {
    string o;
    for (char c : s) {
        if (c == '"') o += "\\\"";
        else if (c == '\\') o += "\\\\";
        else if (c == '\n') o += "\\n";
        else if (c == '\t') o += "\\t";
        else if (c == '\r') { }
        else o += c;
    }
    return o;
}

string msgJson(Message* m) {
    return "{\"sender\":\"" + esc(m->sender) + "\",\"text\":\"" + esc(m->text) + "\"}";
}

// Linear search inside one chat
string searchJson(Chat& c, const string& word) {
    string j = "[";
    bool first = true;
    for (Message* cur = c.head; cur != nullptr; cur = cur->next) {
        if (cur->text.find(word) != string::npos) {
            if (!first) j += ",";
            j += msgJson(cur);
            first = false;
        }
    }
    return j + "]";
}

// Who is calling? Returns the user number, or -1 if the token is not valid
int getUser(const httplib::Request& req) {
    string t = req.get_param_value("t");
    if (t.empty()) return -1;
    int lim = sessionNext < 200 ? sessionNext : 200;
    for (int i = 0; i < lim; i++)
        if (sessions[i].token == t) return sessions[i].user;
    return -1;
}

// Read "id" and check it is one of this user's chats
int getChatId(User& U, const httplib::Request& req) {
    if (!req.has_param("id")) return -1;
    int id = atoi(req.get_param_value("id").c_str());
    if (id < 0 || id >= U.chatCount) return -1;
    return id;
}

void fail(httplib::Response& res, int status, const string& msg) {
    res.status = status;
    res.set_content(msg, "text/plain");
}

int main() {
    loadData();

    httplib::Server svr;
    mutex m;

    svr.set_mount_point("/", "./web");

    // ----- Register a new account -----
    svr.Post("/api/register", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        string name = req.get_param_value("name");
        string pass = req.get_param_value("pass");
        if (!validName(name)) { fail(res, 400, "Name must be 3-15 letters, digits or _"); return; }
        if (pass.size() < 3) { fail(res, 400, "Password must be at least 3 characters"); return; }
        if (findUser(name) >= 0) { fail(res, 409, "This name is already taken"); return; }
        if (userCount >= MAX_USERS) { fail(res, 400, "User limit reached"); return; }

        users[userCount].name = name;
        users[userCount].pass = hashPass(pass);
        int ui = userCount++;
        saveData();

        string tok = makeSession(ui);
        res.set_content("{\"token\":\"" + tok + "\",\"name\":\"" + esc(name) + "\"}", "application/json");
    });

    // ----- Log in -----
    svr.Post("/api/login", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        string name = req.get_param_value("name");
        string pass = req.get_param_value("pass");
        int ui = findUser(name);
        if (ui < 0 || users[ui].pass != hashPass(pass)) {
            fail(res, 401, "Wrong name or password");
            return;
        }
        string tok = makeSession(ui);
        res.set_content("{\"token\":\"" + tok + "\",\"name\":\"" + esc(users[ui].name) + "\"}", "application/json");
    });

    // ----- Who am I (used to check a saved login) -----
    svr.Get("/api/me", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        res.set_content("{\"name\":\"" + esc(users[ui].name) + "\"}", "application/json");
    });

    // ----- My contacts (optionally filtered by "q") -----
    svr.Get("/api/contacts", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        User& U = users[ui];

        string q = lower(req.get_param_value("q"));
        string j = "[";
        bool first = true;
        for (int i = 0; i < U.chatCount; i++) {
            // Linear search: skip the contact if the name does not contain q
            if (q != "" && lower(U.chats[i].name).find(q) == string::npos) continue;

            if (!first) j += ",";
            first = false;

            string last = "";
            if (U.chats[i].tail != nullptr) {
                if (U.chats[i].tail->sender == "Me") last = "You: ";
                last += U.chats[i].tail->text;
            }
            j += "{\"id\":" + to_string(i) + ",\"name\":\"" + esc(U.chats[i].name) +
                 "\",\"last\":\"" + esc(last) + "\"}";
        }
        j += "]";
        res.set_content(j, "application/json");
    });

    // ----- Last 50 messages of one chat -----
    svr.Get("/api/messages", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        User& U = users[ui];
        int id = getChatId(U, req);
        if (id < 0) { res.status = 400; return; }
        Chat& c = U.chats[id];

        Message* start = c.tail;                 // walk back using prev
        int n = 1;
        while (start != nullptr && start->prev != nullptr && n < 50) {
            start = start->prev;
            n++;
        }

        string j = "[";                          // walk forward using next
        for (Message* cur = start; cur != nullptr; cur = cur->next) {
            if (cur != start) j += ",";
            j += msgJson(cur);
        }
        j += "]";
        res.set_content(j, "application/json");
    });

    // ----- Send a message to a friend -----
    svr.Post("/api/send", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        User& U = users[ui];
        int id = getChatId(U, req);
        string text = clean(req.get_param_value("text"));
        if (id < 0 || text.find_first_not_of(' ') == string::npos) { res.status = 400; return; }

        int other = findUser(U.chats[id].name);
        if (other < 0) { fail(res, 400, "This user no longer exists"); return; }

        // my copy of the chat
        U.chats[id].addMessage("Me", text);

        // the friend's copy of the chat
        User& O = users[other];
        int k = findChat(O, U.name);
        if (k < 0) k = addChatTo(O, U.name);    // new chat appears on the friend's screen
        if (k >= 0) O.chats[k].addMessage(U.name, text);

        saveData();
        res.set_content("ok", "text/plain");
    });

    // ----- Delete my last message (only from my screen) -----
    svr.Post("/api/delete", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        int id = getChatId(users[ui], req);
        if (id < 0) { res.status = 400; return; }
        if (users[ui].chats[id].deleteLast()) saveData();
        res.set_content("ok", "text/plain");
    });

    // ----- Undo delete -----
    svr.Post("/api/undo", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        int id = getChatId(users[ui], req);
        if (id < 0) { res.status = 400; return; }
        if (users[ui].chats[id].undoDelete()) saveData();
        res.set_content("ok", "text/plain");
    });

    // ----- Search a word in one chat -----
    svr.Get("/api/search", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        int id = getChatId(users[ui], req);
        string word = req.get_param_value("word");
        if (id < 0 || word.empty()) { res.status = 400; return; }
        res.set_content(searchJson(users[ui].chats[id], word), "application/json");
    });

    // ----- Add a contact (must be a registered user) -----
    svr.Post("/api/addcontact", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        User& U = users[ui];
        string name = req.get_param_value("name");

        int other = findUser(name);
        if (other < 0) { fail(res, 404, "No user with the name \"" + name + "\""); return; }
        if (other == ui) { fail(res, 400, "You cannot add yourself"); return; }
        if (findChat(U, users[other].name) >= 0) { fail(res, 409, "Already in your contacts"); return; }
        if (addChatTo(U, users[other].name) < 0) { fail(res, 400, "Contact list is full"); return; }

        saveData();
        res.set_content("ok", "text/plain");
    });

    // ----- Delete a contact (only from my list) -----
    svr.Post("/api/deletecontact", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        int id = getChatId(users[ui], req);
        if (id < 0) { res.status = 400; return; }
        deleteContact(users[ui], id);
        saveData();
        res.set_content("ok", "text/plain");
    });

    // ----- Sort my contacts A-Z -----
    svr.Post("/api/sort", [&](const httplib::Request& req, httplib::Response& res) {
        lock_guard<mutex> lock(m);
        int ui = getUser(req);
        if (ui < 0) { res.status = 401; return; }
        bubbleSortContacts(users[ui]);
        saveData();
        res.set_content("ok", "text/plain");
    });

    cout << "Mini WhatsApp is running.\n";
    cout << "Open http://localhost:8080 in your browser.\n";
    cout << "Press Ctrl+C here to stop.\n";

    if (!svr.listen("0.0.0.0", 8080))
        cout << "Could not start the server. Is port 8080 already in use?\n";

    return 0;
}