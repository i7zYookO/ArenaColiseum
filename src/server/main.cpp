// ArenaServidor: the public server of Arena Coliseum.
#include "server/Server.h"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
namespace {
volatile std::sig_atomic_t stop = 0;
void Print(const std::string& text) {
    char when[32]{}; const std::time_t now = std::time(nullptr); std::strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", std::gmtime(&now));
    std::printf("%s %s\n", when, text.c_str()); std::fflush(stdout);
}
}
int main(int argc, char** argv) {
    ac::server::Settings s; double seconds = 0;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string key = argv[i]; const double v = std::atof(argv[i + 1]);
        if (key == "--puerto" && v >= 0 && v < 65536) s.port = static_cast<uint16_t>(v);
        else if (key == "--personas" && v >= 1 && v <= 2000) s.people = static_cast<int>(v);
        else if (key == "--salas" && v >= 1 && v <= 500) s.rooms = static_cast<int>(v);
        else if (key == "--por-red" && v >= 1 && v <= 2000) s.perAddress = static_cast<int>(v);
        else if (key == "--espera" && v >= 0 && v <= 200) s.gather = static_cast<float>(v);
        else if (key == "--segundos" && v > 0) seconds = v;
        else { std::printf("Uso: ArenaServidor [--puerto 7777] [--personas 128] [--salas 16] [--por-red 4] [--espera 15] [--segundos N]\n"); return 2; }
    }
    std::signal(SIGINT, [](int) { stop = 1; }); std::signal(SIGTERM, [](int) { stop = 1; });
    ac::server::Server server(s); server.log = Print;
    if (!server.Start()) { Print("ERROR: " + server.error()); return 1; }
    Print("Arena Coliseum " ARENA_VERSION_STRING ", protocolo " + std::to_string(ac::net::PROTOCOL_VERSION) + ", puerto UDP " + std::to_string(server.port()));
    using Clock = std::chrono::steady_clock; const auto begun = Clock::now(); auto told = begun;
    while (!stop) {
        // With nobody inside there is no hurry.
        server.Tick(server.People() ? 2 : 50);
        const auto now = Clock::now(); const double since = std::chrono::duration<double>(now - told).count();
        if (since >= 60) {
            told = now; const auto l = server.TakeLoad();
            if (server.People()) { char line[200]; std::snprintf(line, sizeof(line), "personas %d, salas %d, partidas %d, trabajo %.1f%%, pausa mayor %.0f ms, sale %.0f KB/s, entra %.0f KB/s", server.People(), server.Rooms(), server.Matches(), 100 * l.busy / since, l.worst * 1000, l.sent / since / 1024, l.received / since / 1024); Print(line); }
        }
        if (seconds > 0 && std::chrono::duration<double>(now - begun).count() > seconds) break;
    }
    server.Stop(); Print("cerrado"); return 0;
}
