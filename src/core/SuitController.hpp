#pragma once

#include "data/FursuitTypes.hpp"
#include "game/IGameBridge.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace starfish {

// Manages the loaded fursuit registry, active selection, partial-suit toggles,
// and preset switching. Strictly decoupled from ImGui and concrete SHVI APIs.
class SuitController {
public:
    explicit SuitController(IGameBridge& bridge);

    bool LoadRegistry(const std::filesystem::path& path);
    bool ReloadRegistry();

    bool SelectSuit(std::size_t index);
    bool SetPartEnabled(SuitPart part, bool enabled);
    bool ApplyPreset(SuitPreset preset);
    bool ApplyActiveState();

    [[nodiscard]] const FursuitRegistry& GetRegistry() const noexcept { return registry_; }
    [[nodiscard]] std::optional<std::size_t> GetActiveIndex() const noexcept { return activeIndex_; }
    [[nodiscard]] const FursuitEntry* GetActiveSuit() const noexcept;
    [[nodiscard]] const PartialSuitState& GetPartState() const noexcept { return partState_; }
    [[nodiscard]] SuitPreset GetActivePreset() const noexcept { return activePreset_; }
    [[nodiscard]] const std::filesystem::path& GetConfigPath() const noexcept { return configPath_; }
    [[nodiscard]] const std::string& GetLastStatus() const noexcept { return lastStatus_; }
    [[nodiscard]] const std::vector<std::string>& GetLastWarnings() const noexcept { return lastWarnings_; }
    [[nodiscard]] std::string_view GetBackendName() const noexcept { return bridge_.BackendName(); }

private:
    void ApplySinglePart(const PartMapping& mapping, bool enabled);
    void RecomputeActivePreset(const FursuitEntry& entry);
    void SetStatus(LogLevel level, std::string message);

    IGameBridge& bridge_;
    FursuitRegistry registry_;
    std::filesystem::path configPath_;
    std::optional<std::size_t> activeIndex_;
    PartialSuitState partState_{};
    SuitPreset activePreset_ = SuitPreset::FullSuit;
    std::string lastStatus_ = "Uninitialized";
    std::vector<std::string> lastWarnings_;
};

} // namespace starfish
