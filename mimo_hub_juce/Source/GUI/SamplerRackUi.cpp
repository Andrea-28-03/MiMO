#include "SamplerRackUi.h"
#include "MainComponent.h"
#include "InputChipWidget.h"
#include "CanvasRenderer.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/SampleBufferCache.h"

namespace mimo
{

void SamplerRackUi::pickAudioFile(MainComponent& comp, const juce::String& nodeId, int padIdx)
{
    auto chooser = std::make_shared<juce::FileChooser>(
        "Seleziona file audio (.wav, .mp3, .flac, .ogg)",
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
        "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [&comp, chooser, nodeId, padIdx](const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (!f.existsAsFile())
            return;
        for (auto& n : comp.nodes)
        {
            if (n.id != nodeId)
                continue;
            const juce::String path = f.getFullPathName();
            if (padIdx >= 0 && padIdx < 8)
                n.padSamplePaths[static_cast<size_t>(padIdx)] = path;
            else
                n.sampleFilePath = path;
            mimo::audio::SampleBufferCache::instance().requestLoadAsync(path);
            comp.syncAudioRoutes();
            comp.repaint();
            break;
        }
    });
}

bool SamplerRackUi::isPadRackId(const juce::String& id) noexcept       { return id.startsWithIgnoreCase("ins-pad-rack"); }
bool SamplerRackUi::isBeatSlicerId(const juce::String& id) noexcept    { return id.startsWithIgnoreCase("ins-beat-slicer"); }
bool SamplerRackUi::isGranularCloudId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("ins-granular-cloud"); }
bool SamplerRackUi::isHandledId(const juce::String& id) noexcept
{
    return isPadRackId(id) || isBeatSlicerId(id) || isGranularCloudId(id);
}

void SamplerRackUi::paintIfHandled(juce::Graphics& g,
                                   MainComponent& comp,
                                   const CanvasNode& node,
                                   const juce::Rectangle<float>& box,
                                   int seed,
                                   bool isNodeSelected,
                                   juce::Colour glow)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::Instrument, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);
    CanvasRenderer::drawMuteLed(g, box.getX() + 15.0f, box.getY() + 17.0f, node.isBypassed, seed);

    juce::Rectangle<float> closeBtn(box.getRight() - 24.0f, box.getY() + 8.0f, 17.0f, 17.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 7),
               static_cast<int>(box.getWidth() - 160), 18, juce::Justification::centredLeft, true);

    if (!isPadRackId(node.id))
    {
        const juce::Rectangle<float> micChip(box.getRight() - 132.0f, box.getY() + 8.0f, 102.0f, 18.0f);
        InputChipWidget::paintMicChip(g, comp, micChip, seed + 77);
    }

    if (isPadRackId(node.id))
    {
        const int padCount = (node.samplerSliceCount >= 8) ? 8 : 4;
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(juce::String(padCount) + " Pad per Piezo P1 & MIDI",
                   static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 120), 14, juce::Justification::centredLeft, true);

        juce::Rectangle<float> countBtn(box.getRight() - 88.0f, box.getY() + 42.0f, 74.0f, 19.0f);
        MiMOLookAndFeel::drawSketchBox(g, countBtn, seed + 5, node.crayonColour, 0.30f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(padCount == 8 ? "8 PAD" : "4 PAD", countBtn.toNearestInt(), juce::Justification::centred);

        const int cols = 4;
        const int rows = (padCount == 8) ? 2 : 1;
        const float gridTop = box.getY() + 68.0f;
        const float gridH = (padCount == 8) ? 164.0f : 120.0f;
        const float gap = 6.0f;
        const float cellW = (box.getWidth() - 36.0f - gap * 3.0f) / 4.0f;
        const float cellH = (gridH - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows);

        for (int i = 0; i < padCount; ++i)
        {
            const int r = i / cols;
            const int c = i % cols;
            const juce::Rectangle<float> padR(box.getX() + 22.0f + static_cast<float>(c) * (cellW + gap),
                                              gridTop + static_cast<float>(r) * (cellH + gap),
                                              cellW, cellH);
            const auto& pPath = node.padSamplePaths[static_cast<size_t>(i)];
            const bool loaded = pPath.isNotEmpty();
            MiMOLookAndFeel::drawSketchBox(g, padR, seed + 20 + i, loaded ? node.crayonColour : MiMOLookAndFeel::paperBg,
                                           loaded ? 0.38f : 0.72f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("P" + juce::String(i + 1), padR.reduced(3.0f).removeFromTop(18.0f).toNearestInt(), juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(8.5f, juce::Font::plain));
            const juce::String nm = loaded ? juce::File(pPath).getFileNameWithoutExtension() : "Carica";
            g.drawText(nm, padR.reduced(4.0f, 6.0f).toNearestInt(), juce::Justification::centredBottom, true);
        }
        return;
    }

    // Beat Slicer & Granular Cloud share top controls + waveform + bottom knobs
    const juce::String sub = node.sampleFilePath.isNotEmpty()
        ? juce::File(node.sampleFilePath).getFileName()
        : "Clicca box onda o usa REC";
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    g.drawText(sub, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
               static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

    const juce::Rectangle<float> optBtn(box.getX() + 14.0f, box.getY() + 44.0f, 92.0f, 20.0f);
    const juce::Rectangle<float> recBtn(box.getRight() - 64.0f, box.getY() + 44.0f, 50.0f, 20.0f);
    const juce::Rectangle<float> waveBox(box.getX() + 14.0f, box.getY() + 70.0f, box.getWidth() - 28.0f, 56.0f);

    if (isBeatSlicerId(node.id))
    {
        const int slices = juce::jlimit(4, 16, node.samplerSliceCount > 0 ? node.samplerSliceCount : 8);
        MiMOLookAndFeel::drawSketchBox(g, optBtn, seed + 10, node.crayonColour, 0.30f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(juce::String(slices) + " Fette BPM", optBtn.toNearestInt(), juce::Justification::centred);
    }
    else
    {
        MiMOLookAndFeel::drawSketchBox(g, optBtn, seed + 10, node.granularFreeze ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                       node.granularFreeze ? 0.55f : 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(node.granularFreeze ? "FREEZE ON" : "Freeze", optBtn.toNearestInt(), juce::Justification::centred);
    }

    MiMOLookAndFeel::drawSketchBox(g, recBtn, seed + 13,
                                   node.samplerRecording ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg,
                                   node.samplerRecording ? 0.85f : 0.65f);
    g.setColour(node.samplerRecording ? juce::Colours::white : MiMOLookAndFeel::crayonCherry);
    g.drawText(node.samplerRecording ? "STOP" : juce::String::fromUTF8("\xe2\x97\x8f REC"), recBtn.toNearestInt(), juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(waveBox, 6.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawRoundedRectangle(waveBox, 6.0f, 1.1f);

    const auto* sample = node.sampleFilePath.isNotEmpty()
        ? mimo::audio::SampleBufferCache::instance().findCached(node.sampleFilePath)
        : nullptr;
    if (sample != nullptr && !sample->waveformPeaks.empty())
    {
        const float x0 = waveBox.getX() + 4.0f;
        const float w  = waveBox.getWidth() - 8.0f;
        const float cy = waveBox.getCentreY();
        const float maxH = (waveBox.getHeight() - 10.0f) * 0.5f;
        const int nBins = static_cast<int>(sample->waveformPeaks.size());
        const float barW = w / static_cast<float>(nBins);
        g.setColour(node.crayonColour);
        for (int i = 0; i < nBins; ++i)
        {
            const float amp = std::max(0.08f, sample->waveformPeaks[static_cast<size_t>(i)]) * maxH;
            g.fillRoundedRectangle(x0 + static_cast<float>(i) * barW, cy - amp, std::max(1.5f, barW - 1.0f), amp * 2.0f, 1.0f);
        }

        if (isBeatSlicerId(node.id))
        {
            const int slices = juce::jlimit(4, 16, node.samplerSliceCount > 0 ? node.samplerSliceCount : 8);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.55f));
            for (int s = 1; s < slices; ++s)
            {
                const float sx = x0 + (static_cast<float>(s) / static_cast<float>(slices)) * w;
                g.drawLine(sx, waveBox.getY() + 3.0f, sx, waveBox.getBottom() - 3.0f, 1.0f);
            }
        }
    }
    else
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText(juce::String::fromUTF8("Clicca per caricare o usa \xe2\x97\x8f REC"), waveBox.toNearestInt(), juce::Justification::centred);
    }

    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.nodeId != node.id) continue;
        for (const auto& p : node.directParams)
        {
            if (p.key != kh.paramKey) continue;
            MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), node.crayonColour,
                                            p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
            break;
        }
    }
}

bool SamplerRackUi::handleMouseDownIfHandled(MainComponent& comp,
                                             CanvasNode& node,
                                             const juce::Point<float>& worldPt)
{
    if (!isHandledId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    if (isPadRackId(node.id))
    {
        const int padCount = (node.samplerSliceCount >= 8) ? 8 : 4;
        const juce::Rectangle<float> countBtn(box.getRight() - 88.0f, box.getY() + 42.0f, 74.0f, 19.0f);
        if (countBtn.contains(worldPt))
        {
            node.samplerSliceCount = (padCount == 8) ? 4 : 8;
            comp.syncAudioRoutes();
            comp.repaint();
            return true;
        }

        const int cols = 4;
        const int rows = (padCount == 8) ? 2 : 1;
        const float gridTop = box.getY() + 68.0f;
        const float gridH = (padCount == 8) ? 164.0f : 120.0f;
        const float gap = 6.0f;
        const float cellW = (box.getWidth() - 36.0f - gap * 3.0f) / 4.0f;
        const float cellH = (gridH - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows);

        for (int i = 0; i < padCount; ++i)
        {
            const int r = i / cols;
            const int c = i % cols;
            const juce::Rectangle<float> padR(box.getX() + 22.0f + static_cast<float>(c) * (cellW + gap),
                                              gridTop + static_cast<float>(r) * (cellH + gap),
                                              cellW, cellH);
            if (padR.contains(worldPt))
            {
                if (node.padSamplePaths[static_cast<size_t>(i)].isEmpty())
                    pickAudioFile(comp, node.id, i);
                else
                    comp.audioEngine.triggerInstrument(node.id, i, 0.95f);
                return true;
            }
        }
        return false;
    }

    const juce::Rectangle<float> micChip(box.getRight() - 132.0f, box.getY() + 8.0f, 102.0f, 18.0f);
    if (InputChipWidget::handleMicChipClick(comp, micChip, worldPt))
        return true;

    const juce::Rectangle<float> optBtn(box.getX() + 14.0f, box.getY() + 44.0f, 92.0f, 20.0f);
    const juce::Rectangle<float> recBtn(box.getRight() - 64.0f, box.getY() + 44.0f, 50.0f, 20.0f);
    const juce::Rectangle<float> waveBox(box.getX() + 14.0f, box.getY() + 70.0f, box.getWidth() - 28.0f, 56.0f);

    if (optBtn.contains(worldPt))
    {
        if (isBeatSlicerId(node.id))
        {
            const int cur = node.samplerSliceCount;
            node.samplerSliceCount = (cur == 4) ? 8 : ((cur == 8) ? 16 : 4);
        }
        else
        {
            node.granularFreeze = !node.granularFreeze;
        }
        comp.syncAudioRoutes();
        comp.repaint();
        return true;
    }

    if (recBtn.contains(worldPt))
    {
        if (!node.samplerRecording)
        {
            node.samplerRecording = true;
            node.samplerRecStartIdx = comp.audioEngine.getMicRingWriteIndex();
        }
        else
        {
            node.samplerRecording = false;
            const juce::String recKey = "rec://" + node.id + "-" + juce::String(juce::Time::getMillisecondCounter());
            comp.audioEngine.captureMicRingSnippet(node.samplerRecStartIdx, recKey);
            node.sampleFilePath = recKey;
            comp.syncAudioRoutes();
        }
        comp.repaint();
        return true;
    }

    if (waveBox.contains(worldPt))
    {
        pickAudioFile(comp, node.id);
        return true;
    }
    return false;
}

} // namespace mimo
