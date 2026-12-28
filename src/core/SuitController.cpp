#include "core/SuitController.hpp"

#include "data/RegistryLoader.hpp"

namespace starfish {

SuitController::SuitController(IGameBridge& bridge)
    : bridge_(bridge) {}

bool SuitController::LoadRegistry(const std::filesystem::path& path) {
    configPath_ = path;

    std::string previousSuitId;
    if (const FursuitEntry* active = GetActiveSuit()) {
        previousSuitId = active->id;
    }

    RegistryLoadResult loaded = RegistryLoader::LoadFromFile(path);
    lastWarnings_ = loaded.warnings;

    for (const auto& warning : loaded.warnings) {
        bridge_.LogMessage(LogLevel::Warn, "[Registry] " + warning);
    }

    if (!loaded.ok) {
        SetStatus(LogLevel::Error, "Registry load failed: " + loaded.error);
        return false;
    }

    registry_ = std::move(loaded.registry);
    activeIndex_.reset();

    if (!registry_.entries.empty()) {
        std::size_t targetIndex = 0;
        if (!previousSuitId.empty()) {
            for (std::size_t i = 0; i < registry_.entries.size(); ++i) {
                if (registry_.entries[i].id == previousSuitId) {
                    targetIndex = i;
                    break;
                }
            }
        }
        activeIndex_ = targetIndex;
        const FursuitEntry& active = registry_.entries[targetIndex];
        activePreset_ = active.defaultPreset;
        partState_ = active.presets.Get(activePreset_);
    }

    SetStatus(
        LogLevel::Info,
        "Loaded " + std::to_string(registry_.entries.size()) + " suit(s) from " + path.string()
    );
    return true;
}

bool SuitController::ReloadRegistry() {
    if (configPath_.empty()) {
        SetStatus(LogLevel::Error, "Cannot reload: no config path set.");
        return false;
    }
    return LoadRegistry(configPath_);
}

bool SuitController::SelectSuit(std::size_t index) {
    if (index >= registry_.entries.size()) {
        SetStatus(LogLevel::Error, "Invalid suit index: " + std::to_string(index));
        return false;
    }

    activeIndex_ = index;
    const FursuitEntry& entry = registry_.entries[index];
    activePreset_ = entry.defaultPreset;
    partState_ = entry.presets.Get(activePreset_);

    const bool ok = ApplyActiveState();
    SetStatus(
        ok ? LogLevel::Info : LogLevel::Warn,
        "Selected suit '" + entry.displayName + "' (" + std::string(SuitPresetToLabel(activePreset_)) + ")"
            + (ok ? "" : " — bridge returned incomplete status")
    );
    return ok;
}

bool SuitController::SetPartEnabled(SuitPart part, bool enabled) {
    const FursuitEntry* entry = GetActiveSuit();
    if (!entry) {
        SetStatus(LogLevel::Warn, "No active suit selected.");
        return false;
    }

    const auto& mapping = entry->GetPart(part);
    if (!mapping.has_value()) {
        SetStatus(
            LogLevel::Warn,
            "Part '" + std::string(SuitPartToLabel(part)) + "' is not mapped for '" + entry->displayName + "'."
        );
        return false;
    }

    if (!mapping->toggleable) {
        SetStatus(
            LogLevel::Warn,
            "Part '" + std::string(SuitPartToLabel(part)) + "' is locked (toggleable=false)."
        );
        return false;
    }

    partState_.Set(part, enabled);
    ApplySinglePart(*mapping, enabled);
    RecomputeActivePreset(*entry);

    SetStatus(
        LogLevel::Info,
        std::string(SuitPartToLabel(part)) + (enabled ? " enabled" : " disabled")
            + " (preset: " + std::string(SuitPresetToLabel(activePreset_)) + ")"
    );
    return true;
}

bool SuitController::ApplyPreset(SuitPreset preset) {
    const FursuitEntry* entry = GetActiveSuit();
    if (!entry) {
        SetStatus(LogLevel::Warn, "No active suit selected.");
        return false;
    }

    if (preset == SuitPreset::Custom) {
        SetStatus(LogLevel::Warn, "Cannot directly apply 'Custom' preset.");
        return false;
    }

    const PartialSuitState& target = entry->presets.Get(preset);
    for (SuitPart part : kAllSuitParts) {
        const auto& mapping = entry->GetPart(part);
        if (!mapping.has_value()) {
            partState_.Set(part, false);
            continue;
        }
        const bool desired = mapping->toggleable ? target.Get(part) : partState_.Get(part);
        partState_.Set(part, desired);
        ApplySinglePart(*mapping, desired);
    }

    activePreset_ = preset;
    SetStatus(
        LogLevel::Info,
        "Applied preset '" + std::string(SuitPresetToLabel(preset)) + "' to '" + entry->displayName + "'."
    );
    return true;
}

bool SuitController::ApplyActiveState() {
    const FursuitEntry* entry = GetActiveSuit();
    if (!entry) {
        SetStatus(LogLevel::Warn, "No active suit selected.");
        return false;
    }

    bool allOk = bridge_.SwapPlayerModel(entry->modelName);
    for (SuitPart part : kAllSuitParts) {
        const auto& mapping = entry->GetPart(part);
        if (!mapping.has_value()) {
            continue;
        }
        const bool enabled = partState_.Get(part);
        if (mapping->kind == SlotKind::Component) {
            allOk = (enabled
                ? bridge_.SetComponentVariation(mapping->slotIndex, mapping->drawableId, mapping->textureId)
                : bridge_.ClearComponent(mapping->slotIndex)) && allOk;
        } else {
            allOk = (enabled
                ? bridge_.SetProp(mapping->slotIndex, mapping->drawableId, mapping->textureId)
                : bridge_.ClearProp(mapping->slotIndex)) && allOk;
        }
    }
    return allOk;
}

const FursuitEntry* SuitController::GetActiveSuit() const noexcept {
    if (!activeIndex_.has_value() || *activeIndex_ >= registry_.entries.size()) {
        return nullptr;
    }
    return &registry_.entries[*activeIndex_];
}

void SuitController::ApplySinglePart(const PartMapping& mapping, bool enabled) {
    if (mapping.kind == SlotKind::Component) {
        if (enabled) {
            bridge_.SetComponentVariation(mapping.slotIndex, mapping.drawableId, mapping.textureId);
        } else {
            bridge_.ClearComponent(mapping.slotIndex);
        }
    } else {
        if (enabled) {
            bridge_.SetProp(mapping.slotIndex, mapping.drawableId, mapping.textureId);
        } else {
            bridge_.ClearProp(mapping.slotIndex);
        }
    }
}

void SuitController::RecomputeActivePreset(const FursuitEntry& entry) {
    if (partState_ == entry.presets.fullSuit) {
        activePreset_ = SuitPreset::FullSuit;
    } else if (partState_ == entry.presets.partial) {
        activePreset_ = SuitPreset::Partial;
    } else if (partState_ == entry.presets.civilian) {
        activePreset_ = SuitPreset::Civilian;
    } else {
        activePreset_ = SuitPreset::Custom;
    }
}

void SuitController::SetStatus(LogLevel level, std::string message) {
    lastStatus_ = message;
    bridge_.LogMessage(level, message);
}

} // namespace starfish
