#pragma once

#include "core/SuitController.hpp"

#include <atomic>
#include <cstddef>

namespace starfish {

// Renderer-agnostic Dear ImGui overlay toggled with F12.
// Strictly decoupled from IGameBridge and SHVI internals — communicates only with SuitController.
class MenuOverlay {
public:
    explicit MenuOverlay(SuitController& controller);

    void Initialize();
    void Shutdown();

    void Toggle() noexcept;
    void SetVisible(bool visible) noexcept;
    [[nodiscard]] bool IsVisible() const noexcept;

    // Returns true when the overlay is open and wants mouse/keyboard focus
    // (used by the host SHVI/VODKA input hook to suppress game camera/input).
    [[nodiscard]] bool WantsInputCapture() const noexcept;

    // Renders the ImGui window when STARFISH_HAS_IMGUI=1 and ImGui context is active.
    // Call between ImGui::NewFrame() and ImGui::Render() inside the graphics Present hook.
    void Render();

private:
    void RenderSuitSelector();
    void RenderPartialSuitPanel();
    void RenderStatusPanel();

    SuitController& controller_;
    std::atomic<bool> visible_{false};
    std::atomic<bool> inputCaptured_{false};
    std::size_t selectedIndex_ = 0;
    char searchBuffer_[128]{};
    bool initialized_ = false;
};

} // namespace starfish
