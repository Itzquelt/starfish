#pragma once

#include "game/IGameBridge.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace starfish {

// Mock bridge used when STARFISH_USE_SHVI=OFF (and for UI/logic testing without the host game).
// Logs all actions to stdout and optionally to a file.
class StubGameBridge final : public IGameBridge {
public:
    explicit StubGameBridge(
        const std::filesystem::path& logFilePath = "starfish.log",
        bool echoToStdout = true
    );
    ~StubGameBridge() override = default;

    [[nodiscard]] std::string_view BackendName() const noexcept override;

    bool SwapPlayerModel(std::string_view modelName) override;
    bool SetComponentVariation(int componentId, int drawableId, int textureId) override;
    bool ClearComponent(int componentId) override;
    bool SetProp(int propIndex, int drawableId, int textureId) override;
    bool ClearProp(int propIndex) override;
    void LogMessage(LogLevel level, std::string_view message) override;

    [[nodiscard]] std::uint64_t ActionCount() const noexcept;
    [[nodiscard]] std::string LastAction() const;

private:
    void RecordAction(std::string_view action);
    void WriteLogLine(LogLevel level, std::string_view message);

    mutable std::mutex mutex_;
    std::ofstream logFile_;
    bool echoToStdout_ = true;
    std::uint64_t actionCount_ = 0;
    std::string lastAction_;
};

} // namespace starfish
