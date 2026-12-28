#include "core/SuitController.hpp"
#include "game/StubGameBridge.hpp"
#include "ui/MenuOverlay.hpp"

#include <filesystem>
#include <iostream>

int main() {
    std::cout << "=== Starfish Stub Runner (v" STARFISH_VERSION ") ===\n";

    starfish::StubGameBridge bridge("starfish_stub.log", true);
    starfish::SuitController controller(bridge);

    const std::filesystem::path configPath = std::filesystem::path("config") / "fursuits.json";
    if (!controller.LoadRegistry(configPath)) {
        std::cerr << "Failed to load registry: " << controller.GetLastStatus() << "\n";
        return 1;
    }

    starfish::MenuOverlay overlay(controller);
    overlay.Initialize();
    overlay.Toggle();

    // Smoke-test suit selection, presets, partial toggles, and hot-reload.
    if (!controller.SelectSuit(0)) {
        std::cerr << "SelectSuit(0) failed.\n";
        return 1;
    }
    controller.ApplyPreset(starfish::SuitPreset::Partial);
    controller.SetPartEnabled(starfish::SuitPart::Torso, true);
    controller.ApplyPreset(starfish::SuitPreset::Civilian);

    if (controller.GetRegistry().entries.size() >= 3) {
        controller.SelectSuit(2); // example_cat_fixed_torso (locked torso check)
        controller.SetPartEnabled(starfish::SuitPart::Torso, false); // expected warning/no-op
    }

    controller.ReloadRegistry();
    overlay.Shutdown();

    std::cout << "=== Smoke test finished. Total stub actions: "
              << bridge.ActionCount() << " ===\n";
    return 0;
}
