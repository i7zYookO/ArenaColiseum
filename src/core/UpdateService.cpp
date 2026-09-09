#include "core/UpdateService.h"
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#endif
namespace ac {
#ifdef ARENA_ADMIN
AuthorJob::~AuthorJob() {
#ifdef _WIN32
    if(process_) CloseHandle(process_);
#endif
}
bool AuthorJob::Start(bool publish) {
#ifdef _WIN32
    if(process_) return false;
    auto root=std::filesystem::path(ARENA_SOURCE_DIR);
    std::wstring args=L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \""+(root/L"tools/Publicar.ps1").wstring()+L"\"";
    if(publish) args+=L" -Publish";
    wchar_t system[32768]{}; GetSystemDirectoryW(system,32768);
    auto shell=std::filesystem::path(system)/L"WindowsPowerShell/v1.0/powershell.exe";
    STARTUPINFOW startup{}; startup.cb=sizeof(startup); PROCESS_INFORMATION info{};
    if(!CreateProcessW(shell.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&startup,&info)) { state=3; return false; }
    CloseHandle(info.hThread); process_=info.hProcess; state=1; return true;
#else
    state=3; return false;
#endif
}
void AuthorJob::Poll() {
#ifdef _WIN32
    if(!process_ || WaitForSingleObject(process_,0)==WAIT_TIMEOUT) return;
    DWORD code=1; GetExitCodeProcess(process_,&code); CloseHandle(process_); process_=nullptr; state=code==0?2:3;
#endif
}
#endif
UpdateService::~UpdateService() {
#ifdef _WIN32
    if (process_) CloseHandle(process_);
#endif
    std::error_code ec; if (!statusFile_.empty()) std::filesystem::remove(statusFile_,ec);
}
bool UpdateService::Start(bool check) {
#ifdef _WIN32
    wchar_t executable[32768]{}; GetModuleFileNameW(nullptr,executable,32768);
    auto root=std::filesystem::path(executable).parent_path();
    if (!std::filesystem::exists(root/L"Actualizar.ps1")) root=std::filesystem::current_path();
    if (!std::filesystem::exists(root/L"Actualizar.ps1")) { detail="Falta Actualizar.ps1"; return false; }
    std::wstring args=L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \""+(root/L"Actualizar.ps1").wstring()+L"\"";
    if (check) {
        statusFile_=std::filesystem::temp_directory_path()/(L"ArenaUpdate-"+std::to_wstring(GetCurrentProcessId())+L".txt");
        std::error_code ec; std::filesystem::remove(statusFile_,ec);
        args+=L" -CheckOnly -StatusFile \""+statusFile_.wstring()+L"\"";
    } else args+=L" -Launch -WaitForPid "+std::to_wstring(GetCurrentProcessId());
    wchar_t system[32768]{}; GetSystemDirectoryW(system,32768);
    auto powershell=std::filesystem::path(system)/L"WindowsPowerShell/v1.0/powershell.exe";
    STARTUPINFOW startup{}; startup.cb=sizeof(startup); PROCESS_INFORMATION info{};
    if (!CreateProcessW(powershell.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&startup,&info)) {
        detail="No se pudo abrir el actualizador"; return false;
    }
    CloseHandle(info.hThread);
    if (check) process_=info.hProcess; else CloseHandle(info.hProcess);
    return true;
#else
    detail="Actualizador disponible en Windows"; return false;
#endif
}
void UpdateService::Check() {
    if (process_) return;
    age_=0; state=Start(true)?State::Checking:State::Error;
}
bool UpdateService::LaunchUpdater() { return Start(false); }
void UpdateService::Poll(float dt) {
#ifdef _WIN32
    if (!process_) return;
    age_+=dt;
    DWORD result=WaitForSingleObject(process_,0);
    if (result==WAIT_TIMEOUT && age_<35) return;
    if (result==WAIT_TIMEOUT) TerminateProcess(process_,1); // only our read-only check process
    CloseHandle(process_); process_=nullptr;
    std::ifstream input(statusFile_); std::string label; std::getline(input,label); std::getline(input,detail);
    state=label=="current"?State::Current:label=="outdated"?State::Outdated:label=="ahead"?State::Ahead:State::Error;
    if (detail.empty()) detail="No se pudo comprobar GitHub";
#endif
}
}
