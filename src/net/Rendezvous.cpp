#include "net/Rendezvous.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#ifdef _MSC_VER
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#endif
#else
#include "net/Crypto.h"
#include "net/Http.h"
#include <netdb.h>
#include <netinet/in.h>
#include <random>
#include <sys/socket.h>
#endif

namespace ac::net {
namespace {
using namespace std::chrono_literals;
constexpr char kAlphabet[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";  // no 0/O, 1/I/L
// New codes also leave out the pairs that look alike: S and 5, Z and 2, B and 8, U and V.
constexpr char kClear[] = "ACDEFGHJKMNPQRTVWXY34679";
constexpr size_t kLetters = sizeof(kClear) - 1;
constexpr uint8_t kPunch[4] = {0xAC, 'R', 'P', '1'};
constexpr uint32_t kCookie = 0x2112A442;
constexpr size_t kMaxTargets = 12;
constexpr int kExtraSockets = 128, kNearGuesses = 600, kMaxGuesses = 3000, kGuessesPerSecond = 400;
// With 128 doors open among 64512, 3000 random tries miss them all 1 time in 380.

bool Same(const ENetAddress& a, const ENetAddress& b) { return a.host == b.host && a.port == b.port; }
bool Inside(uint32_t host) {  // an address that only exists inside a home, an operator or a VPN
    uint8_t b[4]; std::memcpy(b, &host, 4);
    return b[0] == 10 || (b[0] == 192 && b[1] == 168) || (b[0] == 172 && b[1] >= 16 && b[1] < 32) || (b[0] == 100 && b[1] >= 64 && b[1] < 128) || (b[0] == 169 && b[1] == 254);
}

struct Keys { std::array<uint8_t, 32> cipher{}; std::array<uint8_t, 16> topic{}, punch{}; };
#ifdef _WIN32
void Random(void* out, size_t size) { BCryptGenRandom(nullptr, static_cast<PUCHAR>(out), static_cast<ULONG>(size), BCRYPT_USE_SYSTEM_PREFERRED_RNG); }

bool Derive(const std::string& code, Keys& keys) {
    BCRYPT_ALG_HANDLE hash = nullptr;
    if (BCryptOpenAlgorithmProvider(&hash, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)) return false;
    uint8_t out[64], salt[] = "ArenaColiseum/sala/1";
    const bool ok = !BCryptDeriveKeyPBKDF2(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(code.data())), static_cast<ULONG>(code.size()), salt, sizeof(salt) - 1, 200000, out, sizeof(out), 0);
    BCryptCloseAlgorithmProvider(hash, 0);
    std::memcpy(keys.cipher.data(), out, 32); std::memcpy(keys.topic.data(), out + 32, 16); std::memcpy(keys.punch.data(), out + 48, 16);
    return ok;
}

// AES-256-GCM. Sealed layout: 12 bytes nonce, text, 16 bytes tag.
bool Crypt(bool seal, const Keys& keys, const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    if (!seal && in.size() < 28) return false;
    BCRYPT_ALG_HANDLE aes = nullptr; BCRYPT_KEY_HANDLE key = nullptr;
    if (BCryptOpenAlgorithmProvider(&aes, BCRYPT_AES_ALGORITHM, nullptr, 0)) return false;
    bool ok = !BCryptSetProperty(aes, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)), sizeof(BCRYPT_CHAIN_MODE_GCM), 0) &&
              !BCryptGenerateSymmetricKey(aes, &key, nullptr, 0, const_cast<PUCHAR>(keys.cipher.data()), 32, 0);
    if (ok) {
        uint8_t nonce[12], tag[16];
        const size_t text = seal ? in.size() : in.size() - 28;
        if (seal) Random(nonce, 12); else { std::memcpy(nonce, in.data(), 12); std::memcpy(tag, in.data() + 12 + text, 16); }
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info; BCRYPT_INIT_AUTH_MODE_INFO(info);
        info.pbNonce = nonce; info.cbNonce = 12; info.pbTag = tag; info.cbTag = 16;
        std::vector<uint8_t> result(text + 1); ULONG done = 0;
        PUCHAR source = const_cast<PUCHAR>(in.data()) + (seal ? 0 : 12);
        ok = !(seal ? BCryptEncrypt(key, source, static_cast<ULONG>(text), &info, nullptr, 0, result.data(), static_cast<ULONG>(text), &done, 0)
                    : BCryptDecrypt(key, source, static_cast<ULONG>(text), &info, nullptr, 0, result.data(), static_cast<ULONG>(text), &done, 0));
        result.resize(text);
        if (ok && seal) { out.assign(nonce, nonce + 12); out.insert(out.end(), result.begin(), result.end()); out.insert(out.end(), tag, tag + 16); }
        else if (ok) out = std::move(result);
    }
    if (key) BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(aes, 0);
    return ok;
}
#else
void Random(void* out, size_t size) { std::random_device source; for (size_t i = 0; i < size; ++i) static_cast<uint8_t*>(out)[i] = static_cast<uint8_t>(source()); }  // /dev/urandom
bool Derive(const std::string& code, Keys& keys) {
    const std::vector<uint8_t> out = portable::Pbkdf2(code, "ArenaColiseum/sala/1", 200000, 64);
    std::memcpy(keys.cipher.data(), out.data(), 32); std::memcpy(keys.topic.data(), out.data() + 32, 16); std::memcpy(keys.punch.data(), out.data() + 48, 16);
    return true;
}
bool Crypt(bool seal, const Keys& keys, const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    if (!seal) return portable::Open(keys.cipher.data(), in, out);
    uint8_t nonce[12]; Random(nonce, 12); out = portable::Seal(keys.cipher.data(), nonce, in);
    return true;
}
#endif

std::string ToHex(const uint8_t* data, size_t size) {
    std::string s;
    for (size_t i = 0; i < size; ++i) { s += "0123456789abcdef"[data[i] >> 4]; s += "0123456789abcdef"[data[i] & 15]; }
    return s;
}
bool FromHex(const std::string& s, std::vector<uint8_t>& out) {
    if (s.empty() || s.size() % 2 || s.size() > 1024) return false;
    out.clear(); int high = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i]; const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0) return false;
        if (i % 2) out.push_back(static_cast<uint8_t>(high << 4 | v)); else high = v;
    }
    return true;
}

std::mutex g_registry;
std::vector<std::pair<ENetHost*, Rendezvous*>> g_active;
}  // namespace

// Everything the background threads touch. They may outlive the Rendezvous
// (a name lookup cannot be interrupted), so they own a share of it.
struct Rendezvous::Shared {
    std::mutex lock;
    std::condition_variable wake;
    std::atomic<bool> stop{false}, sent{false}, failed{false};
    std::deque<std::vector<uint8_t>> outbox, inbox;
    std::array<ENetAddress, 2> stun{};
    std::atomic<bool> keysReady{false};
    Keys keys;
    void Rest(std::chrono::milliseconds time) { std::unique_lock<std::mutex> hold(lock); wake.wait_for(hold, time, [this] { return stop.load(); }); }
    void Take(const std::string& line) {
        std::vector<uint8_t> sealed, text;
        if (!FromHex(line, sealed) || !Crypt(false, keys, sealed, text)) return;
        std::lock_guard<std::mutex> hold(lock);
        if (inbox.size() < 32) inbox.push_back(std::move(text));
    }
#ifdef _WIN32
    HINTERNET session{nullptr}, connection{nullptr}, listening{nullptr};
    bool secure{true};
    void Open(const std::string& mailbox) {
        std::string url = mailbox; INTERNET_PORT port = 443;
        if (url.rfind("https://", 0) == 0) url = url.substr(8); else if (url.rfind("http://", 0) == 0) { url = url.substr(7); secure = false; port = 80; }
        if (const size_t colon = url.find(':'); colon != std::string::npos) { port = static_cast<INTERNET_PORT>(std::atoi(url.c_str() + colon + 1)); url = url.substr(0, colon); }
        session = WinHttpOpen(L"ArenaColiseum", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (session) connection = WinHttpConnect(session, std::wstring(url.begin(), url.end()).c_str(), port, 0);
    }
    HINTERNET Request(const wchar_t* verb, const std::string& path) {
        return connection ? WinHttpOpenRequest(connection, verb, std::wstring(path.begin(), path.end()).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    }
    static DWORD Status(HINTERNET request) {
        DWORD code = 0, size = sizeof(code);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX);
        return code;
    }
    // The mailbox sends one line per message, and empty lines to stay alive.
    void Listen(const std::string& path) {
        HINTERNET request = nullptr;
        { std::lock_guard<std::mutex> hold(lock); if (stop) return; request = listening = Request(L"GET", path); }
        if (!request) { failed = true; return; }
        WinHttpSetTimeouts(request, 8000, 8000, 8000, 80000);
        std::string line; char buffer[2048]; DWORD count = 0;
        if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr) && Status(request) == 200) {
            failed = false;
            // Ask how much has arrived first: a plain read waits for a full buffer.
            while (!stop && WinHttpQueryDataAvailable(request, &count) && count && WinHttpReadData(request, buffer, std::min<DWORD>(count, sizeof(buffer)), &count) && count)
                for (DWORD i = 0; i < count; ++i) { if (buffer[i] == '\n') { Take(line); line.clear(); } else if (buffer[i] != '\r' && line.size() < 2048) line += buffer[i]; }
        } else if (!stop) failed = true;
        std::lock_guard<std::mutex> hold(lock);
        if (listening) { WinHttpCloseHandle(listening); listening = nullptr; }
    }
    void Post(const std::string& path, const std::vector<uint8_t>& text) {
        std::vector<uint8_t> sealed;
        if (!Crypt(true, keys, text, sealed)) { failed = true; return; }
        std::string body = ToHex(sealed.data(), sealed.size());
        for (int attempt = 0; attempt < 4 && !stop; ++attempt) {
            HINTERNET request = Request(L"POST", path); bool ok = false;
            if (request) {
                WinHttpSetTimeouts(request, 8000, 8000, 8000, 8000);
                ok = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, body.data(), static_cast<DWORD>(body.size()), static_cast<DWORD>(body.size()), 0) && WinHttpReceiveResponse(request, nullptr) && Status(request) == 200;
                WinHttpCloseHandle(request);
            }
            if (ok) { sent = true; failed = false; return; }
            Rest(std::chrono::milliseconds(700 << attempt));
        }
        if (!stop) failed = true;
    }
    ~Shared() { if (connection) WinHttpCloseHandle(connection); if (session) WinHttpCloseHandle(session); }
#else
    std::string base;
    void Open(const std::string& mailbox) { base = mailbox; }
    // JSON lines instead of plain text: some systems hold back the start
    // of a text answer. Every message arrives as ..."message":"<hex>"...
    void Listen(std::string path) {
        if (const size_t raw = path.find("/raw"); raw != std::string::npos) path.replace(raw, 4, "/json");
        std::string line; bool heard = false;
        const int status = HttpRequest(base + path, nullptr, 80, [&](const char* data, size_t size) {
            heard = true; failed = false;
            for (size_t i = 0; i < size; ++i) {
                if (data[i] != '\n') { if (line.size() < 4096) line += data[i]; continue; }
                constexpr char mark[] = "\"message\":\"";
                if (const size_t at = line.find(mark); at != std::string::npos) { const size_t from = at + sizeof(mark) - 1; Take(line.substr(from, line.find('"', from) - from)); }
                line.clear();
            }
            return !stop.load();
        });
        if (status == 200) failed = false; else if (!stop && !heard) failed = true;
    }
    void Post(const std::string& path, const std::vector<uint8_t>& text) {
        std::vector<uint8_t> sealed;
        if (!Crypt(true, keys, text, sealed)) { failed = true; return; }
        const std::string body = ToHex(sealed.data(), sealed.size());
        for (int attempt = 0; attempt < 4 && !stop; ++attempt) {
            if (HttpRequest(base + path, &body, 8, [](const char*, size_t) { return true; }) == 200) { sent = true; failed = false; return; }
            Rest(std::chrono::milliseconds(700 << attempt));
        }
        if (!stop) failed = true;
    }
#endif
};

Rendezvous::Rendezvous() = default;
Rendezvous::~Rendezvous() { End(); }

std::string Rendezvous::NewCode() {
    std::string code;
    while (code.size() < 9) {
        if (code.size() == 4) code += '-';
        uint8_t byte = 0; Random(&byte, 1);
        if (byte < 256 / kLetters * kLetters) code += kClear[byte % kLetters];
    }
    return code;
}

bool Rendezvous::ParseCode(const std::string& text, std::string& code) {
    std::string clean;
    for (char c : text) {
        if (c == ' ' || c == '-') continue;
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
        if (!std::strchr(kAlphabet, c) || !c) return false;
        clean += c;
    }
    if (clean.size() != 8) return false;
    code = clean.substr(0, 4) + "-" + clean.substr(4);
    return true;
}

void Rendezvous::Begin(ENetHost* host, const std::string& code, bool hosting, const std::vector<ENetAddress>& local, const RendezvousServices& services) {
    End();
    host_ = host; hosting_ = hosting; local_ = local; heard_ = known_ = found_ = quiet_ = dirty_ = false; foundAddress_ = {}; published_ = 0;
    mapped_ = {}; stun_ = {}; targets_.clear(); guesses_.clear(); lastGuess_ = Clock::now(); nextExtra_ = {};
    begun_ = nextStun_ = nextPunch_ = Clock::now(); nextPublish_ = begun_ + 1500ms;  // give STUN a moment first
    shared_ = std::make_shared<Shared>();
    { std::lock_guard<std::mutex> hold(g_registry); g_active.emplace_back(host, this); }
    host->intercept = &Rendezvous::Intercept;
#ifdef _WIN32
    // Knocking on a closed port must not turn later reads into errors.
    { BOOL off = FALSE; DWORD got = 0; WSAIoctl(host->socket, _WSAIOW(IOC_VENDOR, 12), &off, sizeof(off), nullptr, 0, &got, nullptr, nullptr); }
#endif
    Random(transaction_.data(), transaction_.size());
    auto shared = shared_;
    std::thread([shared, services] {
#ifdef _WIN32
        WSADATA data; if (WSAStartup(MAKEWORD(2, 2), &data)) return;
#endif
        for (size_t i = 0; i < services.stun.size() && i < 2; ++i) {
            addrinfo hints{}, *info = nullptr; hints.ai_family = AF_INET; hints.ai_socktype = SOCK_DGRAM;
            if (getaddrinfo(services.stun[i].first.c_str(), nullptr, &hints, &info) == 0 && info) {
                std::lock_guard<std::mutex> hold(shared->lock);
                shared->stun[i].host = reinterpret_cast<sockaddr_in*>(info->ai_addr)->sin_addr.s_addr; shared->stun[i].port = services.stun[i].second;
            }
            if (info) freeaddrinfo(info);
        }
#ifdef _WIN32
        WSACleanup();
#endif
    }).detach();
    std::thread([shared, services, code, hosting] {
        if (!Derive(code, shared->keys)) { shared->failed = true; return; }
        shared->Open(services.mailbox);
        shared->keysReady = true;
        const std::string topic = "/ac" + ToHex(shared->keys.topic.data(), 16);
        std::thread([shared, topic, hosting] {
            while (!shared->stop) {
                std::vector<uint8_t> next;
                { std::unique_lock<std::mutex> hold(shared->lock); shared->wake.wait(hold, [&] { return shared->stop || !shared->outbox.empty(); }); if (shared->stop) return; next = std::move(shared->outbox.front()); shared->outbox.pop_front(); }
                shared->Post(topic + (hosting ? "h" : "g"), next);
            }
        }).detach();
        // The host keeps one open request and hears guests at once. A guest
        // only needs the newest announcement, so it reads what is stored.
        bool first = true;
        while (!shared->stop) {
            shared->Listen(topic + (hosting ? (first ? "g/raw" : "g/raw?since=60s") : "h/raw?poll=1&since=45m")); first = false;
            shared->Rest(hosting ? (shared->failed ? 5000ms : 500ms) : 3000ms);
        }
    }).detach();
}

void Rendezvous::Quiet() {
    if (!host_ || quiet_) return;
    quiet_ = true; targets_.clear(); guesses_.clear(); CloseExtra();
    {
        std::lock_guard<std::mutex> hold(shared_->lock);
        shared_->stop = true;
#ifdef _WIN32
        if (shared_->listening) { WinHttpCloseHandle(shared_->listening); shared_->listening = nullptr; }
#endif
    }
    shared_->wake.notify_all();
}

void Rendezvous::End() {
    if (!host_) return;
    Quiet();
    host_->intercept = nullptr;
    { std::lock_guard<std::mutex> hold(g_registry); g_active.erase(std::remove_if(g_active.begin(), g_active.end(), [this](const auto& p) { return p.second == this; }), g_active.end()); }
    shared_.reset(); host_ = nullptr;
}

bool Rendezvous::Announced() const { return shared_ && shared_->sent; }
bool Rendezvous::MailboxFailed() const { return shared_ && shared_->failed; }

int ENET_CALLBACK Rendezvous::Intercept(ENetHost* host, ENetEvent*) {
    Rendezvous* self = nullptr;
    { std::lock_guard<std::mutex> hold(g_registry); for (const auto& p : g_active) if (p.first == host) self = p.second; }
    return self && self->Receive(host->receivedData, host->receivedDataLength, host->receivedAddress) ? 1 : 0;
}

void Rendezvous::Send(const void* data, size_t size, const ENetAddress& to) {
    ENetBuffer buffer; buffer.data = const_cast<void*>(data); buffer.dataLength = size;
    enet_socket_send(host_->socket, &to, &buffer, 1);
}

void Rendezvous::SendPunch(uint8_t kind, const ENetAddress& to) {
    if (!shared_->keysReady) return;
    uint8_t bytes[21]; std::memcpy(bytes, kPunch, 4); bytes[4] = kind; std::memcpy(bytes + 5, shared_->keys.punch.data(), 16);
    Send(bytes, sizeof(bytes), to);
}

bool Rendezvous::Receive(const uint8_t* data, size_t size, const ENetAddress& from) {
    // STUN binding response from a server we asked.
    if (size >= 20 && data[0] == 1 && data[1] == 1 && std::memcmp(data + 8, transaction_.data(), 12) == 0) {
        for (size_t s = 0; s < stun_.size(); ++s) {
            if (!Same(from, stun_[s])) continue;
            const size_t end = std::min(size, static_cast<size_t>(20 + (data[2] << 8 | data[3])));
            for (size_t at = 20; at + 4 <= end;) {
                const int type = data[at] << 8 | data[at + 1]; const size_t length = data[at + 2] << 8 | data[at + 3];
                if (at + 4 + length > end) break;
                if ((type == 0x0020 || type == 0x0001) && length >= 8 && data[at + 5] == 1) {
                    uint8_t ip[4]; uint16_t port = static_cast<uint16_t>(data[at + 6] << 8 | data[at + 7]); std::memcpy(ip, data + at + 8, 4);
                    if (type == 0x0020) { port ^= kCookie >> 16; for (int i = 0; i < 4; ++i) ip[i] ^= static_cast<uint8_t>(kCookie >> (24 - 8 * i)); }
                    ENetAddress mine{}; std::memcpy(&mine.host, ip, 4); mine.port = port;
                    if (port && !Same(mine, mapped_[s])) { mapped_[s] = mine; dirty_ = true; }
                }
                at += 4 + (length + 3) / 4 * 4;
            }
        }
        return true;
    }
    if (size == 21 && std::memcmp(data, kPunch, 4) == 0) {
        if (!shared_->keysReady || std::memcmp(data + 5, shared_->keys.punch.data(), 16) != 0) return true;
        heard_ = true;
        if (hosting_ && data[4] == 1) guesses_.erase(std::remove_if(guesses_.begin(), guesses_.end(), [&](const Guess& g) { return g.host == from.host; }), guesses_.end());  // that guest found its way
        if (data[4] == 0) { SendPunch(1, from); if (!hosting_ && !quiet_) Aim(from); }
        else if (!hosting_ && !found_ && !foundAddress_.port) { found_ = true; foundAddress_ = from; }
        return true;
    }
    return false;
}

bool Rendezvous::Found(ENetAddress& address) {
    if (!found_) return false;
    found_ = false; address = foundAddress_;
    return true;
}

void Rendezvous::Aim(const ENetAddress& address) {
    if (!address.host || !address.port) return;
    const auto until = Clock::now() + 12s;
    for (Target& t : targets_) if (Same(t.address, address)) { t.until = until; return; }
    if (targets_.size() < kMaxTargets) targets_.push_back({address, until});
}

void Rendezvous::CloseExtra() { for (ENetSocket s : extra_) enet_socket_destroy(s); extra_.clear(); }

void Rendezvous::Scatter(Clock::time_point now) {
    if (hosting_) {
        const double seconds = std::chrono::duration<double>(now - lastGuess_).count(); int budget = std::min(40, static_cast<int>(seconds * kGuessesPerSecond));
        if (budget <= 0) return;
        lastGuess_ = now;
        for (Guess& g : guesses_) for (int k = 0; k < budget && g.sent < kMaxGuesses && now < g.until; ++k, ++g.sent) {
            uint16_t random = 0; Random(&random, sizeof(random)); int port = 1024 + random % 64512;
            // Some operators hand out neighbouring ports: look there first.
            if (g.sent < kNearGuesses) port = g.seen[g.sent % 2] + (g.sent / 4 + 1) * (g.sent / 2 % 2 ? 1 : -1);
            if (port < 1024 || port > 65535) continue;
            ENetAddress to{}; to.host = g.host; to.port = static_cast<uint16_t>(port); SendPunch(0, to);
        }
        return;
    }
    if (found_ || foundAddress_.port || !StrictRouter() || !known_ || !shared_->keysReady) return;
    while (extra_.size() < static_cast<size_t>(kExtraSockets)) {
        const ENetSocket s = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM); if (s == ENET_SOCKET_NULL) break;
        ENetAddress any{}; any.host = ENET_HOST_ANY; any.port = 0;
        if (enet_socket_bind(s, &any) != 0) { enet_socket_destroy(s); break; }
        enet_socket_set_option(s, ENET_SOCKOPT_NONBLOCK, 1); enet_socket_set_option(s, ENET_SOCKOPT_BROADCAST, 1); enet_socket_set_option(s, ENET_SOCKOPT_RCVBUF, ENET_HOST_RECEIVE_BUFFER_SIZE); enet_socket_set_option(s, ENET_SOCKOPT_SNDBUF, ENET_HOST_SEND_BUFFER_SIZE);
        extra_.push_back(s);
    }
    uint8_t knock[21]; std::memcpy(knock, kPunch, 4); knock[4] = 0; std::memcpy(knock + 5, shared_->keys.punch.data(), 16);
    auto send = [&](ENetSocket s, const ENetAddress& to) { ENetBuffer b; b.data = knock; b.dataLength = sizeof(knock); enet_socket_send(s, &to, &b, 1); };
    if (now >= nextExtra_) { nextExtra_ = now + 1s; for (const Target& t : targets_) if (!Inside(t.address.host)) for (ENetSocket s : extra_) send(s, t.address); }
    for (size_t i = 0; i < extra_.size(); ++i) {
        uint8_t data[64]; ENetBuffer b; b.data = data; b.dataLength = sizeof(data); ENetAddress from{};
        if (enet_socket_receive(extra_[i], &from, &b, 1) != 21 || std::memcmp(data, knock, 4) != 0 || std::memcmp(data + 5, knock + 5, 16) != 0) continue;
        std::swap(host_->socket, extra_[i]); heard_ = found_ = true; foundAddress_ = from;
        SendPunch(1, from); CloseExtra();
        return;
    }
}

// Message: role, count, then 6 bytes per address (IPv4 and port, big endian).
void Rendezvous::Publish() {
    std::vector<ENetAddress> all = local_;
    for (const ENetAddress& m : mapped_) if (m.port && std::none_of(all.begin(), all.end(), [&](const ENetAddress& a) { return Same(a, m); })) all.push_back(m);
    std::vector<uint8_t> text{static_cast<uint8_t>(hosting_ ? 'H' : 'G'), static_cast<uint8_t>(all.size())};
    for (const ENetAddress& a : all) { uint8_t b[6]; std::memcpy(b, &a.host, 4); b[4] = static_cast<uint8_t>(a.port >> 8); b[5] = static_cast<uint8_t>(a.port); text.insert(text.end(), b, b + 6); }
    { std::lock_guard<std::mutex> hold(shared_->lock); shared_->outbox.clear(); shared_->outbox.push_back(std::move(text)); }
    shared_->wake.notify_all(); ++published_; dirty_ = false;
}

void Rendezvous::Poll() {
    if (!host_ || quiet_) return;
    const auto now = Clock::now();
    std::deque<std::vector<uint8_t>> inbox;
    { std::lock_guard<std::mutex> hold(shared_->lock); stun_ = shared_->stun; inbox.swap(shared_->inbox); }
    if (now >= nextStun_) {
        uint8_t ask[20] = {0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42}; std::memcpy(ask + 8, transaction_.data(), 12);
        for (const ENetAddress& s : stun_) if (s.port) Send(ask, sizeof(ask), s);
        // Quick at first; then just enough for the router to keep the port open.
        nextStun_ = now + ((mapped_[0].port && mapped_[1].port) || now - begun_ > 10s ? 15000ms : 300ms);
    }
    const bool settled = mapped_[0].port && mapped_[1].port;
    if (published_ == 0 ? (settled || now >= nextPublish_) : ((dirty_ && now >= nextPublish_ - (hosting_ ? 598s : 4s)) || now >= nextPublish_)) {
        if (hosting_ || published_ < 5) Publish();
        nextPublish_ = now + (hosting_ ? 600s : 6s);
    }
    // Only the newest announcement of a host matters; every guest does.
    if (!hosting_ && inbox.size() > 1) inbox.erase(inbox.begin(), inbox.end() - 1);
    for (const auto& text : inbox) {
        if (text.size() < 2 || text[0] != (hosting_ ? 'G' : 'H') || text.size() != 2 + text[1] * size_t{6} || text[1] > 6) continue;
        known_ = true; std::vector<ENetAddress> all;
        for (size_t i = 0; i < text[1]; ++i) { ENetAddress a{}; std::memcpy(&a.host, &text[2 + i * 6], 4); a.port = static_cast<uint16_t>(text[6 + i * 6] << 8 | text[7 + i * 6]); Aim(a); all.push_back(a); }
        // Two ports on one public address: the guest is behind a strict router.
        if (hosting_ && guesses_.size() < 8) for (size_t i = 0; i < all.size(); ++i) for (size_t k = i + 1; k < all.size(); ++k)
            if (all[i].host == all[k].host && all[i].port != all[k].port && all[i].port && all[k].port && !Inside(all[i].host) && std::none_of(guesses_.begin(), guesses_.end(), [&](const Guess& g) { return g.host == all[i].host; }))
                guesses_.push_back({all[i].host, {all[i].port, all[k].port}, 0, now + 25s});
    }
    guesses_.erase(std::remove_if(guesses_.begin(), guesses_.end(), [&](const Guess& g) { return g.until < now; }), guesses_.end());
    Scatter(now);
    if (!host_ || quiet_) return;
    if (now >= nextPunch_) {
        nextPunch_ = now + 200ms;
        targets_.erase(std::remove_if(targets_.begin(), targets_.end(), [&](const Target& t) { return t.until < now; }), targets_.end());
        for (const Target& t : targets_) SendPunch(0, t.address);
    }
}

}  // namespace ac::net
