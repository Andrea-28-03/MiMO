#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/CommunityMarketplace.h"
#include <memory>

namespace mimo
{

class MainComponent;

// ============================================================================
// Stato UI del tab Dock "Community" (Profilo A: Master-Detail + Ricerca + Sync)
// ============================================================================
struct CommunityViewState
{
    mimo::data::CommunityMarketplace marketplace;
    mimo::data::CommunityFilterKind filter = mimo::data::CommunityFilterKind::All;
    mimo::data::CommunityCategory7 category7 = mimo::data::CommunityCategory7::All;
    juce::String searchQuery;
    bool searchFocused = false;
    juce::String selectedItemId;
    bool pendingRemoveConfirm = false;
    float listScrollY = 0.0f;
    float targetListScrollY = 0.0f;
    float filterAnimX = 0.0f;
    float filterAnimW = 0.0f;
    bool filterAnimInit = false;
    int hoveredCardIndex = -1;
    int hoveredFilterIndex = -1;
    juce::String hoveredControlKey;
    juce::String hoveredTip;
    juce::Rectangle<float> hoveredTipRect;
    float uiPulsePhase = 0.0f;

    juce::String feedbackBannerText;
    bool feedbackIsError = false;
    double feedbackExpireTimeSec = 0.0;

    std::unique_ptr<juce::FileChooser> activeChooser;
};

class CommunityView
{
public:
    static juce::Rectangle<float> getPanelBounds(const MainComponent& comp) noexcept;
    static juce::Rectangle<float> getFilterChipBounds(const MainComponent& comp, int filterIdx) noexcept;

    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseMove(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseWheel(MainComponent& comp, const juce::Point<float>& pt, float deltaY);
    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);

    static void openSelectedInStudioOrLive(MainComponent& comp, const mimo::data::CommunityItem& item);
    static void loadMimoPackFile(MainComponent& comp, const juce::File& mimoFile);
    static void setFeedback(MainComponent& comp, const juce::String& text, bool isError = false);
};

} // namespace mimo
