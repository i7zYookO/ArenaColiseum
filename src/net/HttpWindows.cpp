// A page of the web on Windows, with the same function as the phones.
#ifdef _WIN32
#include "net/Http.h"
#include <windows.h>
#include <winhttp.h>
#include <cstdlib>
namespace ac::net {
int HttpRequest(const std::string& url, const std::string* body, int silence, const std::function<bool(const char*, size_t)>& data) {
    const bool secure = url.rfind("https://", 0) == 0; if (!secure && url.rfind("http://", 0) != 0) return 0;
    std::string host = url.substr(secure ? 8 : 7), path = "/"; INTERNET_PORT port = secure ? 443 : 80;
    if (const size_t slash = host.find('/'); slash != std::string::npos) { path = host.substr(slash); host = host.substr(0, slash); }
    if (const size_t colon = host.find(':'); colon != std::string::npos) { port = static_cast<INTERNET_PORT>(std::atoi(host.c_str() + colon + 1)); host = host.substr(0, colon); }
    int status = 0;
    if (HINTERNET session = WinHttpOpen(L"ArenaColiseum", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)) {
        WinHttpSetTimeouts(session, 8000, 8000, 8000, silence * 1000);
        if (HINTERNET connection = WinHttpConnect(session, std::wstring(host.begin(), host.end()).c_str(), port, 0)) {
            if (HINTERNET request = WinHttpOpenRequest(connection, body ? L"POST" : L"GET", std::wstring(path.begin(), path.end()).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0)) {
                const DWORD size = body ? static_cast<DWORD>(body->size()) : 0;
                if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, body ? const_cast<char*>(body->data()) : nullptr, size, size, 0) && WinHttpReceiveResponse(request, nullptr)) {
                    DWORD code = 0, room = sizeof(code); WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &room, WINHTTP_NO_HEADER_INDEX); status = static_cast<int>(code);
                    char buffer[8192]; DWORD count = 0;
                    while (status == 200) { if (!WinHttpReadData(request, buffer, sizeof(buffer), &count)) { status = 0; break; } if (!count || !data(buffer, count)) break; }
                }
                WinHttpCloseHandle(request);
            }
            WinHttpCloseHandle(connection);
        }
        WinHttpCloseHandle(session);
    }
    return status;
}
}  // namespace ac::net
#endif
