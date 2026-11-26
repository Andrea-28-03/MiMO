#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "CanvasGraph.h"
#include <memory>
#include <vector>

namespace mimo::dsp
{
class Vst3BridgeProcessor;
}

namespace mimo
{

// ============================================================================
// Finestra flottante sicura per la GUI originale del plugin VST3 (non bloccante)
// ============================================================================
class PluginEditorWindow final : public juce::DocumentWindow
{
public:
    PluginEditorWindow(const juce::String& nodeIdIn,
                       const juce::String& pluginTitle,
                       mimo::dsp::Vst3BridgeProcessor& bridgeProc,
                       juce::AudioProcessorEditor* nativeEditor,
                       std::function<void(const juce::String&)> onClosed);
    ~PluginEditorWindow() override;

    void closeButtonPressed() override;
    bool keyPressed(const juce::KeyPress& key) override;

    const juce::String& getNodeId() const noexcept { return nodeId; }
    void refreshBannerState();

private:
    class ContainerComponent;

    juce::String nodeId;
    std::function<void(const juce::String&)> onClosedCallback;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditorWindow)
};

// ============================================================================
// Gestore centrale delle finestre VST3 aperte (garantisce chiusura pre-unload)
// ============================================================================
class PluginEditorWindowManager
{
public:
    static PluginEditorWindowManager& instance();
    static void shutdown();

    bool openOrFocusEditor(const juce::String& nodeId,
                           const juce::String& title,
                           mimo::dsp::Vst3BridgeProcessor* bridge);
    void closeEditorForNode(const juce::String& nodeId);
    void closeOrphanedEditors(const std::vector<CanvasNode>& activeNodes);
    void closeAllEditors();
    void refreshAllBanners();
    bool isEditorOpenForNode(const juce::String& nodeId) const;

private:
    friend struct std::default_delete<PluginEditorWindowManager>;
    PluginEditorWindowManager() = default;
    ~PluginEditorWindowManager() = default;

    static std::unique_ptr<PluginEditorWindowManager> singletonInstance;
    std::vector<std::unique_ptr<PluginEditorWindow>> windows;
};

} // namespace mimo
