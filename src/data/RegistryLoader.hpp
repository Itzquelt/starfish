#pragma once

#include "data/FursuitTypes.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace starfish {

struct RegistryLoadResult {
    bool ok = false;
    FursuitRegistry registry;
    std::string error;
    std::vector<std::string> warnings;
};

class RegistryLoader {
public:
    static RegistryLoadResult LoadFromFile(const std::filesystem::path& path);
    static RegistryLoadResult LoadFromString(
        std::string_view jsonText,
        const std::filesystem::path& sourcePath = {}
    );
};

} // namespace starfish
