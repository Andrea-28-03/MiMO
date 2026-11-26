#include "SamplerModuleUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/SampleBufferCache.h"

namespace mimo
{

namespace
{
struct SamplerLayout
{
    juce::Rectangle<float> modeBtn;
    juce::Rectangle<float> revBtn;
    juce::Rectangle<float> loopBtn;
    juce::Rectangle<float> recBtn;
    juce::Rectangle<float> waveBox;
    juce::Rectangle<float> relinkBtn;
};

SamplerLayout computeLayout(const juce::Rectangle<float>& box) noexcept
{
    SamplerLayout L;
    const float topY = box.getY() + 44.0f;
    L.modeBtn = { box.getX() + 14.0f, topY, 74.0f, 20.0f };
    L.revBtn  = { L.modeBtn.getRight() + 5.0f, topY, 38.0f, 20.0f };
    L.loopBtn = { L.revBtn.getRight() + 5.0f, topY, 44.0f, 20.0f };
    L.recBtn  = { box.getRight() - 62.0f, topY, 48.0f, 20.0f };
    L.waveBox = { box.getX() + 14.0f, topY + 26.0f, box.getWidth() - 28.0f, 56.0f };
    L.relinkBtn = { L.waveBox.getRight() - 78.0f, L.waveBox.getCentreY() - 11.0f, 70.0f, 22.0f };
    return L;
}

float findParamNorm(const CanvasNode& node, const juce::String& key, float fallback) noexcept
{
    for (const auto& p : node.directParams)
        if (p.key == key)
            return p.getNormalized();
    return fallback;
}
} // namespace

bool SamplerModuleUi::isSingleSamplerId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("ins-single-sampler");
}

void SamplerModuleUi::paintSingleSamplerNode(juce::Graphics& g,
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
               static_cast<int>(box.getWidth() - 62), 18, juce::Justification::centredLeft, true);

    const auto* sample = node.sampleFilePath.isNotEmpty()
        ? mimo::audio::SampleBufferCache::instance().findCached(node.sampleFilePath)
        : nullptr;
    const bool isMissing = (sample != nullptr && sample->isMissing)
        || (node.sampleFilePath.isNotEmpty() && !node.sampleFilePath.startsWith("rec://")
            && !juce::File(node.sampleFilePath).existsAsFile());

    juce::String sub = "Trascina .wav/.mp3/.flac qui";
    if (sample != nullptr && !sample->isMissing)
        sub = sample->fileName;
    else if (node.sampleFilePath.isNotEmpty())
        sub = node.sampleFilePath.fromLastOccurrenceOf("\\", false, false).fromLastOccurrenceOf("/", false, false);

    g.setColour(isMissing ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.0f, isMissing ? juce::Font::bold : juce::Font::plain));
    g.drawText(sub, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
               static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

    const auto L = computeLayout(box);
    const bool isMel = (node.samplerMode == 1);
    MiMOLookAndFeel::drawSketchBox(g, L.modeBtn, seed + 10, node.crayonColour, isMel ? 0.42f : 0.22f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(isMel ? "Melodia" : "Colpo", L.modeBtn.toNearestInt(), juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, L.revBtn, seed + 11, node.samplerReverse ? node.crayonColour : MiMOLookAndFeel::paperBg,
                                   node.samplerReverse ? 0.45f : 0.65f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("REV", L.revBtn.toNearestInt(), juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, L.loopBtn, seed + 12, node.samplerLoop ? node.crayonColour : MiMOLookAndFeel::paperBg,
                                   node.samplerLoop ? 0.45f : 0.65f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("LOOP", L.loopBtn.toNearestInt(), juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, L.recBtn, seed + 13,
                                   node.samplerRecording ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg,
                                   node.samplerRecording ? 0.85f : 0.65f);
    g.setColour(node.samplerRecording ? juce::Colours::white : MiMOLookAndFeel::crayonCherry);
    g.drawText(node.samplerRecording ? "STOP" : juce::String::fromUTF8("\xe2\x97\x8f REC"), L.recBtn.toNearestInt(), juce::Justification::centred);

    // Waveform box
    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(L.waveBox, 6.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawRoundedRectangle(L.waveBox, 6.0f, 1.1f);

    if (isMissing)
    {
        g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.18f));
        g.fillRoundedRectangle(L.waveBox, 6.0f);
        g.setColour(MiMOLookAndFeel::crayonCherry);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("File Mancante", static_cast<int>(L.waveBox.getX() + 8), static_cast<int>(L.waveBox.getY()),
                   static_cast<int>(L.waveBox.getWidth() - 90), static_cast<int>(L.waveBox.getHeight()),
                   juce::Justification::centredLeft, true);
        MiMOLookAndFeel::drawSketchBox(g, L.relinkBtn, seed + 20, MiMOLookAndFeel::crayonOchre, 0.55f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("Ricollega", L.relinkBtn.toNearestInt(), juce::Justification::centred);
    }
    else if (sample != nullptr && !sample->waveformPeaks.empty())
    {
        const float startN = findParamNorm(node, "start", 0.0f);
        const float endN   = std::max(startN + 0.02f, findParamNorm(node, "end", 1.0f));
        const float x0 = L.waveBox.getX() + 4.0f;
        const float w  = L.waveBox.getWidth() - 8.0f;
        const float cy = L.waveBox.getCentreY();
        const float maxH = (L.waveBox.getHeight() - 10.0f) * 0.5f;
        const int nBins = static_cast<int>(sample->waveformPeaks.size());
        const float barW = w / static_cast<float>(nBins);

        for (int i = 0; i < nBins; ++i)
        {
            const float normPos = static_cast<float>(i) / static_cast<float>(nBins);
            const bool insideTrim = (normPos >= startN && normPos <= endN);
            g.setColour(insideTrim ? node.crayonColour : MiMOLookAndFeel::inkMuted.withAlpha(0.32f));
            const float amp = std::max(0.08f, sample->waveformPeaks[static_cast<size_t>(i)]) * maxH;
            g.fillRoundedRectangle(x0 + static_cast<float>(i) * barW, cy - amp, std::max(1.5f, barW - 1.0f), amp * 2.0f, 1.0f);
        }

        const float sx = x0 + startN * w;
        const float ex = x0 + endN * w;
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawLine(sx, L.waveBox.getY() + 2.0f, sx, L.waveBox.getBottom() - 2.0f, 1.6f);
        g.drawLine(ex, L.waveBox.getY() + 2.0f, ex, L.waveBox.getBottom() - 2.0f, 1.6f);
    }
    else
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(juce::String::fromUTF8("Clicca per caricare o usa \xe2\x97\x8f REC"), L.waveBox.toNearestInt(), juce::Justification::centred);
    }

    // Knobs via collectCanvasKnobs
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

bool SamplerModuleUi::handleMouseDown(MainComponent& comp,
                                      CanvasNode& node,
                                      const juce::Point<float>& worldPt)
{
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const auto L = computeLayout(box);

    if (L.modeBtn.contains(worldPt))
    {
        node.samplerMode = (node.samplerMode == 0) ? 1 : 0;
        comp.syncAudioRoutes();
        comp.repaint();
        return true;
    }
    if (L.revBtn.contains(worldPt))
    {
        node.samplerReverse = !node.samplerReverse;
        comp.syncAudioRoutes();
        comp.repaint();
        return true;
    }
    if (L.loopBtn.contains(worldPt))
    {
        node.samplerLoop = !node.samplerLoop;
        comp.syncAudioRoutes();
        comp.repaint();
        return true;
    }
    if (L.recBtn.contains(worldPt))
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
    if (L.waveBox.contains(worldPt) || L.relinkBtn.contains(worldPt))
    {
        const juce::String targetId = node.id;
        auto chooser = std::make_shared<juce::FileChooser>(
            "Seleziona un campione audio (.wav, .mp3, .flac, .ogg)",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
            "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [&comp, chooser, targetId](const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (!f.existsAsFile())
                return;
            for (auto& n : comp.nodes)
            {
                if (n.id == targetId)
                {
                    n.sampleFilePath = f.getFullPathName();
                    mimo::audio::SampleBufferCache::instance().requestLoadAsync(n.sampleFilePath);
                    comp.syncAudioRoutes();
                    comp.repaint();
                    break;
                }
            }
        });
        return true;
    }
    return false;
}

} // namespace mimo
