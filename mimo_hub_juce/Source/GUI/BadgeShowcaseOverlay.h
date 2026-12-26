#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/BadgeProgressStore.h"
#include <array>
#include <vector>

namespace mimo
{

class MainComponent;

struct ConfettiRibbon
{
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float rot = 0.0f;
    float vrot = 0.0f;
    float w = 10.0f;
    float h = 22.0f;
    float flipPhase = 0.0f;
    float flipSpeed = 6.0f;
    float life = 0.0f;
    float maxLife = 2.6f;
    juce::Colour colour;
};

struct BadgeShowcaseState
{
    bool isOpen = false;
    bool resetTutorialArmed = false;
    int hoveredBadgeIdx = -1;
    int hoveredActionIdx = -1;
    juce::Point<float> lastMouse { -1.0f, -1.0f };

    // Celebrazione non bloccante allo sblocco di una spilla
    bool celebrating = false;
    mimo::data::BadgeId celebratingBadge = mimo::data::BadgeId::Manifesto;
    float celebrateTimer = 0.0f;
    float celebrateDuration = 3.4f;
    std::vector<ConfettiRibbon> ribbons;

    // Override opzionale PNG 3D in Resources/Badges/<key>.png
    std::array<juce::Image, 6> customPngs;
    std::array<bool, 6> customLoaded { false, false, false, false, false, false };
};

class BadgeShowcaseOverlay
{
public:
    static void open(MainComponent& comp);
    static void close(MainComponent& comp);

    static void triggerUnlockCelebration(MainComponent& comp, mimo::data::BadgeId id);
    static bool tick(MainComponent& comp, float dt);
    static void paint(juce::Graphics& g, MainComponent& comp);

    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseMove(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);

    static void paintBadgePin3D(juce::Graphics& g,
                                BadgeShowcaseState& state,
                                mimo::data::BadgeId id,
                                juce::Rectangle<float> bounds,
                                bool unlocked,
                                juce::Point<float> mousePos,
                                float spinPhase = 0.0f);
};

} // namespace mimo
