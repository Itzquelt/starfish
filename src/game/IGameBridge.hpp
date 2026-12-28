#pragma once

#include <string_view>

namespace starfish {

enum class LogLevel {
    Debug,
    Info,
    Warn,
    Error
};

inline constexpr std::string_view LogLevelToString(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}

// Abstract adapter isolating all ScriptHook VI (shvi) / game-engine calls.
// Zero platform or SDK headers belong in this file.
class IGameBridge {
public:
    virtual ~IGameBridge() = default;

    [[nodiscard]] virtual std::string_view BackendName() const noexcept = 0;

    virtual bool SwapPlayerModel(std::string_view modelName) = 0;
    virtual bool SetComponentVariation(int componentId, int drawableId, int textureId) = 0;
    virtual bool ClearComponent(int componentId) = 0;
    virtual bool SetProp(int propIndex, int drawableId, int textureId) = 0;
    virtual bool ClearProp(int propIndex) = 0;
    virtual void LogMessage(LogLevel level, std::string_view message) = 0;
};

} // namespace starfish
