#include "net/NetRuntime.h"

#include "enet/enet.h"
#include <mutex>

namespace ac::net::detail {
namespace {

std::mutex g_runtimeMutex;
unsigned int g_runtimeUsers = 0;

}  // namespace

bool AcquireENet() {
    std::lock_guard<std::mutex> lock(g_runtimeMutex);
    if (g_runtimeUsers == 0 && enet_initialize() != 0) return false;
    ++g_runtimeUsers;
    return true;
}

void ReleaseENet() {
    std::lock_guard<std::mutex> lock(g_runtimeMutex);
    if (g_runtimeUsers == 0) return;
    --g_runtimeUsers;
    if (g_runtimeUsers == 0) enet_deinitialize();
}

}  // namespace ac::net::detail
