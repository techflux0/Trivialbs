//
// UIFonts implementation. See UIFonts.h for the rationale.
//
#include "UIFonts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#include <vector>

// Embedded, compressed Roboto Bold (binary_to_compressed_c output). The arrays
// are `static`, so this header must be included from exactly this one file.
#include "engine/imgui/Roboto-Bold.h"

namespace {

struct SizedFont {
    int     key;     // designPx * 4, rounded (lets 20.0 and 20.25 share a slot)
    ImFont* font;
};

ImGuiContext*          s_context     = nullptr;   // context the cached fonts belong to
std::vector<SizedFont> s_fonts;
void*                  s_ttfData     = nullptr;   // decompressed TTF, owned by the atlas
int                    s_ttfSize     = 0;
float                  s_scale       = 1.f;
unsigned               s_generation  = 0;

int keyFor(float designPx) {
    return static_cast<int>(std::lround(designPx * 4.f));
}

// Create one ImFont of the given design size that SHARES the single decompressed
// TTF buffer, so adding a size costs a few hundred bytes, not another 160 KB.
ImFont* createFont(float designPx) {
    ImGuiIO& io = ImGui::GetIO();
    ImFontAtlas* atlas = io.Fonts;
    if (atlas == nullptr) return nullptr;

    ImFont* font = nullptr;
    if (s_ttfData == nullptr) {
        // First font of this context: decompress the embedded TTF once.
        ImFontConfig cfg;
        cfg.SizePixels = designPx;
        cfg.PixelSnapH = false;          // allow fractional scales to stay smooth
        std::snprintf(cfg.Name, sizeof(cfg.Name), "Roboto-Bold %.0f", designPx);
        font = atlas->AddFontFromMemoryCompressedTTF(
                Roboto_compressed_data, static_cast<int>(Roboto_compressed_size),
                designPx, &cfg);
        if (font != nullptr && font->Sources.Size > 0) {
            s_ttfData = font->Sources[0]->FontData;
            s_ttfSize = font->Sources[0]->FontDataSize;
        }
    } else {
        ImFontConfig cfg;
        cfg.FontData             = s_ttfData;
        cfg.FontDataSize         = s_ttfSize;
        cfg.FontDataOwnedByAtlas = false;   // the first font owns the buffer
        cfg.SizePixels           = designPx;
        cfg.PixelSnapH           = false;
        std::snprintf(cfg.Name, sizeof(cfg.Name), "Roboto-Bold %.0f", designPx);
        font = atlas->AddFont(&cfg);
    }
    return font;
}

// True only if the cached fonts are alive in the CURRENT context's atlas. A new
// context can be allocated at the same address as a destroyed one, so comparing
// context pointers is not enough; we only ever dereference live objects here
// (the current atlas and the fonts it owns), never the cached/possibly-dead ones.
bool cacheIsLive() {
    if (s_fonts.empty() || s_ttfData == nullptr) return false;
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    if (atlas == nullptr || atlas->Fonts.Size == 0) return false;
    ImFont* first = atlas->Fonts[0];
    if (first != s_fonts[0].font) return false;
    return first->Sources.Size > 0 && first->Sources[0]->FontData == s_ttfData;
}

} // namespace

namespace UIFonts {

void build() {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (ctx == nullptr) return;
    if (ctx == s_context && cacheIsLive()) return;   // already built for this context

    // A different (or re-created) context: every old pointer is dead. Drop them.
    s_fonts.clear();
    s_ttfData = nullptr;
    s_ttfSize = 0;
    s_context = ctx;
    ++s_generation;

    // Order matters: the FIRST font added becomes Fonts[0], the font used by any
    // text that does not push one. That must always be the body font.
    const float standard[] = {
        kBody, kCaption, kButton, kHeading, kSubtitle, kTitle, kDisplay
    };
    for (float size : standard) {
        ImFont* font = createFont(size);
        if (font != nullptr) s_fonts.push_back({keyFor(size), font});
    }

    // Never let ImGui add a second, differently-sized default font behind our back.
    ImGuiIO& io = ImGui::GetIO();
    io.FontGlobalScale = 1.f;                  // legacy knob; scale lives in style now
    setScreen(io.DisplaySize.x, io.DisplaySize.y);
}

void release() {
    s_fonts.clear();
    s_ttfData = nullptr;
    s_ttfSize = 0;
    s_context = nullptr;
}

void setScreen(float width, float height) {
    const float shortEdge = std::min(width, height);
    // Clamp so a 0x0 surface (view not laid out yet) can never produce a 0 or
    // absurd scale. 0.75..3.5 covers ~540p handhelds up to 4K tablets.
    float s = (shortEdge > 1.f) ? shortEdge / kReferenceShortEdge : 1.f;
    s = std::clamp(s, 0.75f, 3.5f);
    s_scale = s;

    if (ImGui::GetCurrentContext() != nullptr) {
        ImGuiStyle& style = ImGui::GetStyle();
        style.FontScaleMain = s;               // the one and only global text scale
        style.FontScaleDpi  = 1.f;
        ImGui::GetIO().FontGlobalScale = 1.f;
    }
}

float scale() { return s_scale; }

float px(float designPx) { return designPx * s_scale; }

ImFont* get(float designPx) {
    if (ImGui::GetCurrentContext() == nullptr) return nullptr;
    if (ImGui::GetCurrentContext() != s_context || !cacheIsLive()) build();   // context re-created

    const int key = keyFor(designPx);
    for (const SizedFont& entry : s_fonts) {
        if (entry.key == key) return entry.font;
    }
    ImFont* font = createFont(designPx);
    if (font != nullptr) {
        s_fonts.push_back({key, font});
        return font;
    }
    // Could not create it (should not happen with dynamic atlases): degrade to the
    // closest size we already have rather than returning a bad pointer.
    const SizedFont* best = nullptr;
    for (const SizedFont& entry : s_fonts) {
        if (best == nullptr || std::abs(entry.key - key) < std::abs(best->key - key)) best = &entry;
    }
    return best ? best->font : nullptr;
}

unsigned generation() { return s_generation; }

} // namespace UIFonts
