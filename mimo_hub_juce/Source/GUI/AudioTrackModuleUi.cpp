#include "AudioTrackModuleUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "InputChipWidget.h"
#include "../Audio/Modules/Instruments/VocalAudioTrackNode.h"

namespace mimo
{

namespace
{
struct VocalTrackLayout
{
    juce::Rectangle<float> armBtn;
    juce::Rectangle<float> monBtn;
    juce::Rectangle<float> punchBtn;
    juce::Rectangle<float> muteBtn;
    juce::Rectangle<float> clrBtn;
    std::array<juce::Rectangle<float>, 4> takeBtns;
    juce::Rectangle<float> waveBox;
    juce::Rectangle<float> fadeInSlider;
    juce::Rectangle<float> fadeOutSlider;
    juce::Rectangle<float> gainSlider;
};

static VocalTrackLayout computeLayout(const juce::Rectangle<float>& box) noexcept
{
    VocalTrackLayout L;
    const float y1 = box.getY() + 42.0f;
    float x = box.getX() + 12.0f;
    L.armBtn   = { x, y1, 46.0f, 19.0f }; x += 50.0f;
    L.monBtn   = { x, y1, 66.0f, 19.0f }; x += 70.0f;
    L.punchBtn = { x, y1, 74.0f, 19.0f }; x += 78.0f;
    L.muteBtn  = { x, y1, 30.0f, 19.0f }; x += 34.0f;
    L.clrBtn   = { box.getRight() - 46.0f, y1, 34.0f, 19.0f };

    const float y2 = y1 + 24.0f;
    const float tw = (box.getWidth() - 24.0f - 12.0f) / 4.0f;
    for (int i = 0; i < 4; ++i)
        L.takeBtns[static_cast<size_t>(i)] = { box.getX() + 12.0f + static_cast<float>(i) * (tw + 4.0f), y2, tw, 18.0f };

    L.waveBox = { box.getX() + 12.0f, y2 + 24.0f, box.getWidth() - 24.0f, 68.0f };

    const float y3 = L.waveBox.getBottom() + 8.0f;
    const float sw = (box.getWidth() - 36.0f) / 3.0f;
    L.fadeInSlider  = { box.getX() + 12.0f, y3, sw, 18.0f };
    L.fadeOutSlider = { L.fadeInSlider.getRight() + 6.0f, y3, sw, 18.0f };
    L.gainSlider    = { L.fadeOutSlider.getRight() + 6.0f, y3, sw, 18.0f };
    return L;
}
} // namespace

dsp::VocalAudioTrackNode* AudioTrackModuleUi::findVocalTrack(MainComponent& comp, const juce::String& id)
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == id)
            return dynamic_cast<dsp::VocalAudioTrackNode*>(gn->processor.get());
    return nullptr;
}

bool AudioTrackModuleUi::isVocalTrackId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("inst-vocal-track");
}

void AudioTrackModuleUi::paintVocalTrackNode(juce::Graphics& g,
                                             MainComponent& comp,
                                             const CanvasNode& node,
                                             const juce::Rectangle<float>& box,
                                             int seed,
                                             bool isNodeSelected,
                                             juce::Colour glow)
{
    const juce::Colour instCol = MiMOLookAndFeel::familyInstrument;
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::Instrument, instCol,
                                           node.isBypassed, isNodeSelected, glow);

    // Header
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 14), static_cast<int>(box.getY() + 10),
               static_cast<int>(box.getWidth() - 150), 20, juce::Justification::centredLeft);

    const juce::Rectangle<float> micChip(box.getRight() - 134.0f, box.getY() + 10.0f, 102.0f, 18.0f);
    InputChipWidget::paintMicChip(g, comp, micChip, seed + 77);

    auto* vt = findVocalTrack(comp, node.id);
    const auto L = computeLayout(box);
    const bool armed = vt != nullptr ? vt->isRecArmed() : true;
    const bool recNow = vt != nullptr ? vt->isCurrentlyRecording() : false;
    const int mon = vt != nullptr ? vt->getMonitorMode() : 1;
    const bool punch = vt != nullptr ? vt->isPunchEnabled() : false;
    const bool muted = vt != nullptr ? vt->getMuted() : false;
    const int actTake = vt != nullptr ? vt->getActiveTake() : 0;

    auto drawBtn = [&](const juce::Rectangle<float>& r, const juce::String& txt, juce::Colour col, float alpha, int sOff)
    {
        MiMOLookAndFeel::drawSketchBox(g, r, seed + sOff, col, alpha);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(txt, r.toNearestInt(), juce::Justification::centred);
    };

    drawBtn(L.armBtn, recNow ? "REC" : (armed ? "ARM" : "SAFE"),
            recNow ? juce::Colour(0xFFE53935) : (armed ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg),
            recNow ? 0.95f : (armed ? 0.65f : 0.45f), 1);

    static const char* kMonNames[3] = { "MON:OFF", "MON:AUTO", "MON:DIR" };
    drawBtn(L.monBtn, kMonNames[juce::jlimit(0, 2, mon)],
            mon > 0 ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg, mon > 0 ? 0.55f : 0.45f, 2);

    const juce::String punchTxt = vt != nullptr
        ? ("PUNCH B" + juce::String(vt->getPunchStartBar()) + "-" + juce::String(vt->getPunchEndBar()))
        : "PUNCH";
    drawBtn(L.punchBtn, punchTxt, punch ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg, punch ? 0.72f : 0.45f, 3);
    drawBtn(L.muteBtn, "M", muted ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg, muted ? 0.80f : 0.45f, 4);
    drawBtn(L.clrBtn, "CLR", MiMOLookAndFeel::paperBg, 0.55f, 5);

    for (int t = 0; t < 4; ++t)
    {
        const bool hasAudio = vt != nullptr && vt->getTakeLengthSamples(t) > 0;
        const bool isAct = (t == actTake);
        const juce::Colour tc = isAct ? instCol : (hasAudio ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg);
        drawBtn(L.takeBtns[static_cast<size_t>(t)], "Take " + juce::String(t + 1) + (hasAudio ? " *" : ""),
                tc, isAct ? 0.80f : (hasAudio ? 0.48f : 0.35f), 10 + t);
    }

    // Waveform box synced to bars
    g.setColour(juce::Colour(0xFF141820));
    g.fillRoundedRectangle(L.waveBox, 6.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.6f));
    g.drawRoundedRectangle(L.waveBox, 6.0f, 1.0f);

    constexpr int kBins = 64;
    float peaks[kBins] {};
    if (vt != nullptr)
        vt->getWaveformPreview(peaks, kBins);

    const float binW = L.waveBox.getWidth() / static_cast<float>(kBins);
    const float midY = L.waveBox.getCentreY();
    const float maxH = L.waveBox.getHeight() * 0.44f;

    // Bar grid lines
    for (int b = 1; b < 4; ++b)
    {
        const float bx = L.waveBox.getX() + L.waveBox.getWidth() * (static_cast<float>(b) / 4.0f);
        g.setColour(juce::Colours::white.withAlpha(0.10f));
        g.drawLine(bx, L.waveBox.getY(), bx, L.waveBox.getBottom(), 1.0f);
    }

    for (int i = 0; i < kBins; ++i)
    {
        const float h = std::max(1.5f, peaks[i] * maxH);
        const float x = L.waveBox.getX() + static_cast<float>(i) * binW;
        g.setColour(recNow ? juce::Colour(0xFFFF5252) : instCol.withAlpha(0.85f));
        g.fillRect(x + 0.5f, midY - h, std::max(1.0f, binW - 1.0f), h * 2.0f);
    }

    // Trim Start / End & Playhead
    if (vt != nullptr)
    {
        const float tsX = L.waveBox.getX() + L.waveBox.getWidth() * vt->getTrimStart();
        const float teX = L.waveBox.getX() + L.waveBox.getWidth() * vt->getTrimEnd();
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        if (tsX > L.waveBox.getX())
            g.fillRect(L.waveBox.getX(), L.waveBox.getY(), tsX - L.waveBox.getX(), L.waveBox.getHeight());
        if (teX < L.waveBox.getRight())
            g.fillRect(teX, L.waveBox.getY(), L.waveBox.getRight() - teX, L.waveBox.getHeight());

        g.setColour(MiMOLookAndFeel::crayonOchre);
        g.drawLine(tsX, L.waveBox.getY(), tsX, L.waveBox.getBottom(), 2.0f);
        g.drawLine(teX, L.waveBox.getY(), teX, L.waveBox.getBottom(), 2.0f);

        const float phX = L.waveBox.getX() + L.waveBox.getWidth() * vt->getPlayheadNorm();
        g.setColour(MiMOLookAndFeel::crayonCyan);
        g.drawLine(phX, L.waveBox.getY(), phX, L.waveBox.getBottom(), 1.5f);
    }

    // Fade-in, Fade-out & Gain mini bars
    auto drawMiniBar = [&](const juce::Rectangle<float>& r, const juce::String& lbl, float norm)
    {
        MiMOLookAndFeel::drawSketchBox(g, r, seed + 20, MiMOLookAndFeel::paperBg, 0.55f);
        g.setColour(instCol.withAlpha(0.55f));
        g.fillRoundedRectangle(r.reduced(2.0f).withWidth((r.getWidth() - 4.0f) * juce::jlimit(0.0f, 1.0f, norm)), 2.5f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.drawText(lbl, r.toNearestInt(), juce::Justification::centred);
    };

    const float fIn = vt != nullptr ? (vt->getFadeIn() / 0.4f) : 0.05f;
    const float fOut = vt != nullptr ? (vt->getFadeOut() / 0.4f) : 0.05f;
    drawMiniBar(L.fadeInSlider, "Fade In", fIn);
    drawMiniBar(L.fadeOutSlider, "Fade Out", fOut);
    drawMiniBar(L.gainSlider, "Gain", 0.5f);
}

bool AudioTrackModuleUi::handleMouseDown(MainComponent& comp,
                                         CanvasNode& node,
                                         const juce::Point<float>& worldPt,
                                         const juce::MouseEvent& e)
{
    auto* vt = findVocalTrack(comp, node.id);
    if (vt == nullptr) return false;
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const juce::Rectangle<float> micChip(box.getRight() - 134.0f, box.getY() + 10.0f, 102.0f, 18.0f);
    if (InputChipWidget::handleMicChipClick(comp, micChip, worldPt))
        return true;

    const auto L = computeLayout(box);

    if (L.armBtn.contains(worldPt)) { vt->setRecArmed(!vt->isRecArmed()); comp.repaint(); return true; }
    if (L.monBtn.contains(worldPt)) { vt->cycleMonitorMode(); comp.repaint(); return true; }
    if (L.punchBtn.contains(worldPt))
    {
        if (e.mods.isShiftDown())
            vt->setPunchRange(1, (vt->getPunchEndBar() % 16) + 4);
        else
            vt->setPunchEnabled(!vt->isPunchEnabled());
        comp.repaint();
        return true;
    }
    if (L.muteBtn.contains(worldPt)) { vt->setMuted(!vt->getMuted()); comp.repaint(); return true; }
    if (L.clrBtn.contains(worldPt)) { vt->clearActiveTake(); comp.repaint(); return true; }

    for (int t = 0; t < 4; ++t)
    {
        if (L.takeBtns[static_cast<size_t>(t)].contains(worldPt))
        {
            vt->setActiveTake(t);
            comp.repaint();
            return true;
        }
    }

    if (L.waveBox.contains(worldPt))
    {
        const float norm = juce::jlimit(0.0f, 1.0f, (worldPt.x - L.waveBox.getX()) / L.waveBox.getWidth());
        if (e.mods.isRightButtonDown() || std::abs(norm - vt->getTrimEnd()) < std::abs(norm - vt->getTrimStart()))
            vt->setParameter("trim_end", norm);
        else
            vt->setParameter("trim_start", norm);
        comp.dragMode = DragMode::InteractModule;
        comp.draggedNodeId = node.id;
        comp.repaint();
        return true;
    }

    if (L.fadeInSlider.contains(worldPt))
    {
        vt->setParameter("fade_in", (worldPt.x - L.fadeInSlider.getX()) / L.fadeInSlider.getWidth());
        comp.dragMode = DragMode::InteractModule;
        comp.draggedNodeId = node.id;
        comp.repaint();
        return true;
    }
    if (L.fadeOutSlider.contains(worldPt))
    {
        vt->setParameter("fade_out", (worldPt.x - L.fadeOutSlider.getX()) / L.fadeOutSlider.getWidth());
        comp.dragMode = DragMode::InteractModule;
        comp.draggedNodeId = node.id;
        comp.repaint();
        return true;
    }
    if (L.gainSlider.contains(worldPt))
    {
        vt->setParameter("gain", (worldPt.x - L.gainSlider.getX()) / L.gainSlider.getWidth());
        comp.dragMode = DragMode::InteractModule;
        comp.draggedNodeId = node.id;
        comp.repaint();
        return true;
    }

    return false;
}

bool AudioTrackModuleUi::handleMouseDrag(MainComponent& comp,
                                         CanvasNode& node,
                                         const juce::Point<float>& worldPt)
{
    auto* vt = findVocalTrack(comp, node.id);
    if (vt == nullptr) return false;
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const juce::Rectangle<float> micChip(box.getRight() - 134.0f, box.getY() + 10.0f, 102.0f, 18.0f);
    if (InputChipWidget::handleMicChipClick(comp, micChip, worldPt))
        return true;

    const auto L = computeLayout(box);

    if (L.waveBox.contains(worldPt))
    {
        const float norm = juce::jlimit(0.0f, 1.0f, (worldPt.x - L.waveBox.getX()) / L.waveBox.getWidth());
        if (std::abs(norm - vt->getTrimEnd()) < std::abs(norm - vt->getTrimStart()))
            vt->setParameter("trim_end", norm);
        else
            vt->setParameter("trim_start", norm);
        comp.repaint();
        return true;
    }
    if (L.fadeInSlider.contains(worldPt))
    {
        vt->setParameter("fade_in", (worldPt.x - L.fadeInSlider.getX()) / L.fadeInSlider.getWidth());
        comp.repaint();
        return true;
    }
    if (L.fadeOutSlider.contains(worldPt))
    {
        vt->setParameter("fade_out", (worldPt.x - L.fadeOutSlider.getX()) / L.fadeOutSlider.getWidth());
        comp.repaint();
        return true;
    }
    if (L.gainSlider.contains(worldPt))
    {
        vt->setParameter("gain", (worldPt.x - L.gainSlider.getX()) / L.gainSlider.getWidth());
        comp.repaint();
        return true;
    }
    return false;
}

} // namespace mimo
