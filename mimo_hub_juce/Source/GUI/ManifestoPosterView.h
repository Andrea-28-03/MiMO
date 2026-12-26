#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cstdint>
#include <vector>

namespace mimo
{

class MainComponent;

enum class CrayonStyle : int
{
    DryWax = 0,
    StriatedChisel = 1,
    CreamyPastel = 2,
    FineSketch = 3
};

struct CrayonStrokeCue
{
    juce::Point<float> p0;
    juce::Point<float> p1;
    juce::Point<float> p2;
    juce::Point<float> p3;
    float width = 16.0f;
    float delay = 0.0f;
    float duration = 1.05f;
    float headT = 0.0f;
    float drawnT = 0.0f;
    CrayonStyle style = CrayonStyle::DryWax;
    juce::Colour colour;
    float baseOpacity = 0.55f;
    int seed = 0;
};

struct ManifestoPosterState
{
    bool isOpen = false;
    bool startOnboardingOnFinish = true;
    bool singlePosterMode = false;
    int onCloseStartChapter = 0; // -1 = nessuno, 0..3 = capitolo da avviare alla chiusura
    int currentPoster = 0;       // 0..3
    int hoveredPoleIdx = -1;
    int pinnedPoleIdx = -1;
    int selectedPoleIdx = 0;
    int chatChunkIdx = 0;
    float chatRevealChars = 0.0f;
    float animTime = 0.0f;
    float enterProgress = 0.0f;
    float parallaxX = 0.0f;
    float parallaxY = 0.0f;
    juce::Point<float> lastMouse { -1.0f, -1.0f };
    juce::Rectangle<float> lastLayoutBounds;

    std::vector<uint8_t> paperToothMap; // 256x256 texture carta fredda
    juce::Image crayonLayer;            // Layer incrementale 1/2 risoluzione (zero-lag)
    int crayonLayerW = 0;
    int crayonLayerH = 0;

    std::array<juce::Image, 4> posterImages;
    std::array<bool, 4> posterLoaded { false, false, false, false };
    std::array<std::vector<juce::Colour>, 4> posterPalettes;

    juce::Image cachedPosterDisplay;
    int cachedPosterIdx = -1;
    int cachedDispW = 0;
    int cachedDispH = 0;

    std::vector<CrayonStrokeCue> activeStrokes;
};

class ManifestoPosterView
{
public:
    static void open(MainComponent& comp,
                     bool startOnboardingAfter = true,
                     int startPosterIdx = 0,
                     bool singleMode = false,
                     int targetChapterOnClose = 0);
    static void close(MainComponent& comp, bool triggerOnboardingIfRequested);
    static void goToPoster(MainComponent& comp, int idx);
    static void triggerFreshCrayonStrokes(MainComponent& comp);

    static bool tick(MainComponent& comp, float dt);
    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseMove(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);
};

} // namespace mimo
