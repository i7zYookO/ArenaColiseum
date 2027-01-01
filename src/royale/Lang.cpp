#include "royale/Lang.h"
#include "raylib.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>
#include <unordered_map>
#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned short __stdcall GetUserDefaultUILanguage(void);
#elif defined(__ANDROID__)
#include <sys/system_properties.h>
#endif
namespace ac::royale {
bool watchTexts = false;
namespace {
struct Pattern { std::vector<std::string> parts; std::string kinds, to; size_t letters{0}; };  // parts around each hole; kinds: d, f or s
std::unordered_map<std::string, std::string> exact, fresh, old;
std::vector<Pattern> patterns;
std::vector<std::string> missing, tight;
int current = 0, verbatim = 0;
std::vector<Letter> letters; std::vector<int> codes; std::vector<unsigned short> rows; std::unordered_map<int, int> where;

// "%d de %s" becomes the pieces around each hole; %% is a percent sign.
Pattern Split(const std::string& from, const std::string& to) {
    Pattern p; std::string piece; p.to = to;
    for (size_t i = 0; i < from.size(); ++i) {
        if (from[i] != '%' || i + 1 >= from.size()) { piece += from[i]; continue; }
        if (from[i + 1] == '%') { piece += '%'; ++i; continue; }
        size_t k = i + 1; while (k < from.size() && (std::isdigit(static_cast<unsigned char>(from[k])) || from[k] == '.')) ++k;
        if (k >= from.size() || (from[k] != 'd' && from[k] != 's' && from[k] != 'f')) { piece += '%'; continue; }
        p.parts.push_back(piece); p.kinds += from[k]; piece.clear(); i = k;
    }
    p.parts.push_back(piece); for (const auto& s : p.parts) p.letters += s.size();
    return p;
}
bool Match(const Pattern& p, const char* text, std::vector<std::string>& holes) {
    const size_t n = std::strlen(text); size_t at = p.parts[0].size();
    if (n < p.letters + p.kinds.size() || std::memcmp(text, p.parts[0].data(), at) != 0) return false;
    holes.clear();
    for (size_t k = 0; k < p.kinds.size(); ++k) {
        const std::string& next = p.parts[k + 1]; const bool last = k + 1 == p.kinds.size(); size_t end = at;
        if (p.kinds[k] == 's') {
            if (last) { if (n < at + next.size() + 1) return false; end = n - next.size(); }
            else if (next.empty()) return false;
            else { const char* f = std::strstr(text + at + 1, next.c_str()); if (at >= n || !f) return false; end = static_cast<size_t>(f - text); }
        } else {
            if (text[end] == '-' || text[end] == '+') ++end;
            const size_t first = end; while (std::isdigit(static_cast<unsigned char>(text[end])) || (p.kinds[k] == 'f' && text[end] == '.')) ++end;
            if (end == first) return false;
        }
        if (std::strncmp(text + end, next.c_str(), next.size()) != 0 || (last && end + next.size() != n)) return false;
        holes.emplace_back(text + at, end - at); at = end + next.size();
    }
    return true;
}
bool Words(const char* s) { int run = 0; for (; *s; ++s) { const auto c = static_cast<unsigned char>(*s); run = std::isalpha(c) || c >= 0x80 ? run + 1 : 0; if (run >= 2 && c < 0x80) return true; } return false; }
std::string Translate(const char* text, int depth = 0) {
    if (depth && text[0] == '\x02') return text + 1;
    if (const auto it = exact.find(text); it != exact.end()) return it->second;
    // Spaces around it stay where they are.
    const size_t n = std::strlen(text); size_t a = 0, b = n; while (a < b && text[a] == ' ') ++a; while (b > a && text[b - 1] == ' ') --b;
    if ((a || b < n) && b > a) return std::string(a, ' ') + Translate(std::string(text + a, b - a).c_str(), depth) + std::string(n - b, ' ');
    if (depth < 4) {
        std::vector<std::string> holes;
        for (const Pattern& p : patterns) {
            if (!Match(p, text, holes)) continue;
            std::string out; size_t turn = 0;
            for (size_t i = 0; i < p.to.size(); ++i) {
                if (p.to[i] == '{' && i + 2 < p.to.size() && p.to[i + 2] == '}') { const size_t k = static_cast<size_t>(p.to[i + 1] - '1'); if (k < holes.size()) out += p.kinds[k] == 's' ? Translate(holes[k].c_str(), depth + 1) : holes[k]; i += 2; continue; }
                if (p.to[i] != '%' || i + 1 >= p.to.size()) { out += p.to[i]; continue; }
                if (p.to[i + 1] == '%') { out += '%'; ++i; continue; }
                size_t k = i + 1; while (k < p.to.size() && (std::isdigit(static_cast<unsigned char>(p.to[k])) || p.to[k] == '.')) ++k;
                if (turn < holes.size()) { out += p.kinds[turn] == 's' ? Translate(holes[turn].c_str(), depth + 1) : holes[turn]; ++turn; } i = k;
            }
            return out;
        }
    }
    if (watchTexts && text[0] != '\x02' && Words(text) && missing.size() < 3000 && std::find(missing.begin(), missing.end(), text) == missing.end()) missing.push_back(text);
    return text;
}
void LoadLetters(const char* file) {
    letters.clear(); codes.clear(); rows.clear(); where.clear();
    char* text = LoadFileText(file); if (!text) return;
    // Each line: code, width, height, top, advance and the rows, in hexadecimal.
    std::vector<size_t> starts; const char* s = text;
    while (*s) {
        char* e = nullptr; const long code = std::strtol(s, &e, 16); if (e == s) break;
        Letter l{}; s = e; l.width = static_cast<int>(std::strtol(s, &e, 10)); s = e; l.height = static_cast<int>(std::strtol(s, &e, 10)); s = e; l.top = static_cast<int>(std::strtol(s, &e, 10)); s = e; l.advance = static_cast<int>(std::strtol(s, &e, 10)); s = e;
        starts.push_back(rows.size()); for (int k = 0; k < l.height; ++k) { rows.push_back(static_cast<unsigned short>(std::strtol(s, &e, 16))); s = e; }
        where[static_cast<int>(code)] = static_cast<int>(letters.size()); letters.push_back(l); codes.push_back(static_cast<int>(code));
        while (*s == '\r' || *s == '\n' || *s == ' ') ++s;
    }
    for (size_t i = 0; i < letters.size(); ++i) letters[i].rows = rows.data() + starts[i];
    UnloadFileText(text);
}
}  // namespace
const char* LanguageName(int language) { constexpr const char* names[kLanguages] = {"Español", "English", "Français", "Deutsch", "Chinese", "Japanese"}; return names[std::clamp(language, 0, kLanguages - 1)]; }
int SystemLanguage() {
#ifdef _WIN32
    switch (GetUserDefaultUILanguage() & 0x3ff) { case 0x0a: return 0; case 0x0c: return 2; case 0x07: return 3; case 0x04: return 4; case 0x11: return 5; default: return 1; }
#else
    char code[96]{};
#ifdef __ANDROID__
    if (__system_property_get("persist.sys.locale", code) <= 0) __system_property_get("ro.product.locale", code);
#else
    if (const char* v = std::getenv("LANG")) std::strncpy(code, v, sizeof(code) - 1);
#endif
    constexpr const char* known[kLanguages] = {"es", "en", "fr", "de", "zh", "ja"}; for (int i = 0; i < kLanguages; ++i) if (!std::strncmp(code, known[i], 2)) return i;
    return code[0] ? 1 : 0;
#endif
}
int CurrentLanguage() { return current; }
void SetLanguage(int language) {
    language = std::clamp(language, 0, kLanguages - 1); if (language == current) return;
    current = language; exact.clear(); fresh.clear(); old.clear(); patterns.clear(); letters.clear(); codes.clear(); where.clear();
    if (!language) return;
    char* text = LoadFileText("media/idiomas/textos.txt"); if (!text) { current = 0; return; }
    for (char* line = text; *line;) {
        char* end = std::strchr(line, '\n'); if (end) *end = 0; if (const size_t n = std::strlen(line); n && line[n - 1] == '\r') line[n - 1] = 0;
        std::string from, to; int column = 0;
        for (char* cell = line; cell;) { char* tab = std::strchr(cell, '\t'); if (tab) *tab = 0; if (column == 0) from = cell; if (column == language) to = cell; ++column; cell = tab ? tab + 1 : nullptr; }
        if (!from.empty() && from[0] != '#' && !to.empty()) {
            if (from.find('%') == std::string::npos) exact[from] = to;
            else { Pattern p = Split(from, to); if (p.kinds.empty()) exact[p.parts[0]] = to; else patterns.push_back(std::move(p)); }
        }
        if (!end) break; line = end + 1;
    }
    UnloadFileText(text);
    std::stable_sort(patterns.begin(), patterns.end(), [](const Pattern& a, const Pattern& b) { return a.letters > b.letters; });  // the most precise first
    if (AsianLetters()) LoadLetters(language == static_cast<int>(Language::Chinese) ? "media/idiomas/letras-zh.txt" : "media/idiomas/letras-ja.txt");
}
const char* Tr(const char* spanish) {
    if (!spanish || !*spanish) return spanish;
    const bool plain = !current || verbatim; if (plain && !std::strchr(spanish, '\x02')) return spanish;
    if (const auto it = fresh.find(spanish); it != fresh.end()) return it->second.c_str();
    if (fresh.size() > 3000) { old.swap(fresh); fresh.clear(); }
    std::string out; if (const auto it = old.find(spanish); it != old.end()) out = it->second; else out = plain ? std::string(spanish) : Translate(spanish);
    out.erase(std::remove(out.begin(), out.end(), '\x02'), out.end());
    return fresh.emplace(spanish, std::move(out)).first->second.c_str();
}
Verbatim::Verbatim() { ++verbatim; }
Verbatim::~Verbatim() { --verbatim; }
bool AsianLetters() { return current >= static_cast<int>(Language::Chinese); }
const Letter* FindLetter(int code) { const auto it = where.find(code); return it == where.end() ? nullptr : &letters[static_cast<size_t>(it->second)]; }
int LetterCount() { return static_cast<int>(letters.size()); }
const Letter& LetterAt(int index, int& code) { code = codes[static_cast<size_t>(index)]; return letters[static_cast<size_t>(index)]; }
std::vector<std::string>& MissingTexts() { return missing; }
std::vector<std::string>& TightTexts() { return tight; }
}  // namespace ac::royale
