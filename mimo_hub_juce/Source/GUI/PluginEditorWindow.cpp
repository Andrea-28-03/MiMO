#include "PluginEditorWindow.h"
#include "../Audio/Modules/Plugins/Vst3BridgeProcessor.h"
#include "MiMOLookAndFeel.h"

namespace mimo
{

class PluginEditorWindow::ContainerComponent final : public juce::Component
{
public:
    ContainerComponent(mimo::dsp::Vst3BridgeProcessor& proc,
                       juce::AudioProcessorEditor* ed,
                       juce::DocumentWindow& parentWin,
                       std::function<void()> requestClose)
        : bridge(proc),
          editor(ed),
          hostWindow(parentWin),
          closeFn(std::move(requestClose))
    {
        addAndMakeVisible(learnBtn);
        addAndMakeVisible(alwaysTopBtn);
        addAndMakeVisible(closeBtn);
        addAndMakeVisible(statusLabel);

        learnBtn.setColour(juce::TextButton::buttonColourId, MiMOLookAndFeel::crayonOchre.withAlpha(0.28f));
        learnBtn.setColour(juce::TextButton::textColourOffId, MiMOLookAndFeel::fountainInk);
        alwaysTopBtn.setColour(juce::TextButton::buttonColourId, MiMOLookAndFeel::paperBg);
        alwaysTopBtn.setColour(juce::TextButton::textColourOffId, MiMOLookAndFeel::fountainInk);
        closeBtn.setColour(juce::TextButton::buttonColourId, MiMOLookAndFeel::crayonCherry.withAlpha(0.25f));
        closeBtn.setColour(juce::TextButton::textColourOffId, MiMOLookAndFeel::fountainInk);

        statusLabel.setColour(juce::Label::textColourId, MiMOLookAndFeel::fountainInk);
        statusLabel.setFont(juce::Font(12.5f, juce::Font::bold));
        statusLabel.setMinimumHorizontalScale(0.75f);

        learnBtn.onClick = [this]
        {
            if (bridge.getLearnSlot() >= 0)
            {
                bridge.setLearnSlot(-1);
                refreshState();
                return;
            }
            juce::PopupMenu menu;
            const int nMacros = juce::jlimit(1, mimo::dsp::Vst3BridgeProcessor::kMaxMacros, bridge.getMacroCount());
            menu.addSectionHeader("Learn al tocco: scegli Macro (poi muovi un controllo sotto)");
            for (int i = 0; i < nMacros; ++i)
            {
                const auto ms = bridge.getMacroUiState(i);
                menu.addItem(100 + i, "M" + juce::String(i + 1) + ": " + ms.paramName);
            }
            if (nMacros < mimo::dsp::Vst3BridgeProcessor::kMaxMacros)
            {
                menu.addSeparator();
                menu.addItem(200 + nMacros, "+ Aggiungi controllo M" + juce::String(nMacros + 1) + " e attiva Learn");
            }
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&learnBtn),
                               [safeThis = juce::Component::SafePointer<ContainerComponent>(this)](int res)
                               {
                                   if (auto* self = safeThis.getComponent())
                                   {
                                       if (res >= 100 && res < 100 + mimo::dsp::Vst3BridgeProcessor::kMaxMacros)
                                       {
                                           self->bridge.setLearnSlot(res - 100);
                                           self->refreshState();
                                       }
                                       else if (res >= 200 && res < 200 + mimo::dsp::Vst3BridgeProcessor::kMaxMacros)
                                       {
                                           const int slot = res - 200;
                                           self->bridge.setMacroCount(slot + 1);
                                           self->bridge.setLearnSlot(slot);
                                           self->refreshState();
                                       }
                                   }
                               });
        };

        alwaysTopBtn.setClickingTogglesState(true);
        alwaysTopBtn.onClick = [this]
        {
            hostWindow.setAlwaysOnTop(alwaysTopBtn.getToggleState());
            alwaysTopBtn.setColour(juce::TextButton::buttonColourId,
                                   alwaysTopBtn.getToggleState()
                                       ? MiMOLookAndFeel::crayonCyan.withAlpha(0.45f)
                                       : MiMOLookAndFeel::paperBg);
        };

        closeBtn.onClick = [this]
        {
            if (closeFn)
                closeFn();
        };

        if (editor != nullptr)
        {
            addAndMakeVisible(editor.get());
            const int ew = juce::jlimit(320, 1400, editor->getWidth() > 0 ? editor->getWidth() : 720);
            const int eh = juce::jlimit(200, 900, editor->getHeight() > 0 ? editor->getHeight() : 460);
            setSize(ew, eh + kBarHeight);
        }
        else
        {
            setSize(560, 320);
        }

        refreshState();
    }

    ~ContainerComponent() override
    {
        editor.reset();
    }

    void refreshState()
    {
        const int ls = bridge.getLearnSlot();
        if (ls >= 0)
        {
            learnBtn.setButtonText("Annulla Learn M" + juce::String(ls + 1));
            learnBtn.setColour(juce::TextButton::buttonColourId, MiMOLookAndFeel::crayonCherry.withAlpha(0.50f));
            statusLabel.setText("LEARN ATTIVO su Macro " + juce::String(ls + 1) + " - Muovi un controllo del plugin!",
                                juce::dontSendNotification);
        }
        else
        {
            learnBtn.setButtonText("Learn Macro...");
            learnBtn.setColour(juce::TextButton::buttonColourId, MiMOLookAndFeel::crayonOchre.withAlpha(0.32f));
            statusLabel.setText("GUI Originale VST3 • Usa 'Learn Macro' per mappare i pin CV di MiMO",
                                juce::dontSendNotification);
        }
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(MiMOLookAndFeel::paperBg);
        juce::Rectangle<float> bar(0.0f, 0.0f, static_cast<float>(getWidth()), static_cast<float>(kBarHeight));
        g.setColour(bridge.getLearnSlot() >= 0
                        ? MiMOLookAndFeel::crayonOchre.withAlpha(0.24f)
                        : MiMOLookAndFeel::paperCard);
        g.fillRect(bar);
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.25f));
        g.drawHorizontalLine(kBarHeight - 1, 0.0f, static_cast<float>(getWidth()));
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto bar = area.removeFromTop(kBarHeight).reduced(8, 5);
        closeBtn.setBounds(bar.removeFromRight(72));
        bar.removeFromRight(6);
        alwaysTopBtn.setBounds(bar.removeFromRight(104));
        bar.removeFromRight(6);
        learnBtn.setBounds(bar.removeFromRight(136));
        bar.removeFromRight(8);
        statusLabel.setBounds(bar);

        if (editor != nullptr)
            editor->setBounds(area);
    }

private:
    static constexpr int kBarHeight = 40;

    mimo::dsp::Vst3BridgeProcessor& bridge;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::DocumentWindow& hostWindow;
    std::function<void()> closeFn;

    juce::TextButton learnBtn { "Learn Macro..." };
    juce::TextButton alwaysTopBtn { "Sempre Sopra" };
    juce::TextButton closeBtn { "Chiudi" };
    juce::Label statusLabel;
};

PluginEditorWindow::PluginEditorWindow(const juce::String& nodeIdIn,
                                       const juce::String& pluginTitle,
                                       mimo::dsp::Vst3BridgeProcessor& bridgeProc,
                                       juce::AudioProcessorEditor* nativeEditor,
                                       std::function<void(const juce::String&)> onClosed)
    : juce::DocumentWindow("MiMO VST3 • " + pluginTitle,
                           MiMOLookAndFeel::paperBg,
                           juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton),
      nodeId(nodeIdIn),
      onClosedCallback(std::move(onClosed))
{
    setUsingNativeTitleBar(true);
    setResizable(true, false);

    auto* container = new ContainerComponent(
        bridgeProc,
        nativeEditor,
        *this,
        [this]() { closeButtonPressed(); });
    setContentOwned(container, true);

    centreWithSize(getWidth(), getHeight());
    setVisible(true);
    toFront(true);
}

PluginEditorWindow::~PluginEditorWindow()
{
    clearContentComponent();
}

void PluginEditorWindow::closeButtonPressed()
{
    const juce::String idCopy = nodeId;
    if (onClosedCallback)
        onClosedCallback(idCopy);
}

bool PluginEditorWindow::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        closeButtonPressed();
        return true;
    }
    return DocumentWindow::keyPressed(key);
}

void PluginEditorWindow::refreshBannerState()
{
    if (auto* container = dynamic_cast<ContainerComponent*>(getContentComponent()))
        container->refreshState();
}

// ============================================================================
// PluginEditorWindowManager
// ============================================================================
std::unique_ptr<PluginEditorWindowManager> PluginEditorWindowManager::singletonInstance;

PluginEditorWindowManager& PluginEditorWindowManager::instance()
{
    if (singletonInstance == nullptr)
        singletonInstance.reset(new PluginEditorWindowManager());
    return *singletonInstance;
}

void PluginEditorWindowManager::shutdown()
{
    if (singletonInstance != nullptr)
    {
        singletonInstance->closeAllEditors();
        singletonInstance.reset();
    }
}

bool PluginEditorWindowManager::openOrFocusEditor(const juce::String& nodeId,
                                                  const juce::String& title,
                                                  mimo::dsp::Vst3BridgeProcessor* bridge)
{
    if (bridge == nullptr)
        return false;

    for (auto& w : windows)
    {
        if (w != nullptr && w->getNodeId() == nodeId)
        {
            w->setVisible(true);
            w->toFront(true);
            w->refreshBannerState();
            return true;
        }
    }

    auto* nativeEditor = bridge->createNativeEditorIfSupported();
    if (nativeEditor == nullptr)
        return false;

    bridge->setBeforePluginUnloadCallback([nodeId]()
    {
        if (juce::MessageManager::getInstanceWithoutCreating() != nullptr
            && juce::MessageManager::getInstanceWithoutCreating()->isThisTheMessageThread())
        {
            PluginEditorWindowManager::instance().closeEditorForNode(nodeId);
        }
    });

    auto win = std::make_unique<PluginEditorWindow>(
        nodeId,
        title.isNotEmpty() ? title : bridge->getLoadedPluginName(),
        *bridge,
        nativeEditor,
        [](const juce::String& closingId)
        {
            juce::MessageManager::callAsync([closingId]()
            {
                PluginEditorWindowManager::instance().closeEditorForNode(closingId);
            });
        });

    windows.push_back(std::move(win));
    return true;
}

void PluginEditorWindowManager::closeEditorForNode(const juce::String& nodeId)
{
    windows.erase(std::remove_if(windows.begin(), windows.end(),
                                 [&nodeId](const std::unique_ptr<PluginEditorWindow>& w)
                                 {
                                     return w == nullptr || w->getNodeId() == nodeId;
                                 }),
                  windows.end());
}

void PluginEditorWindowManager::closeOrphanedEditors(const std::vector<CanvasNode>& activeNodes)
{
    windows.erase(std::remove_if(windows.begin(), windows.end(),
                                 [&activeNodes](const std::unique_ptr<PluginEditorWindow>& w)
                                 {
                                     if (w == nullptr) return true;
                                     for (const auto& n : activeNodes)
                                         if (n.id == w->getNodeId())
                                             return false;
                                     return true;
                                 }),
                  windows.end());
}

void PluginEditorWindowManager::closeAllEditors()
{
    windows.clear();
}

void PluginEditorWindowManager::refreshAllBanners()
{
    for (auto& w : windows)
        if (w != nullptr)
            w->refreshBannerState();
}

bool PluginEditorWindowManager::isEditorOpenForNode(const juce::String& nodeId) const
{
    for (const auto& w : windows)
        if (w != nullptr && w->getNodeId() == nodeId)
            return true;
    return false;
}

} // namespace mimo
