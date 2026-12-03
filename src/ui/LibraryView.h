#pragma once

#include "core/AnimationManager.h"

#include <d3d11.h>
#include <functional>
#include <string>

namespace ge {

struct LibraryViewState {
    std::string selectedCategory = "All";
    std::string searchQuery;
    std::string selectedPresetId;
    std::string hoveredPresetId;
    int sidebarIndex = 0;
};

class LibraryView {
public:
    void Draw(
        AnimationManager& animations,
        LibraryViewState& state,
        const std::function<ID3D11ShaderResourceView*(const std::string&)>& getThumbnail,
        const std::function<void(const AnimationPreset&)>& onSelect
    );

    // True while the user is flicking/settling the library list (skip heavy GPU work).
    bool IsScrolling() const { return m_scrolling; }

private:
    float m_scrollCurrent = 0.0f;
    float m_scrollTarget = 0.0f;
    float m_scrollBusyUntil = 0.0f;
    bool m_scrollInitialized = false;
    bool m_scrolling = false;
};

}
