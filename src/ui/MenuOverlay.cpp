#include "ui/MenuOverlay.hpp"

#if STARFISH_HAS_IMGUI
#include <imgui.h>
#include <cctype>
#include <string_view>
#include <vector>
#endif

#include <string>

namespace starfish {

#if STARFISH_HAS_IMGUI
namespace {

char ToLowerAscii(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

bool ContainsCaseInsensitive(std::string_view text, std::string_view needle) {
    if (needle.empty()) {
        return true;
    }
    if (text.size() < needle.size()) {
        return false;
    }
    for (std::size_t i = 0; i <= text.size() - needle.size(); ++i) {
        bool match = true;
        for (std::size_t j = 0; j < needle.size(); ++j) {
            if (ToLowerAscii(text[i + j]) != ToLowerAscii(needle[j])) {
                match = false;
                break;
            }
        }
        if (match) {
            return true;
        }
    }
    return false;
}

bool SuitMatchesFilter(const FursuitEntry& entry, std::string_view filter) {
    if (filter.empty()) {
        return true;
    }
    if (ContainsCaseInsensitive(entry.displayName, filter)
        || ContainsCaseInsensitive(entry.id, filter)) {
        return true;
    }
    for (const std::string& tag : entry.tags) {
        if (ContainsCaseInsensitive(tag, filter)) {
            return true;
        }
    }
    return false;
}

} // namespace
#endif

MenuOverlay::MenuOverlay(SuitController& controller)
    : controller_(controller) {}

void MenuOverlay::Initialize() {
    if (initialized_) {
        return;
    }
    initialized_ = true;

    if (auto idx = controller_.GetActiveIndex()) {
        selectedIndex_ = *idx;
    }

    // TODO(SHVI/Renderer): Create/bind the Dear ImGui context and graphics backend
    // (e.g. DX12/DXGI Present hook provided by VODKA/SHVI) inside the host renderer
    // initialization path, NOT inside DllMain.
}

void MenuOverlay::Shutdown() {
    visible_.store(false, std::memory_order_relaxed);
    inputCaptured_.store(false, std::memory_order_relaxed);
    initialized_ = false;
}

void MenuOverlay::Toggle() noexcept {
    const bool next = !visible_.load(std::memory_order_relaxed);
    visible_.store(next, std::memory_order_relaxed);
    if (!next) {
        inputCaptured_.store(false, std::memory_order_relaxed);
    }
}

void MenuOverlay::SetVisible(bool visible) noexcept {
    visible_.store(visible, std::memory_order_relaxed);
    if (!visible) {
        inputCaptured_.store(false, std::memory_order_relaxed);
    }
}

bool MenuOverlay::IsVisible() const noexcept {
    return visible_.load(std::memory_order_relaxed);
}

bool MenuOverlay::WantsInputCapture() const noexcept {
    return IsVisible() && inputCaptured_.load(std::memory_order_relaxed);
}

void MenuOverlay::Render() {
#if STARFISH_HAS_IMGUI
    if (!IsVisible()) {
        inputCaptured_.store(false, std::memory_order_relaxed);
        return;
    }

    if (ImGui::GetCurrentContext() == nullptr) {
        return;
    }

    bool open = IsVisible();
    ImGui::SetNextWindowSize(ImVec2(440.0f, 520.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Starfish — Fursuit Manager (F12)", &open, ImGuiWindowFlags_NoCollapse)) {
        RenderSuitSelector();
        ImGui::Spacing();
        RenderPartialSuitPanel();
        ImGui::Spacing();
        RenderStatusPanel();
    }
    ImGui::End();

    if (!open) {
        SetVisible(false);
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const bool capture = ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow)
        || io.WantCaptureMouse
        || io.WantCaptureKeyboard
        || open;
    inputCaptured_.store(capture, std::memory_order_relaxed);
#else
    inputCaptured_.store(false, std::memory_order_relaxed);
#endif
}

void MenuOverlay::RenderSuitSelector() {
#if STARFISH_HAS_IMGUI
    ImGui::SeparatorText("Character / Fursuit Selector");

    const auto& entries = controller_.GetRegistry().entries;
    if (entries.empty()) {
        ImGui::TextDisabled("No suits loaded. Check config/fursuits.json and click Reload.");
        return;
    }

    if (selectedIndex_ >= entries.size()) {
        selectedIndex_ = 0;
    }

    ImGui::SetNextItemWidth(-90.0f);
    ImGui::InputTextWithHint("##SuitFilter", "Search name, id, or tags...",
        searchBuffer_, IM_ARRAYSIZE(searchBuffer_));
    ImGui::SameLine();
    if (ImGui::Button("Clear")) {
        searchBuffer_[0] = '\0';
    }

    const std::string_view filter(searchBuffer_);
    std::vector<std::size_t> filteredIndices;
    filteredIndices.reserve(entries.size());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (SuitMatchesFilter(entries[i], filter)) {
            filteredIndices.push_back(i);
        }
    }

    if (filteredIndices.empty()) {
        ImGui::TextDisabled("No suits match '%s'.", searchBuffer_);
        return;
    }

    int currentItem = -1;
    for (std::size_t j = 0; j < filteredIndices.size(); ++j) {
        if (filteredIndices[j] == selectedIndex_) {
            currentItem = static_cast<int>(j);
            break;
        }
    }

    const char* preview = (currentItem >= 0)
        ? entries[selectedIndex_].displayName.c_str()
        : "(selection hidden by filter)";
    if (ImGui::BeginCombo("Suit", preview)) {
        for (std::size_t j = 0; j < filteredIndices.size(); ++j) {
            const std::size_t i = filteredIndices[j];
            const bool isSelected = (i == selectedIndex_);
            const std::string itemLabel = entries[i].displayName + " (" + entries[i].id + ")";
            if (ImGui::Selectable(itemLabel.c_str(), isSelected)) {
                selectedIndex_ = i;
            }
            if (isSelected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::TextDisabled("Showing %zu of %zu suit(s)", filteredIndices.size(), entries.size());

    const FursuitEntry& previewEntry = entries[selectedIndex_];
    ImGui::TextDisabled("Model: %s", previewEntry.modelName.c_str());
    if (!previewEntry.author.empty()) {
        ImGui::TextDisabled("Author: %s", previewEntry.author.c_str());
    }
    if (!previewEntry.tags.empty()) {
        std::string joinedTags;
        for (std::size_t i = 0; i < previewEntry.tags.size(); ++i) {
            if (i > 0) {
                joinedTags += ", ";
            }
            joinedTags += previewEntry.tags[i];
        }
        ImGui::TextDisabled("Tags: %s", joinedTags.c_str());
    }

    ImGui::BeginDisabled(currentItem < 0);
    if (ImGui::Button("Apply Selected Suit")) {
        controller_.SelectSuit(selectedIndex_);
    }
    ImGui::EndDisabled();
#endif
}

void MenuOverlay::RenderPartialSuitPanel() {
#if STARFISH_HAS_IMGUI
    ImGui::SeparatorText("Partial-Suit Controls");

    const FursuitEntry* active = controller_.GetActiveSuit();
    if (!active) {
        ImGui::TextDisabled("Select and apply a suit to toggle modular parts.");
        return;
    }

    ImGui::Text("Presets:");
    ImGui::SameLine();
    if (ImGui::Button("Full Suit")) {
        controller_.ApplyPreset(SuitPreset::FullSuit);
    }
    ImGui::SameLine();
    if (ImGui::Button("Partial")) {
        controller_.ApplyPreset(SuitPreset::Partial);
    }
    ImGui::SameLine();
    if (ImGui::Button("Civilian")) {
        controller_.ApplyPreset(SuitPreset::Civilian);
    }

    ImGui::Spacing();

    const PartialSuitState& state = controller_.GetPartState();
    for (SuitPart part : kAllSuitParts) {
        const auto& mapping = active->GetPart(part);
        const bool exists = mapping.has_value();
        const bool locked = exists && !mapping->toggleable;

        bool checked = state.Get(part);
        const std::string label = std::string(SuitPartToLabel(part));

        ImGui::BeginGroup();
        ImGui::BeginDisabled(!exists || locked);
        if (ImGui::Checkbox(label.c_str(), &checked)) {
            controller_.SetPartEnabled(part, checked);
        }
        ImGui::EndDisabled();

        ImGui::SameLine();
        if (!exists) {
            ImGui::TextDisabled("(unmapped)");
        } else if (locked) {
            ImGui::TextDisabled("(locked)");
        } else if (mapping->kind == SlotKind::Prop) {
            ImGui::TextDisabled("(prop %d: d=%d t=%d)",
                mapping->slotIndex, mapping->drawableId, mapping->textureId);
        } else {
            ImGui::TextDisabled("(comp %d: d=%d t=%d)",
                mapping->slotIndex, mapping->drawableId, mapping->textureId);
        }
        ImGui::EndGroup();

        // Hovering the part row shows the optional note from fursuits.json (including
        // on disabled/locked rows, since ImGuiHoveredFlags_ForTooltip allows disabled items).
        if (exists && !mapping->note.empty() && ImGui::BeginItemTooltip()) {
            ImGui::TextWrapped("%s", mapping->note.c_str());
            ImGui::EndTooltip();
        }
    }
#endif
}

void MenuOverlay::RenderStatusPanel() {
#if STARFISH_HAS_IMGUI
    ImGui::SeparatorText("Status / Debug");

    ImGui::Text("Version: %s", STARFISH_VERSION);
    ImGui::Text("Backend: %s", std::string(controller_.GetBackendName()).c_str());
    ImGui::Text("Active Preset: %s", std::string(SuitPresetToLabel(controller_.GetActivePreset())).c_str());
    ImGui::TextWrapped("Config: %s", controller_.GetConfigPath().string().c_str());
    ImGui::TextWrapped("Status: %s", controller_.GetLastStatus().c_str());

    const auto& warnings = controller_.GetLastWarnings();
    if (!warnings.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Warnings (%zu):", warnings.size());
        for (const auto& w : warnings) {
            ImGui::BulletText("%s", w.c_str());
        }
    }

    ImGui::Spacing();
    if (ImGui::Button("Reload Registry (JSON)")) {
        controller_.ReloadRegistry();
        if (auto idx = controller_.GetActiveIndex()) {
            selectedIndex_ = *idx;
        }
    }
#endif
}

} // namespace starfish
