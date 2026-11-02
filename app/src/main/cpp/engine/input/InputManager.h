#pragma once
#include "engine/input/IScrollable.h"

/**
 * InputManager  (Global Singleton)
 * ─────────────────────────────────
 * Single entry point for all scroll input coming from JNI.
 *
 * How it works
 * ────────────
 * 1. JNI receives a scroll event from Android → calls InputManager::dispatchScroll(dy)
 * 2. InputManager forwards it to whatever IScrollable is currently active.
 * 3. Screens/popups register themselves by calling setScrollTarget() when
 *    they become active, and call clearScrollTarget() (or let the next
 *    screen overwrite them) when they close.
 *
 * Adding a new scrollable screen:
 *    class MyScreen : public IScrollable {
 *        void onScroll(float dy) override { ... }
 *    };
 *    // In MyScreen::show():
 *    InputManager::getInstance().setScrollTarget(this);
 *
 * That's it — zero engine changes required.
 */
class InputManager {
public:
    // ── Singleton access ──────────────────────────────────────────────────
    static InputManager& getInstance();

    // Non-copyable / non-movable singleton
    InputManager(const InputManager&)            = delete;
    InputManager& operator=(const InputManager&) = delete;

    // ── Scroll target management ──────────────────────────────────────────

    /**
     * Register the active scroll target.
     * Call this when a screen or popup becomes active.
     * Overwrites any previously registered target (only 1 active at a time).
     */
    void setScrollTarget(IScrollable* target);

    /**
     * Deregister the current scroll target.
     * Call this when a screen or popup is hidden / closed.
     * Safe to call even when no target is registered.
     */
    void clearScrollTarget();

    /**
     * Returns the currently active scroll target, or nullptr if none.
     * Useful for querying whether scroll events would be consumed.
     */
    IScrollable* getScrollTarget() const { return _scrollTarget; }

    // ── Input dispatch ────────────────────────────────────────────────────

    /**
     * Forward a scroll delta to the active target.
     * Called exclusively from JNI — no other code should call this.
     *
     * @param dy  Raw pixel delta (positive = scroll up / content moves down).
     */
    void dispatchScroll(float dy);

private:
    InputManager() = default;   // Private — use getInstance()

    IScrollable* _scrollTarget = nullptr;
};
