#include "game/StubGameBridge.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <system_error>

namespace starfish {

namespace {

std::string CurrentTimestamp() {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const std::time_t t = system_clock::to_time_t(now);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

} // namespace

StubGameBridge::StubGameBridge(
    const std::filesystem::path& logFilePath,
    bool echoToStdout
)
    : echoToStdout_(echoToStdout) {
    if (!logFilePath.empty()) {
        std::error_code ec;
        if (logFilePath.has_parent_path()) {
            std::filesystem::create_directories(logFilePath.parent_path(), ec);
        }
        logFile_.open(logFilePath, std::ios::app);
    }
    WriteLogLine(LogLevel::Info, "StubGameBridge initialized (mock backend, no game calls).");
}

std::string_view StubGameBridge::BackendName() const noexcept {
    return "StubGameBridge (Mock)";
}

bool StubGameBridge::SwapPlayerModel(std::string_view modelName) {
    std::ostringstream oss;
    oss << "SwapPlayerModel(modelName=\"" << modelName << "\")";
    RecordAction(oss.str());
    return true;
}

bool StubGameBridge::SetComponentVariation(int componentId, int drawableId, int textureId) {
    std::ostringstream oss;
    oss << "SetComponentVariation(componentId=" << componentId
        << ", drawableId=" << drawableId
        << ", textureId=" << textureId << ")";
    RecordAction(oss.str());
    return true;
}

bool StubGameBridge::ClearComponent(int componentId) {
    std::ostringstream oss;
    oss << "ClearComponent(componentId=" << componentId << ")";
    RecordAction(oss.str());
    return true;
}

bool StubGameBridge::SetProp(int propIndex, int drawableId, int textureId) {
    std::ostringstream oss;
    oss << "SetProp(propIndex=" << propIndex
        << ", drawableId=" << drawableId
        << ", textureId=" << textureId << ")";
    RecordAction(oss.str());
    return true;
}

bool StubGameBridge::ClearProp(int propIndex) {
    std::ostringstream oss;
    oss << "ClearProp(propIndex=" << propIndex << ")";
    RecordAction(oss.str());
    return true;
}

void StubGameBridge::LogMessage(LogLevel level, std::string_view message) {
    std::lock_guard<std::mutex> lock(mutex_);
    WriteLogLine(level, message);
}

std::uint64_t StubGameBridge::ActionCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return actionCount_;
}

std::string StubGameBridge::LastAction() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return lastAction_;
}

void StubGameBridge::RecordAction(std::string_view action) {
    std::lock_guard<std::mutex> lock(mutex_);
    ++actionCount_;
    lastAction_ = std::string(action);
    WriteLogLine(LogLevel::Info, action);
}

void StubGameBridge::WriteLogLine(LogLevel level, std::string_view message) {
    const std::string line = "[" + CurrentTimestamp() + "] [STUB] ["
        + std::string(LogLevelToString(level)) + "] " + std::string(message) + "\n";

    if (echoToStdout_) {
        std::cout << line;
        std::cout.flush();
    }
    if (logFile_.is_open()) {
        logFile_ << line;
        logFile_.flush();
    }
}

} // namespace starfish
