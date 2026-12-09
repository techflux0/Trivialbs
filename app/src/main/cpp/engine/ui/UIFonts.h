//
// UIFonts - the ONE place that decides which font and which size ImGui text uses.
//
// Why this exists
// ---------------
// Before this module every popup created its own fonts with AddFontDefault().
// That caused three problems that showed up as "sometimes zoomed, sometimes tiny":
//   1. Fonts[0] (the font used by every Text/AddText call that does not push a
//      font) was whichever popup happened to initialise first, so un-styled
//      text was 35px in one session and 20px in the next.
//   2. Cached ImFont* pointers outlived the ImGui context (surface re-created,
//      app resumed) and pointed into a destroyed atlas.
//   3. Scale was derived from a View size that could still be 0 when the GL
//      surface was created, so the whole UI ran at scale 1.0 on some launches.
//
// How it works
// ------------
//   * One embedded face (Roboto Bold) is decompressed once and shared by every
//     size, so memory cost is one copy of the TTF no matter how many sizes.
//   * Sizes are expressed in DESIGN pixels, i.e. pixels on a 720px-tall screen.
//     The real size is  designPx * scale()  where scale() = shortEdge / 720.
//   * build() runs inside ImGuiManager::init() right after CreateContext(), so
//     the fonts exist before the first frame and always in the same order.
//     Fonts[0] is always body(), so default text is always body text.
//   * Nothing else may call AddFont*(). Ask for a font with get()/title()/...
//
#pragma once

#include "engine/imgui/imgui.h"

namespace UIFonts {

// Reference resolution the design sizes are authored for (short screen edge).
constexpr float kReferenceShortEdge = 720.f;

// Semantic sizes, in design pixels. Matches the sizes the popups used before.
constexpr float kCaption = 16.f;   // fine print, timers, hints
constexpr float kButton  = 20.f;   // button labels
constexpr float kBody    = 24.f;   // paragraph / row text (also the default font)
constexpr float kHeading = 28.f;   // settings rows, sub-titles
constexpr float kSubtitle= 34.f;   // settings title
constexpr float kTitle   = 35.f;   // popup titles
constexpr float kDisplay = 52.f;   // big numbers, "LEVEL UP"

// Build every standard size for the CURRENT ImGui context. Safe to call more
// than once; it is a no-op when the context already has its fonts.
void build();

// Forget all font pointers. Call right before ImGui::DestroyContext().
void release();

// Recompute the UI scale for a new surface size and apply it to ImGui style.
void setScreen(float width, float height);

// Physical pixels per design pixel for the current surface (never 0).
float scale();

// designPx * scale(). Use for explicit-size drawing such as AddText(font, px, ...).
float px(float designPx);

// Font object for a design size. Standard sizes are pre-built; any other size is
// created on first use and cached. Never returns a dangling pointer: the cache is
// rebuilt whenever the ImGui context changes. May return nullptr only when there
// is no ImGui context at all (PushFont(nullptr, 0) then keeps the current font).
ImFont* get(float designPx);

inline ImFont* caption()  { return get(kCaption);  }
inline ImFont* button()   { return get(kButton);   }
inline ImFont* body()     { return get(kBody);     }
inline ImFont* heading()  { return get(kHeading);  }
inline ImFont* subtitle() { return get(kSubtitle); }
inline ImFont* title()    { return get(kTitle);    }
inline ImFont* display()  { return get(kDisplay);  }

// Increments every time build() creates a fresh set of fonts. Callers that cache
// ImFont* across frames can compare this to know when to refresh.
unsigned generation();

// RAII helper:  { UIFonts::Scope s(UIFonts::title()); ImGui::Text(...); }
struct Scope {
    explicit Scope(ImFont* font) {
        ImGui::PushFont(font, font ? font->LegacySize : 0.0f);
    }
    ~Scope() { ImGui::PopFont(); }
    Scope(const Scope&)            = delete;
    Scope& operator=(const Scope&) = delete;
};

} // namespace UIFonts
