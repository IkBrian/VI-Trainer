// VI Trainer: VODKA loads this DLL from its mods folder. The menu runs on its own thread (Insert to show/hide);
// it waits for the game to finish loading, then hooks the script update and runs the menu's actions there.
#include <Windows.h>

#include "ui.hpp"

namespace {
HMODULE g_module{};

DWORD WINAPI trainer_thread(void*) {
    ui::run(g_module);
    FreeLibraryAndExitThread(g_module, 0);
}
}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        if (const HANDLE t = CreateThread(nullptr, 0, trainer_thread, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
