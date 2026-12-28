#include "core/SuitController.hpp"
#include "game/IGameBridge.hpp"
#include "ui/MenuOverlay.hpp"

#if STARFISH_USE_SHVI
#include "game/ShviGameBridge.hpp"
#else
#include "game/StubGameBridge.hpp"
#endif

#if defined(_WIN32)
#include <windows.h>
#endif

#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <thread>

namespace {

std::atomic<bool> g_running{false};

#if defined(_WIN32)
HMODULE g_selfModule = nullptr;
HANDLE g_workerHandle = nullptr;

std::filesystem::path GetModuleDirectory() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(g_selfModule, buffer, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return std::filesystem::current_path();
    }
    return std::filesystem::path(buffer).parent_path();
}

std::filesystem::path ResolveConfigPath() {
    const auto moduleDir = GetModuleDirectory();
    const auto besidePlugin = moduleDir / "config" / "fursuits.json";
    if (std::filesystem::exists(besidePlugin)) {
        return besidePlugin;
    }
    return std::filesystem::path("config") / "fursuits.json";
}

DWORD WINAPI PluginWorkerThread(LPVOID /*lpParam*/) {
    const auto moduleDir = GetModuleDirectory();
    const auto logPath = moduleDir / "starfish.log";
    const auto configPath = ResolveConfigPath();

#if STARFISH_USE_SHVI
    std::unique_ptr<starfish::IGameBridge> bridge =
        std::make_unique<starfish::ShviGameBridge>(logPath);
#else
    std::unique_ptr<starfish::IGameBridge> bridge =
        std::make_unique<starfish::StubGameBridge>(logPath, false);
#endif

    starfish::SuitController controller(*bridge);
    controller.LoadRegistry(configPath);

    starfish::MenuOverlay overlay(controller);
    overlay.Initialize();

    bridge->LogMessage(
        starfish::LogLevel::Info,
        "Starfish v" STARFISH_VERSION " loaded. Press F12 to toggle overlay."
    );

    bool prevF12Down = false;
    while (g_running.load(std::memory_order_relaxed)) {
        const bool f12Down = (GetAsyncKeyState(VK_F12) & 0x8000) != 0;
        if (f12Down && !prevF12Down) {
            overlay.Toggle();
            bridge->LogMessage(
                starfish::LogLevel::Info,
                overlay.IsVisible() ? "F12 pressed: overlay OPEN" : "F12 pressed: overlay CLOSED"
            );
        }
        prevF12Down = f12Down;

        // TODO(SHVI/Renderer): Call overlay.Render() inside the verified graphics Present
        // hook (after ImGui::NewFrame() and before ImGui::Render()), NOT from this thread.
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    overlay.Shutdown();
    bridge->LogMessage(starfish::LogLevel::Info, "Starfish shutting down.");
    return 0;
}

#endif // _WIN32

} // namespace

#if defined(_WIN32)
BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    switch (ul_reason_for_call) {
        case DLL_PROCESS_ATTACH:
            DisableThreadLibraryCalls(hModule);
            g_selfModule = hModule;
            g_running.store(true, std::memory_order_relaxed);
            g_workerHandle = CreateThread(nullptr, 0, PluginWorkerThread, nullptr, 0, nullptr);
            break;

        case DLL_PROCESS_DETACH:
            g_running.store(false, std::memory_order_relaxed);
            if (g_workerHandle != nullptr) {
                // Only wait for clean thread exit on dynamic FreeLibrary (lpReserved == nullptr).
                // Waiting during process termination can deadlock under Windows loader lock.
                if (lpReserved == nullptr) {
                    WaitForSingleObject(g_workerHandle, 2000);
                }
                CloseHandle(g_workerHandle);
                g_workerHandle = nullptr;
            }
            break;

        default:
            break;
    }
    return TRUE;
}
#endif
