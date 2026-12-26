#pragma once

#include "OnboardingModel.h"
#include <vector>

namespace mimo
{

struct CatalogItem;
struct CanvasNode;
class MainComponent;

class OnboardingController
{
public:
    static void openFirstLaunchFlow(MainComponent& comp);
    static void buildPlayableStarterGraph(MainComponent& comp);
    static void resetAndRestartTutorial(MainComponent& comp);

    static void startOrResumeChapter(MainComponent& comp, OnboardingChapter chapter, bool saveBackupIfDirty);
    static void selectChapter(MainComponent& comp, OnboardingChapter chapter);
    static void advanceSubStep(MainComponent& comp);
    static void closeTour(MainComponent& comp, bool restoreBackup);

    static void centerOnCurrentTarget(MainComponent& comp);
    static void prepareSidebarForCurrentStep(MainComponent& comp);
    static bool tick(MainComponent& comp, float dt);

    static bool isSidebarItemRecommended(const MainComponent& comp, const juce::String& catalogId) noexcept;
    static std::vector<CatalogItem> getRecommendedSidebarItems(const MainComponent& comp);

    static juce::String getPrompt5Words(const OnboardingState& st);
    static juce::String getStepExplanation(const OnboardingState& st);
    static juce::String getFamilyBadgeText(const OnboardingState& st, juce::Colour& outColour) noexcept;
    static juce::String getChapterName(OnboardingChapter ch);
    static juce::Colour getChapterColour(OnboardingChapter ch) noexcept;
    static int getSubStepCount(OnboardingChapter ch) noexcept;
    static bool isManualWireSubStep(const OnboardingState& st) noexcept;

    static void applyRecoveryFix(MainComponent& comp);

    // Hook da azioni reali nell'app
    static void notifySidebarItemDropped(MainComponent& comp, const juce::String& droppedNodeId, const CatalogItem& item);
    static void notifyNotePlayed(MainComponent& comp);
    static void notifyEffectAdded(MainComponent& comp, const juce::String& fxCatalogId);
    static void notifyManualCableDrawn(MainComponent& comp, bool isModulation);
    static void notifyParamOrSeqEdited(MainComponent& comp, const juce::String& nodeId);
    static void notifySceneTriggered(MainComponent& comp);
    static void notifyTabChanged(MainComponent& comp, ActiveTab newTab);

    static void recordProSignal(MainComponent& comp, const juce::String& reason);
    static void acceptFullModeBanner(MainComponent& comp);
    static void dismissFullModeBanner(MainComponent& comp);

private:
    static const CatalogItem* findCatalogItem(const MainComponent& comp, const juce::String& id) noexcept;
    static CanvasNode* findNodeMutable(MainComponent& comp, const juce::String& id) noexcept;
    static const CanvasNode* findNodeConst(const MainComponent& comp, const juce::String& id) noexcept;
    static juce::String resolveOrEnsureMixerId(MainComponent& comp);
    static juce::String ensureMimoCoreAndMixer(MainComponent& comp);
    static void removeNodeAndCables(MainComponent& comp, const juce::String& nodeId);
    static void evaluateCanvasReality(MainComponent& comp);

    static void completeSubStep(MainComponent& comp, OnboardingChapter ch, int subStep);
};

} // namespace mimo
