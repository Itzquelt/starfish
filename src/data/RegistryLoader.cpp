#include "data/RegistryLoader.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>
#include <unordered_set>

namespace starfish {

namespace {

using Json = nlohmann::json;

bool ReadNonEmptyString(const Json& obj, const char* key, std::string& out) {
    auto it = obj.find(key);
    if (it == obj.end() || !it->is_string()) {
        return false;
    }
    out = it->get<std::string>();
    return !out.empty();
}

void ReadOptionalString(const Json& obj, const char* key, std::string& out) {
    auto it = obj.find(key);
    if (it != obj.end() && it->is_string()) {
        out = it->get<std::string>();
    }
}

PartialSuitState BuildDefaultFullSuitMask(const FursuitEntry& entry) {
    PartialSuitState state;
    for (SuitPart part : kAllSuitParts) {
        state.Set(part, entry.HasPart(part));
    }
    return state;
}

PartialSuitState BuildDefaultPartialMask(const FursuitEntry& entry) {
    PartialSuitState state;
    constexpr std::array<SuitPart, 4> kDefaultPartialParts = {
        SuitPart::Head,
        SuitPart::Hands,
        SuitPart::Feet,
        SuitPart::Tail
    };
    for (SuitPart part : kDefaultPartialParts) {
        if (entry.HasPart(part)) {
            state.Set(part, true);
        }
    }
    return state;
}

bool ParsePresetList(
    const Json& arr,
    const FursuitEntry& entry,
    const std::string& suitId,
    const char* presetName,
    PartialSuitState& outState,
    std::vector<std::string>& warnings
) {
    if (!arr.is_array()) {
        warnings.push_back(
            "Suit '" + suitId + "': preset '" + presetName + "' is not an array; using defaults."
        );
        return false;
    }

    PartialSuitState parsed;
    for (const auto& item : arr) {
        if (!item.is_string()) {
            warnings.push_back(
                "Suit '" + suitId + "': preset '" + presetName + "' contains a non-string entry."
            );
            continue;
        }
        const std::string key = item.get<std::string>();
        auto part = SuitPartFromKey(key);
        if (!part.has_value()) {
            warnings.push_back(
                "Suit '" + suitId + "': preset '" + presetName + "' references unknown part '" + key + "'."
            );
            continue;
        }
        if (!entry.HasPart(*part)) {
            warnings.push_back(
                "Suit '" + suitId + "': preset '" + presetName + "' enables unmapped part '" + key + "'."
            );
            continue;
        }
        parsed.Set(*part, true);
    }

    outState = parsed;
    return true;
}

bool ParsePartMapping(
    const Json& partJson,
    const std::string& suitId,
    const std::string& partKey,
    PartMapping& outMapping,
    std::string& outError
) {
    if (!partJson.is_object()) {
        outError = "Suit '" + suitId + "', part '" + partKey + "': expected an object.";
        return false;
    }

    const bool hasPropIndex = partJson.contains("propIndex");
    const bool hasComponentId = partJson.contains("componentId");

    std::string kindStr;
    if (partJson.contains("kind")) {
        if (!partJson["kind"].is_string()) {
            outError = "Suit '" + suitId + "', part '" + partKey + "': 'kind' must be a string.";
            return false;
        }
        kindStr = partJson["kind"].get<std::string>();
    } else if (hasPropIndex && !hasComponentId) {
        kindStr = "prop";
    } else {
        kindStr = "component";
    }

    if (kindStr == "component") {
        outMapping.kind = SlotKind::Component;
        if (!hasComponentId || !partJson["componentId"].is_number_integer()) {
            outError = "Suit '" + suitId + "', part '" + partKey
                + "': component part requires integer 'componentId'.";
            return false;
        }
        outMapping.slotIndex = partJson["componentId"].get<int>();
    } else if (kindStr == "prop") {
        outMapping.kind = SlotKind::Prop;
        if (!hasPropIndex || !partJson["propIndex"].is_number_integer()) {
            outError = "Suit '" + suitId + "', part '" + partKey
                + "': prop part requires integer 'propIndex'.";
            return false;
        }
        outMapping.slotIndex = partJson["propIndex"].get<int>();
    } else {
        outError = "Suit '" + suitId + "', part '" + partKey
            + "': unknown kind '" + kindStr + "' (expected 'component' or 'prop').";
        return false;
    }

    if (!partJson.contains("drawableId") || !partJson["drawableId"].is_number_integer()) {
        outError = "Suit '" + suitId + "', part '" + partKey
            + "': requires integer 'drawableId'.";
        return false;
    }
    outMapping.drawableId = partJson["drawableId"].get<int>();

    if (partJson.contains("textureId")) {
        if (!partJson["textureId"].is_number_integer()) {
            outError = "Suit '" + suitId + "', part '" + partKey
                + "': 'textureId' must be an integer.";
            return false;
        }
        outMapping.textureId = partJson["textureId"].get<int>();
    } else {
        outMapping.textureId = 0;
    }

    if (partJson.contains("toggleable")) {
        if (!partJson["toggleable"].is_boolean()) {
            outError = "Suit '" + suitId + "', part '" + partKey
                + "': 'toggleable' must be a boolean.";
            return false;
        }
        outMapping.toggleable = partJson["toggleable"].get<bool>();
    } else {
        outMapping.toggleable = true;
    }

    ReadOptionalString(partJson, "note", outMapping.note);
    return true;
}

} // namespace

RegistryLoadResult RegistryLoader::LoadFromFile(const std::filesystem::path& path) {
    RegistryLoadResult result;
    result.registry.sourcePath = path;

    std::ifstream file(path);
    if (!file.is_open()) {
        result.error = "Unable to open registry file: " + path.string();
        return result;
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();
    return LoadFromString(buffer.str(), path);
}

RegistryLoadResult RegistryLoader::LoadFromString(
    std::string_view jsonText,
    const std::filesystem::path& sourcePath
) {
    RegistryLoadResult result;
    result.registry.sourcePath = sourcePath;

    Json root;
    try {
        root = Json::parse(jsonText.begin(), jsonText.end());
    } catch (const Json::parse_error& e) {
        result.error = std::string("JSON parse error: ") + e.what();
        return result;
    }

    if (!root.is_object()) {
        result.error = "Registry root must be a JSON object.";
        return result;
    }

    if (root.contains("schemaVersion")) {
        if (!root["schemaVersion"].is_number_integer()) {
            result.error = "'schemaVersion' must be an integer.";
            return result;
        }
        result.registry.schemaVersion = root["schemaVersion"].get<int>();
        if (result.registry.schemaVersion != FursuitRegistry::kSupportedSchemaVersion) {
            result.error = "Unsupported schemaVersion " + std::to_string(result.registry.schemaVersion)
                + " (expected " + std::to_string(FursuitRegistry::kSupportedSchemaVersion) + ").";
            return result;
        }
    } else {
        result.warnings.push_back("Missing 'schemaVersion'; assuming version 1.");
        result.registry.schemaVersion = FursuitRegistry::kSupportedSchemaVersion;
    }

    auto suitsIt = root.find("suits");
    if (suitsIt == root.end() || !suitsIt->is_array()) {
        result.error = "Registry must contain a 'suits' array.";
        return result;
    }

    std::unordered_set<std::string> seenIds;

    for (std::size_t i = 0; i < suitsIt->size(); ++i) {
        const Json& suitJson = (*suitsIt)[i];
        if (!suitJson.is_object()) {
            result.error = "Entry at suits[" + std::to_string(i) + "] must be an object.";
            return result;
        }

        FursuitEntry entry;
        if (!ReadNonEmptyString(suitJson, "id", entry.id)) {
            result.error = "Entry at suits[" + std::to_string(i) + "] requires non-empty string 'id'.";
            return result;
        }
        if (!seenIds.insert(entry.id).second) {
            result.error = "Duplicate suit id '" + entry.id + "'.";
            return result;
        }
        if (!ReadNonEmptyString(suitJson, "displayName", entry.displayName)) {
            result.error = "Suit '" + entry.id + "' requires non-empty string 'displayName'.";
            return result;
        }
        if (!ReadNonEmptyString(suitJson, "modelName", entry.modelName)) {
            result.error = "Suit '" + entry.id + "' requires non-empty string 'modelName'.";
            return result;
        }

        ReadOptionalString(suitJson, "author", entry.author);

        if (auto tagsIt = suitJson.find("tags"); tagsIt != suitJson.end()) {
            if (tagsIt->is_array()) {
                for (const auto& tag : *tagsIt) {
                    if (tag.is_string()) {
                        entry.tags.push_back(tag.get<std::string>());
                    } else {
                        result.warnings.push_back(
                            "Suit '" + entry.id + "': ignoring non-string tag."
                        );
                    }
                }
            } else {
                result.warnings.push_back("Suit '" + entry.id + "': 'tags' must be an array.");
            }
        }

        if (auto partsIt = suitJson.find("parts"); partsIt != suitJson.end()) {
            if (!partsIt->is_object()) {
                result.error = "Suit '" + entry.id + "': 'parts' must be an object.";
                return result;
            }
            for (const auto& [partKey, partJson] : partsIt->items()) {
                auto part = SuitPartFromKey(partKey);
                if (!part.has_value()) {
                    result.warnings.push_back(
                        "Suit '" + entry.id + "': ignoring unknown part key '" + partKey + "'."
                    );
                    continue;
                }
                PartMapping mapping;
                std::string partError;
                if (!ParsePartMapping(partJson, entry.id, partKey, mapping, partError)) {
                    result.error = partError;
                    return result;
                }
                entry.parts[static_cast<std::size_t>(*part)] = std::move(mapping);
            }
        }

        // Default preset masks
        entry.presets.fullSuit = BuildDefaultFullSuitMask(entry);
        entry.presets.partial = BuildDefaultPartialMask(entry);
        entry.presets.civilian = PartialSuitState{};

        // Override preset masks when provided in JSON
        if (auto presetsIt = suitJson.find("presets"); presetsIt != suitJson.end()) {
            if (presetsIt->is_object()) {
                if (auto it = presetsIt->find("full_suit"); it != presetsIt->end()) {
                    ParsePresetList(*it, entry, entry.id, "full_suit", entry.presets.fullSuit, result.warnings);
                }
                if (auto it = presetsIt->find("partial"); it != presetsIt->end()) {
                    ParsePresetList(*it, entry, entry.id, "partial", entry.presets.partial, result.warnings);
                }
                if (auto it = presetsIt->find("civilian"); it != presetsIt->end()) {
                    ParsePresetList(*it, entry, entry.id, "civilian", entry.presets.civilian, result.warnings);
                }
            } else {
                result.warnings.push_back("Suit '" + entry.id + "': 'presets' must be an object.");
            }
        }

        if (auto defIt = suitJson.find("defaultPreset"); defIt != suitJson.end() && defIt->is_string()) {
            const std::string key = defIt->get<std::string>();
            auto parsedPreset = SuitPresetFromKey(key);
            if (parsedPreset.has_value() && *parsedPreset != SuitPreset::Custom) {
                entry.defaultPreset = *parsedPreset;
            } else {
                result.warnings.push_back(
                    "Suit '" + entry.id + "': unknown defaultPreset '" + key + "'; using full_suit."
                );
                entry.defaultPreset = SuitPreset::FullSuit;
            }
        }

        result.registry.entries.push_back(std::move(entry));
    }

    result.ok = true;
    return result;
}

} // namespace starfish
