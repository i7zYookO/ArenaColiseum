#pragma once
// HTTPS with the library of the phone (HttpAndroid.cpp), for the mailbox of the room codes.
// (Windows uses WinHTTP inside Rendezvous.cpp.)
#include <cstddef>
#include <functional>
#include <string>
namespace ac::net {
// Blocks until the answer ends. GET, or POST when there is a body. `data` gets
// every piece as it arrives and returns false to stop listening.
// `silence`: longest wait in seconds without receiving anything.
// Returns the HTTP status, or 0 when there was no answer.
int HttpRequest(const std::string& url, const std::string* body, int silence, const std::function<bool(const char*, size_t)>& data);
}
