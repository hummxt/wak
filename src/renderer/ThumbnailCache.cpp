#include "renderer/ThumbnailCache.h"
#include "utils/FileUtils.h"

namespace ge {

void ThumbnailCache::Clear() {
    m_entries.clear();
    m_lru.clear();
    m_pending.clear();
    m_pendingSet.clear();
    ClearHover();
}

void ThumbnailCache::ClearHover() {
    m_hover = {};
    m_hoverPresetId.clear();
}

void ThumbnailCache::Touch(const std::string& presetId) {
    auto it = m_entries.find(presetId);
    if (it == m_entries.end()) {
        return;
    }
    if (it->second.lruIt != m_lru.end()) {
        m_lru.erase(it->second.lruIt);
    }
    m_lru.push_front(presetId);
    it->second.lruIt = m_lru.begin();
}

void ThumbnailCache::EvictIfNeeded() {
    while (m_entries.size() > kMaxEntries && !m_lru.empty()) {
        const std::string oldest = m_lru.back();
        m_lru.pop_back();
        m_entries.erase(oldest);
    }
}

void ThumbnailCache::Request(const std::string& presetId) {
    if (presetId.empty() || m_entries.find(presetId) != m_entries.end()) {
        return;
    }
    if (m_pendingSet.insert(presetId).second) {
        m_pending.push_back(presetId);
    }
}

bool ThumbnailCache::HasPending() const {
    return !m_pending.empty();
}

ID3D11ShaderResourceView* ThumbnailCache::Get(const std::string& presetId, bool allowRequest) const {
    const auto it = m_entries.find(presetId);
    if (it == m_entries.end()) {
        // Visible cards ask for a real shader thumb instead of the flat color fallback.
        if (allowRequest) {
            const_cast<ThumbnailCache*>(this)->Request(presetId);
        }
        return nullptr;
    }
    const_cast<ThumbnailCache*>(this)->Touch(presetId);
    return it->second.srv.Get();
}

bool ThumbnailCache::CreateEntry(Renderer& renderer, Entry& entry) {
    auto* device = renderer.GetDevice().GetDevice();
    if (!device) {
        return false;
    }

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = kWidth;
    desc.Height = kHeight;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    HRESULT hr = device->CreateTexture2D(&desc, nullptr, &entry.texture);
    if (FAILED(hr)) {
        return false;
    }
    hr = device->CreateRenderTargetView(entry.texture.Get(), nullptr, &entry.rtv);
    if (FAILED(hr)) {
        return false;
    }
    hr = device->CreateShaderResourceView(entry.texture.Get(), nullptr, &entry.srv);
    return SUCCEEDED(hr);
}

AnimationSettings ThumbnailCache::SettingsFromPreset(const AnimationPreset& preset, bool animate) {
    AnimationSettings settings{};
    // Always use the preset motion params for thumbs so cards match hover/preview.
    settings.speed = animate
        ? (preset.defaultSpeed > 0.05f ? preset.defaultSpeed : 1.0f)
        : (preset.defaultSpeed > 0.05f ? preset.defaultSpeed : 1.0f);
    settings.intensity = preset.defaultIntensity > 0.0f ? preset.defaultIntensity : 0.85f;
    settings.brightness = preset.defaultBrightness;
    settings.angle = preset.defaultAngle;
    settings.zoom = preset.defaultZoom;
    settings.freq = preset.defaultFreq;
    settings.sharpness = preset.defaultSharpness;
    settings.amplitude = preset.defaultAmplitude;
    settings.waveWidthMod = preset.defaultWaveWidthMod;
    settings.offsetX = preset.defaultOffsetX;
    settings.offsetY = preset.defaultOffsetY;
    settings.localWarpIntensity = preset.defaultLocalWarpIntensity;
    settings.localWarpFreqY = preset.defaultLocalWarpFreqY;
    settings.ditherLevels = preset.defaultDitherLevels;
    settings.ditherScale = preset.defaultDitherScale;
    settings.grainIntensity = preset.defaultGrainIntensity;
    settings.grainSpeed = preset.defaultGrainSpeed;
    settings.contrast = preset.defaultContrast;
    settings.vignetteIntensity = preset.defaultVignetteIntensity;
    settings.vignetteRadius = preset.defaultVignetteRadius;
    settings.colorA = preset.colorA;
    settings.colorB = preset.colorB;
    settings.colorC = preset.colorC;
    settings.colorD = preset.colorD;
    return settings;
}

bool ThumbnailCache::RenderPreset(
    Renderer& renderer,
    const AnimationPreset& preset,
    Entry& entry,
    float timeSeconds,
    bool animate
) {
    std::wstring shaderPath = Widen(preset.shader);
    for (auto& ch : shaderPath) {
        if (ch == L'/') {
            ch = L'\\';
        }
    }

    // Shared HLSL path key — avoids recompiling ShaderGradient once per library card.
    if (!renderer.SetShader(preset.shader, shaderPath)) {
        return false;
    }

    AnimationSettings settings = SettingsFromPreset(preset, animate);
    renderer.SetPalette(settings.colorA, settings.colorB, settings.colorC, settings.colorD);
    return renderer.RenderToTarget(entry.rtv.Get(), kWidth, kHeight, settings, timeSeconds);
}

bool ThumbnailCache::StorePreset(Renderer& renderer, const AnimationPreset& preset) {
    if (m_entries.find(preset.id) != m_entries.end()) {
        Touch(preset.id);
        return true;
    }

    Entry entry;
    if (!CreateEntry(renderer, entry)) {
        return false;
    }
    // Bake a mid-animation frame so Blue Waves / Candy / etc. don't look like flat 2-stops.
    if (!RenderPreset(renderer, preset, entry, kPreviewTime, true)) {
        return false;
    }

    m_lru.push_front(preset.id);
    entry.lruIt = m_lru.begin();
    m_entries.emplace(preset.id, std::move(entry));
    EvictIfNeeded();
    return true;
}

ID3D11ShaderResourceView* ThumbnailCache::RenderHover(
    Renderer& renderer,
    const AnimationPreset& preset,
    float timeSeconds
) {
    if (!m_hover.rtv) {
        if (!CreateEntry(renderer, m_hover)) {
            return nullptr;
        }
    }

    const std::string previousShader = renderer.GetActiveShader();
    if (!RenderPreset(renderer, preset, m_hover, timeSeconds, true)) {
        if (!previousShader.empty()) {
            renderer.ActivateShader(previousShader);
        }
        return nullptr;
    }
    m_hoverPresetId = preset.id;
    if (!previousShader.empty()) {
        renderer.ActivateShader(previousShader);
    }
    return m_hover.srv.Get();
}

int ThumbnailCache::BuildPending(Renderer& renderer, const AnimationManager& animations, int maxPerFrame) {
    int built = 0;
    const std::string previousShader = renderer.GetActiveShader();

    while (built < maxPerFrame && !m_pending.empty()) {
        const std::string id = m_pending.front();
        m_pending.erase(m_pending.begin());
        m_pendingSet.erase(id);

        if (m_entries.find(id) != m_entries.end()) {
            continue;
        }

        const AnimationPreset* preset = animations.FindById(id);
        if (!preset) {
            continue;
        }

        // Make room for visible cards even when the cache is full.
        if (m_entries.size() >= kMaxEntries) {
            EvictIfNeeded();
            if (m_entries.size() >= kMaxEntries && !m_lru.empty()) {
                const std::string oldest = m_lru.back();
                m_lru.pop_back();
                m_entries.erase(oldest);
            }
        }

        if (StorePreset(renderer, *preset)) {
            ++built;
        }
    }

    if (!previousShader.empty()) {
        renderer.ActivateShader(previousShader);
    }

    return built;
}

}
