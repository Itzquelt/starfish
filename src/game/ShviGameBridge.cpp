#include "game/ShviGameBridge.hpp"

#include <string>
#include <system_error>

#if defined(_WIN32)
#include <windows.h>
// winuser.h defines SetProp -> SetPropW/SetPropA under Windows, colliding with
// IGameBridge::SetProp. Undefine it here so the method signature stays intact.
#ifdef SetProp
#undef SetProp
#endif
#endif

#if STARFISH_USE_SHVI
// TODO: Include your verified ScriptHook VI SDK header(s) here once SHVI_SDK is configured.
// Do NOT commit third-party SDK dumps or unverified native hash tables.
// Example placeholder:
// #include <shvi/main.h>
// #include <shvi/natives.h>
#endif

namespace starfish {

ShviGameBridge::ShviGameBridge(const std::filesystem::path& logFilePath) {
    if (!logFilePath.empty()) {
        std::error_code ec;
        if (logFilePath.has_parent_path()) {
            std::filesystem::create_directories(logFilePath.parent_path(), ec);
        }
        logFile_.open(logFilePath, std::ios::app);
    }
    LogMessage(LogLevel::Info, "ShviGameBridge created (skeleton — native bindings pending).");
}

std::string_view ShviGameBridge::BackendName() const noexcept {
    return "ShviGameBridge (SHVI Skeleton)";
}

bool ShviGameBridge::SwapPlayerModel(std::string_view modelName) {
    // TODO: Wire verified SHVI natives from mods\shvi\natives\*.json:
    //   1. Compute/lookup model hash for `modelName`.
    //   2. Check model validity in CD image (verify exact native name in natives\*.json).
    //   3. Request model and poll loaded state with a safe timeout/yield.
    //   4. Apply model to the local story-mode player ID.
    //   5. Release model reference when no longer needed.
    LogMessage(
        LogLevel::Warn,
        "TODO(SHVI): SwapPlayerModel not wired yet for model='" + std::string(modelName)
            + "'. Check mods\\shvi\\natives\\*.json."
    );
    return false;
}

bool ShviGameBridge::SetComponentVariation(int componentId, int drawableId, int textureId) {
    // TODO: Wire verified SHVI native from mods\shvi\natives\*.json for setting a ped
    // component variation on the current player ped (confirm palette parameter default).
    LogMessage(
        LogLevel::Warn,
        "TODO(SHVI): SetComponentVariation not wired yet (componentId="
            + std::to_string(componentId) + ", drawableId=" + std::to_string(drawableId)
            + ", textureId=" + std::to_string(textureId)
            + "). Check mods\\shvi\\natives\\*.json."
    );
    return false;
}

bool ShviGameBridge::ClearComponent(int componentId) {
    // TODO: Wire verified SHVI native(s) from mods\shvi\natives\*.json to restore
    // the player ped's default/empty component for `componentId`.
    LogMessage(
        LogLevel::Warn,
        "TODO(SHVI): ClearComponent not wired yet (componentId="
            + std::to_string(componentId) + "). Check mods\\shvi\\natives\\*.json."
    );
    return false;
}

bool ShviGameBridge::SetProp(int propIndex, int drawableId, int textureId) {
    // TODO: Wire verified SHVI native from mods\shvi\natives\*.json for attaching a ped
    // prop on the current player ped (confirm attach boolean parameter).
    LogMessage(
        LogLevel::Warn,
        "TODO(SHVI): SetProp not wired yet (propIndex=" + std::to_string(propIndex)
            + ", drawableId=" + std::to_string(drawableId)
            + ", textureId=" + std::to_string(textureId)
            + "). Check mods\\shvi\\natives\\*.json."
    );
    return false;
}

bool ShviGameBridge::ClearProp(int propIndex) {
    // TODO: Wire verified SHVI native from mods\shvi\natives\*.json for clearing
    // `propIndex` on the current player ped.
    LogMessage(
        LogLevel::Warn,
        "TODO(SHVI): ClearProp not wired yet (propIndex="
            + std::to_string(propIndex) + "). Check mods\\shvi\\natives\\*.json."
    );
    return false;
}

void ShviGameBridge::LogMessage(LogLevel level, std::string_view message) {
    // TODO: Optionally forward logs to the ScriptHook VI logger / VODKA console API
    // once verified in your local SHVI_SDK headers.
    const std::string line = "[SHVI] [" + std::string(LogLevelToString(level)) + "] "
        + std::string(message) + "\n";

    std::lock_guard<std::mutex> lock(mutex_);
#if defined(_WIN32)
    OutputDebugStringA(line.c_str());
#endif
    if (logFile_.is_open()) {
        logFile_ << line;
        logFile_.flush();
    }
}

} // namespace starfish
