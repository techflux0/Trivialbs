#pragma once

/**
 * IScrollable
 * ───────────
 * Any UI component that wants to receive scroll input implements this
 * interface and registers itself with InputManager::setScrollTarget().
 *
 * Only ONE target is active at a time; switching screens automatically
 * changes the target — no manual scroll wiring anywhere else in the engine.
 */
class IScrollable {
public:
    virtual ~IScrollable() = default;

    /**
     * Called by InputManager when the user scrolls.
     * @param dy  Positive = finger moved up (content scrolls down).
     *            Negative = finger moved down (content scrolls up).
     *            Units are raw screen pixels as received from Android.
     */
    virtual void onScroll(float dy) = 0;
};
