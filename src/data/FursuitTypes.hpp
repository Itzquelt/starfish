#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace starfish {

enum class SuitPart : std::size_t {
    Head = 0,
    Torso,
    Hands,
    Legs,
    Feet,
    Tail,
    Accessories,
    Count
};

inline constexpr std::size_t kSuitPartCount = static_cast<std::size_t>(SuitPart::Count);

inline constexpr std::array<SuitPart, kSuitPartCount> kAllSuitParts = {
    SuitPart::Head,
    SuitPart::Torso,
    SuitPart::Hands,
    SuitPart::Legs,
    SuitPart::Feet,
    SuitPart::Tail,
    SuitPart::Accessories
};

inline constexpr std::string_view SuitPartToKey(SuitPart part) noexcept {
    switch (part) {
        case SuitPart::Head:        return "head";
        case SuitPart::Torso:       return "torso";
        case SuitPart::Hands:       return "hands";
        case SuitPart::Legs:        return "legs";
        case SuitPart::Feet:        return "feet";
        case SuitPart::Tail:        return "tail";
        case SuitPart::Accessories: return "accessories";
        case SuitPart::Count:       return "invalid";
    }
    return "invalid";
}

inline constexpr std::string_view SuitPartToLabel(SuitPart part) noexcept {
    switch (part) {
        case SuitPart::Head:        return "Head";
        case SuitPart::Torso:       return "Torso";
        case SuitPart::Hands:       return "Hands / Paws";
        case SuitPart::Legs:        return "Legs";
        case SuitPart::Feet:        return "Feet";
        case SuitPart::Tail:        return "Tail";
        case SuitPart::Accessories: return "Accessories";
        case SuitPart::Count:       return "Invalid";
    }
    return "Invalid";
}

inline std::optional<SuitPart> SuitPartFromKey(std::string_view key) noexcept {
    if (key == "head")                                return SuitPart::Head;
    if (key == "torso")                               return SuitPart::Torso;
    if (key == "hands" || key == "hands/paws" || key == "paws") return SuitPart::Hands;
    if (key == "legs")                                return SuitPart::Legs;
    if (key == "feet")                                return SuitPart::Feet;
    if (key == "tail")                                return SuitPart::Tail;
    if (key == "accessories")                         return SuitPart::Accessories;
    return std::nullopt;
}

enum class SuitPreset : std::size_t {
    FullSuit = 0,
    Partial,
    Civilian,
    Custom
};

inline constexpr std::string_view SuitPresetToKey(SuitPreset preset) noexcept {
    switch (preset) {
        case SuitPreset::FullSuit: return "full_suit";
        case SuitPreset::Partial:  return "partial";
        case SuitPreset::Civilian: return "civilian";
        case SuitPreset::Custom:   return "custom";
    }
    return "custom";
}

inline constexpr std::string_view SuitPresetToLabel(SuitPreset preset) noexcept {
    switch (preset) {
        case SuitPreset::FullSuit: return "Full Suit";
        case SuitPreset::Partial:  return "Partial";
        case SuitPreset::Civilian: return "Civilian";
        case SuitPreset::Custom:   return "Custom";
    }
    return "Custom";
}

inline std::optional<SuitPreset> SuitPresetFromKey(std::string_view key) noexcept {
    if (key == "full_suit" || key == "full") return SuitPreset::FullSuit;
    if (key == "partial")                    return SuitPreset::Partial;
    if (key == "civilian")                   return SuitPreset::Civilian;
    if (key == "custom")                     return SuitPreset::Custom;
    return std::nullopt;
}

enum class SlotKind {
    Component,
    Prop
};

struct PartMapping {
    SlotKind kind = SlotKind::Component;
    int slotIndex = 0;   // componentId for Component, propIndex for Prop
    int drawableId = 0;
    int textureId = 0;
    bool toggleable = true;
    std::string note;
};

struct PartialSuitState {
    std::array<bool, kSuitPartCount> enabled{};

    [[nodiscard]] bool Get(SuitPart part) const noexcept {
        return enabled[static_cast<std::size_t>(part)];
    }

    void Set(SuitPart part, bool value) noexcept {
        enabled[static_cast<std::size_t>(part)] = value;
    }

    bool operator==(const PartialSuitState& other) const noexcept = default;
};

struct FursuitPresets {
    PartialSuitState fullSuit{};
    PartialSuitState partial{};
    PartialSuitState civilian{};

    [[nodiscard]] const PartialSuitState& Get(SuitPreset preset) const noexcept {
        switch (preset) {
            case SuitPreset::FullSuit: return fullSuit;
            case SuitPreset::Partial:  return partial;
            case SuitPreset::Civilian: return civilian;
            case SuitPreset::Custom:   return fullSuit;
        }
        return fullSuit;
    }
};

struct FursuitEntry {
    std::string id;
    std::string displayName;
    std::string modelName;
    std::string author;
    std::vector<std::string> tags;
    SuitPreset defaultPreset = SuitPreset::FullSuit;
    FursuitPresets presets{};
    std::array<std::optional<PartMapping>, kSuitPartCount> parts{};

    [[nodiscard]] const std::optional<PartMapping>& GetPart(SuitPart part) const noexcept {
        return parts[static_cast<std::size_t>(part)];
    }

    [[nodiscard]] bool HasPart(SuitPart part) const noexcept {
        return parts[static_cast<std::size_t>(part)].has_value();
    }
};

struct FursuitRegistry {
    static constexpr int kSupportedSchemaVersion = 1;

    int schemaVersion = kSupportedSchemaVersion;
    std::vector<FursuitEntry> entries;
    std::filesystem::path sourcePath;
};

} // namespace starfish
