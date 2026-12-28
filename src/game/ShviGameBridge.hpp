#pragma once

#include "game/IGameBridge.hpp"

#include <filesystem>
#include <fstream>
#include <mutex>

namespace starfish {

// ScriptHook VI (shvi) native adapter skeleton for VODKA 0.9.1 (offline story mode).
// All concrete native calls are intentionally left unimplemented until verified
// against the user's local mods\shvi\natives\*.json files.
class ShviGameBridge final : public IGameBridge {
public:
    explicit ShviGameBridge(const std::filesystem::path& logFilePath = "starfish.log");
    ~ShviGameBridge() override = default;

    [[nodiscard]] std::string_view BackendName() const noexcept override;

    bool SwapPlayerModel(std::string_view modelName) override;
    bool SetComponentVariation(int componentId, int drawableId, int textureId) override;
    bool ClearComponent(int componentId) override;
    bool SetProp(int propIndex, int drawableId, int textureId) override;
    bool ClearProp(int propIndex) override;
    void LogMessage(LogLevel level, std::string_view message) override;

private:
    std::mutex mutex_;
    std::ofstream logFile_;
};

} // namespace starfish
