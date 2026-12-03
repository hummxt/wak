#pragma once

#include "core/AnimationManager.h"
#include "renderer/Renderer.h"

#include <d3d11.h>
#include <cstdint>
#include <list>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <wrl/client.h>

namespace ge {

using Microsoft::WRL::ComPtr;

class ThumbnailCache {
public:
    void Clear();
    ID3D11ShaderResourceView* Get(const std::string& presetId, bool allowRequest = true) const;
    void Request(const std::string& presetId);
    bool HasPending() const;
    int BuildPending(Renderer& renderer, const AnimationManager& animations, int maxPerFrame);

    // Renders one animated thumbnail for library hover preview.
    ID3D11ShaderResourceView* RenderHover(Renderer& renderer, const AnimationPreset& preset, float timeSeconds);
    void ClearHover();

private:
    struct Entry {
        ComPtr<ID3D11Texture2D> texture;
        ComPtr<ID3D11RenderTargetView> rtv;
        ComPtr<ID3D11ShaderResourceView> srv;
        std::list<std::string>::iterator lruIt{};
    };

    bool CreateEntry(Renderer& renderer, Entry& entry);
    bool RenderPreset(Renderer& renderer, const AnimationPreset& preset, Entry& entry, float timeSeconds, bool animate);
    bool StorePreset(Renderer& renderer, const AnimationPreset& preset);
    static AnimationSettings SettingsFromPreset(const AnimationPreset& preset, bool animate);
    void Touch(const std::string& presetId);
    void EvictIfNeeded();

    std::unordered_map<std::string, Entry> m_entries;
    mutable std::list<std::string> m_lru;
    mutable std::vector<std::string> m_pending;
    mutable std::unordered_set<std::string> m_pendingSet;
    Entry m_hover;
    std::string m_hoverPresetId;

    // Small thumbs + LRU. Visible cards request builds so cards match hover look.
    static constexpr uint32_t kWidth = 180;
    static constexpr uint32_t kHeight = 112;
    static constexpr size_t kMaxEntries = 64;
    // Capture a representative frame of the animated look (not a flat t=0 still).
    static constexpr float kPreviewTime = 2.15f;
};

}
