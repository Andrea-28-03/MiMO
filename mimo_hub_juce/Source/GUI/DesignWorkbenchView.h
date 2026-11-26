#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/MimoModSchema.h"

namespace mimo
{

class MainComponent;

enum class DesignPreviewMode
{
    StudioBasic = 0,
    StudioExpert,
    RockPi35
};

// =============================================================================
// Stato UI del tab Dock "DESIGN" (4a Tab Workbench a Griglia Vincolata)
// =============================================================================
struct DesignWorkbenchState
{
    mimo::data::MimoModManifest currentManifest;
    bool hasLoadedManifest = false;
    bool isDirty = false;

    DesignPreviewMode previewMode = DesignPreviewMode::StudioBasic;
    int selectedWidgetIdx = -1;
    int selectedCatalogIdx = -1;
    bool inspectorOnModule = true;
    bool newModPickerOpen = false;

    // Guard-rail perdita modifiche (dirty state)
    bool pendingDiscardConfirm = false;
    int pendingLoadIdx = -1;

    // Scroll colonne laterali
    float leftScrollY = 0.0f;
    float rightScrollY = 0.0f;

    // Drag/Resize su griglia 8px nel banco centrale
    bool draggingWidget = false;
    bool resizingWidget = false;
    juce::Point<float> dragAnchorOffset;
    int dragOrigX = 0;
    int dragOrigY = 0;
    int dragOrigW = 0;
    int dragOrigH = 0;

    // Editing inline campi Inspector
    juce::String editingFieldId;
    juce::String editingText;

    // Anteprima audio live
    bool isAuditioning = false;
    double auditionStopTimeSec = 0.0;

    // Banner feedback persistente/temporaneo
    juce::String feedbackText;
    bool feedbackIsError = false;
    double feedbackExpireSec = 0.0;
};

class DesignWorkbenchView
{
public:
    static DesignWorkbenchState& getState(MainComponent& comp) noexcept;
    static const DesignWorkbenchState& getState(const MainComponent& comp) noexcept;

    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseMove(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseUp(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseWheel(MainComponent& comp, const juce::Point<float>& pt, float deltaY);
    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);
};

} // namespace mimo
