// StarfishUnitTests.cpp — Lightweight CTest coverage for RegistryLoader and SuitController.
// SPDX-License-Identifier: MIT
// Copyright (c) 2025-2026 Starfish Contributors
// See the repository LICENSE file for details.

#include "core/SuitController.hpp"
#include "data/RegistryLoader.hpp"
#include "game/StubGameBridge.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace starfish;

int g_failures = 0;

void Check(bool condition, std::string_view message) {
    if (!condition) {
        ++g_failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

void CheckContains(std::string_view haystack, std::string_view needle, std::string_view message) {
    Check(haystack.find(needle) != std::string_view::npos, message);
}

void WriteFile(const std::filesystem::path& path, std::string_view contents) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << contents;
}

std::string MakeRegistryJson(const std::vector<std::string>& ids) {
    std::string json = "{\"schemaVersion\": 1, \"suits\": [";
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i > 0) {
            json += ',';
        }
        json += "{\"id\": \"" + ids[i] + "\", \"displayName\": \"Suit " + ids[i]
            + "\", \"modelName\": \"model_" + ids[i] + "\"}";
    }
    json += "]}";
    return json;
}

void TestRegistryLoaderInvalidJson() {
    std::cout << "[RUN ] RegistryLoader: invalid JSON handling\n";

    const auto malformed = RegistryLoader::LoadFromString("{\"schemaVersion\": 1, \"suits\": [");
    Check(!malformed.ok, "malformed JSON must fail");
    CheckContains(malformed.error, "JSON parse error", "malformed JSON reports parse error");

    const auto nonObject = RegistryLoader::LoadFromString("[]");
    Check(!nonObject.ok, "non-object root must fail");
    CheckContains(nonObject.error, "root", "non-object root reports descriptive error");

    const auto badVersion = RegistryLoader::LoadFromString("{\"schemaVersion\": 99, \"suits\": []}");
    Check(!badVersion.ok, "unsupported schemaVersion must fail");
    CheckContains(badVersion.error, "schemaVersion", "schemaVersion error is descriptive");

    const auto missingSuits = RegistryLoader::LoadFromString("{\"schemaVersion\": 1}");
    Check(!missingSuits.ok, "missing 'suits' array must fail");
    CheckContains(missingSuits.error, "suits", "missing 'suits' error is descriptive");

    const auto duplicate = RegistryLoader::LoadFromString(MakeRegistryJson({"dup_id", "dup_id"}));
    Check(!duplicate.ok, "duplicate suit id must be rejected");
    CheckContains(duplicate.error, "Duplicate suit id", "duplicate id error is descriptive");
    CheckContains(duplicate.error, "dup_id", "duplicate id error names the offending id");

    const auto valid = RegistryLoader::LoadFromString(
        "{\"schemaVersion\": 1, \"suits\": [{\"id\": \"ok\", \"displayName\": \"OK\", "
        "\"modelName\": \"m_ok\", \"parts\": {\"head\": {\"kind\": \"prop\", \"propIndex\": 0, "
        "\"drawableId\": 0, \"note\": \"Head note\"}}}]}"
    );
    Check(valid.ok, "well-formed registry must load");
    if (valid.ok) {
        Check(valid.registry.entries.size() == 1, "well-formed registry has one entry");
        const auto& head = valid.registry.entries[0].GetPart(SuitPart::Head);
        Check(head.has_value() && head->note == "Head note", "optional part note is parsed");
    }
}

void TestSuitControllerHotReloadPreservesActiveId() {
    std::cout << "[RUN ] SuitController: hot-reload preserves active suit ID\n";

    const auto tempDir = std::filesystem::temp_directory_path()
        / ("starfish_unit_tests_"
           + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    std::filesystem::create_directories(tempDir, ec);
    if (ec) {
        Check(false, "unable to create temporary test directory");
        return;
    }
    const std::filesystem::path configPath = tempDir / "fursuits.json";

    StubGameBridge bridge(std::filesystem::path{}, false);
    SuitController controller(bridge);

    WriteFile(configPath, MakeRegistryJson({"alpha_suit", "beta_suit", "gamma_suit"}));
    Check(controller.LoadRegistry(configPath), "initial registry load succeeds");
    Check(controller.SelectSuit(1), "selecting beta_suit succeeds");
    Check(controller.GetActiveSuit() != nullptr
        && controller.GetActiveSuit()->id == "beta_suit",
        "beta_suit is active before reload");

    // Reorder entries and add another suit; active suit must be found by ID, not index.
    WriteFile(configPath, MakeRegistryJson({"gamma_suit", "beta_suit", "alpha_suit", "delta_suit"}));
    Check(controller.ReloadRegistry(), "reload with reordered entries succeeds");
    Check(controller.GetActiveSuit() != nullptr
        && controller.GetActiveSuit()->id == "beta_suit",
        "hot-reload preserves active suit ID 'beta_suit'");
    Check(controller.GetActiveIndex().has_value() && *controller.GetActiveIndex() == 1,
        "active index tracks the suit's new position in the reordered registry");

    // A failed reload must leave the in-memory registry and active suit intact.
    WriteFile(configPath, "{\"schemaVersion\": 1, \"suits\": [");
    Check(!controller.ReloadRegistry(), "reload with invalid JSON fails");
    Check(controller.GetActiveSuit() != nullptr
        && controller.GetActiveSuit()->id == "beta_suit",
        "failed reload keeps previously active suit ID");
    Check(controller.GetRegistry().entries.size() == 4,
        "failed reload keeps previous registry intact");

    // When the active suit is removed, fall back safely to the first entry.
    WriteFile(configPath, MakeRegistryJson({"alpha_suit", "gamma_suit"}));
    Check(controller.ReloadRegistry(), "reload without previously active suit succeeds");
    Check(controller.GetActiveSuit() != nullptr
        && controller.GetActiveSuit()->id == "alpha_suit",
        "reload falls back to first entry when active suit no longer exists");

    std::filesystem::remove_all(tempDir, ec);
}

} // namespace

int main() {
    std::cout << "=== Starfish Unit Tests ===\n";
    TestRegistryLoaderInvalidJson();
    TestSuitControllerHotReloadPreservesActiveId();

    if (g_failures == 0) {
        std::cout << "=== All unit tests passed ===\n";
        return 0;
    }
    std::cerr << "=== " << g_failures << " check(s) failed ===\n";
    return 1;
}
