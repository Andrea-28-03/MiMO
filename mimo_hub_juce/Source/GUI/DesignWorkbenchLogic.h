#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/MimoModSchema.h"
#include "CanvasGraph.h"
#include <vector>

namespace mimo
{

class MainComponent;

struct DesignModuleListEntry
{
    juce::String id;
    juce::String name;
    mimo::ModuleFamily family = mimo::ModuleFamily::Instrument;
    bool isNativeMimoMod = false;
    juce::String subtitle;
};

// =============================================================================
// DesignWorkbenchLogic: Motore Dati, Griglia 8px & Automazioni (Tab DESIGN)
// =============================================================================
class DesignWorkbenchLogic
{
public:
    static std::vector<DesignModuleListEntry> buildModuleList(const MainComponent& comp);
    static mimo::data::MimoModManifest loadOrSynthesizeManifest(const MainComponent& comp, const juce::String& modId);
    static mimo::data::MimoModManifest createTemplateManifest(mimo::ModuleFamily family);

    static juce::Point<float> computeCanvasCardSize(const mimo::data::MimoModManifest& m, bool showExpert);
    static void clampAndSnapWidget(const mimo::data::MimoModManifest& m, mimo::data::MimoLayoutWidget& w, bool showExpert);

    // Automazioni intelligenti (V4.3.3)
    static bool isRhythmic(const mimo::data::MimoModManifest& m) noexcept;
    static void setRhythmicAutomation(mimo::data::MimoModManifest& m, bool rhythmic);
    static void applyFamilyAutomation(mimo::data::MimoModManifest& m, mimo::ModuleFamily newFamily);
    static int  addWidgetWithAutomation(mimo::data::MimoModManifest& m, mimo::data::ControlWidgetKind kind);
    static void syncParamTierAutomation(mimo::data::MimoModManifest& m, const juce::String& key, mimo::data::ParamTier newTier);
    static void removeWidgetAndCleanup(mimo::data::MimoModManifest& m, int widgetIdx);

    // Prova Suono Live sicura senza allocazioni sul thread audio
    static void triggerLiveAudition(MainComponent& comp, const mimo::data::MimoModManifest& m, juce::String& outMsg, bool& outIsError);

    // V4.3.4: Salvataggio diretto su file (.mimomod), sync live STUDIO & Export Specifica AI
    static juce::File resolveSaveDirectory(const mimo::data::MimoModManifest& m);
    static bool saveManifestToProject(mimo::data::MimoModManifest& m, MainComponent& comp, juce::String& outMessage);
    static juce::String buildAiSpecPrompt(const mimo::data::MimoModManifest& m);
};

} // namespace mimo
