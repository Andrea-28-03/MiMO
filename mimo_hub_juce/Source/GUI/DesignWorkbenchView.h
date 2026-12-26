#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/MimoModSchema.h"
#include "CanvasGraph.h"

namespace mimo
{

class MainComponent;
struct CatalogItem;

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
    bool inspectorOnHand = false;
    int handPreviewPose = 1;
    int activeHandSlider = -1;
    bool handPreviewDarkBg = true;
    bool newModPickerOpen = false;

    // Sidebar sinistra unificata con STUDIO (4 macro-sezioni + custom + sottocartelle + ricerca)
    bool leftSecOpen[5] = { true, true, false, false, true };
    juce::StringArray leftOpenSubFolders;
    juce::String leftSearchQuery;
    bool leftSearchFocused = false;

    // Cronologia Undo / Redo & Clipboard widget
    std::vector<mimo::data::MimoModManifest> undoStack;
    std::vector<mimo::data::MimoModManifest> redoStack;
    bool dragSnapshotPushed = false;

    bool hasClipboardWidget = false;
    mimo::data::MimoLayoutWidget clipboardWidget;
    bool clipboardHasParam = false;
    mimo::data::MimoParamSpec clipboardParam;
    bool clipboardWasRockPiMacro = false;

    // Guard-rail perdita modifiche (dirty state) & verifica Ripristina Default
    bool pendingDiscardConfirm = false;
    int pendingLoadIdx = -1;
    juce::String pendingLoadModId;
    bool pendingResetConfirm = false;

    // Scroll colonne laterali
    float leftScrollY = 0.0f;
    float rightScrollY = 0.0f;

    // Drag/Resize su griglia modulare nel banco centrale
    bool draggingWidget = false;
    bool resizingWidget = false;
    juce::Point<float> dragAnchorOffset;
    int dragOrigX = 0;
    int dragOrigY = 0;
    int dragOrigW = 0;
    int dragOrigH = 0;
    int swapPrevX = 0;
    int swapPrevY = 0;

    // Griglia precisa & consigli visivi di allineamento / snap
    int gridStepPx = 16;
    bool snapToCenter = true;
    bool snapToElements = true;
    bool showGuideV = false;
    float guideVLocalX = 0.0f;
    juce::String guideVLabel;
    bool showGuideH = false;
    float guideHLocalY = 0.0f;
    juce::String guideHLabel;
    int swapHintWidgetIdx = -1;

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

    // Nodo di anteprima Studio 1:1 sincronizzato con currentManifest
    CanvasNode previewNode;
    bool hasPreviewNode = false;
    bool renderPreviewNodeOverride = false;
    juce::String previewNodeSourceId;
    bool previewNodeExpert = false;
};

class DesignWorkbenchView
{
public:
    static DesignWorkbenchState& getState(MainComponent& comp) noexcept;
    static const DesignWorkbenchState& getState(const MainComponent& comp) noexcept;
    static const std::vector<CatalogItem>& getInstrumentCatalog(const MainComponent& comp) noexcept;
    static const std::vector<CatalogItem>& getEffectCatalog(const MainComponent& comp) noexcept;
    static const std::vector<CatalogItem>& getUtilityCatalog(const MainComponent& comp) noexcept;
    static bool isDarkMode(const MainComponent& comp) noexcept;
    static void setBanner(MainComponent& comp, const juce::String& text, bool isError);
    static bool saveCurrentManifest(MainComponent& comp);

    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseMove(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseUp(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseWheel(MainComponent& comp, const juce::Point<float>& pt, float deltaY);
    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);
};

} // namespace mimo
