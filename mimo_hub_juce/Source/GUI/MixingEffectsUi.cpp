#include "MixingEffectsUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "../Audio/Modules/Effects/CompressorSidechainNode.h"
#include "../Audio/Modules/Effects/ParametricEqNode.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace mimo
{

namespace
{
constexpr int kRtaBins = 56;
constexpr float kMinHz = 20.0f;
constexpr float kMaxHz = 20000.0f;

void drawEffectSignalBar(juce::Graphics& g, const juce::Rectangle<float>& box, float peakLevel, bool isBypassed)
{
    const juce::Rectangle<float> sigBar(box.getX() + 14.0f, box.getBottom() - 10.0f, box.getWidth() - 28.0f, 4.5f);
    g.setColour(juce::Colour(0xFF1E222A));
    g.fillRoundedRectangle(sigBar, 2.0f);
    const float fxRatio = isBypassed ? 0.03f : juce::jlimit(0.08f, 1.0f, std::max(0.14f, peakLevel));
    g.setColour(fxRatio > 0.78f ? MiMOLookAndFeel::crayonCherry : juce::Colour(0xFF4ADE80));
    g.fillRoundedRectangle(sigBar.withWidth(sigBar.getWidth() * fxRatio), 2.0f);
}

struct EqVisualCache
{
    std::array<float, kRtaBins> mainDb {};
    std::array<float, kRtaBins> refDb {};
    bool hasRef = false;
    EqVisualCache()
    {
        mainDb.fill(-72.0f);
        refDb.fill(-72.0f);
    }
};

struct ActiveEqDrag
{
    juce::String nodeId;
    int bandIdx = -1; // 0..4
};

std::unordered_map<std::string, EqVisualCache>& getEqCacheMap()
{
    static std::unordered_map<std::string, EqVisualCache> m;
    return m;
}

ActiveEqDrag& getActiveEqDrag()
{
    static ActiveEqDrag d;
    return d;
}

float freqToX(float hz, const juce::Rectangle<float>& plot) noexcept
{
    const float t = std::log(juce::jlimit(kMinHz, kMaxHz, hz) / kMinHz) / std::log(kMaxHz / kMinHz);
    return plot.getX() + t * plot.getWidth();
}

float xToFreq(float x, const juce::Rectangle<float>& plot) noexcept
{
    const float t = juce::jlimit(0.0f, 1.0f, (x - plot.getX()) / std::max(1.0f, plot.getWidth()));
    return kMinHz * std::pow(kMaxHz / kMinHz, t);
}

float dbToY(float db, const juce::Rectangle<float>& plot) noexcept
{
    const float t = juce::jlimit(0.0f, 1.0f, (15.0f - db) / 30.0f); // +15 dB top, -15 dB bottom
    return plot.getY() + t * plot.getHeight();
}

float yToDb(float y, const juce::Rectangle<float>& plot) noexcept
{
    const float t = juce::jlimit(0.0f, 1.0f, (y - plot.getY()) / std::max(1.0f, plot.getHeight()));
    return 15.0f - t * 30.0f;
}

float rtaDbToY(float db, const juce::Rectangle<float>& plot) noexcept
{
    const float t = juce::jlimit(0.0f, 1.0f, (-db) / 66.0f); // 0 dB top, -66 dB bottom
    return plot.getY() + t * plot.getHeight();
}

juce::Rectangle<float> eqPlotRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 146.0f };
}

juce::Rectangle<float> eqHintRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 14.0f, box.getY() + 194.0f, box.getWidth() - 28.0f, 20.0f };
}

juce::Rectangle<float> eqCompareBtnRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 168.0f, box.getY() + 8.0f, 102.0f, 18.0f };
}

juce::Rectangle<float> eqResetBtnRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 62.0f, box.getY() + 8.0f, 34.0f, 18.0f };
}

juce::Rectangle<float> eqLcSlopeBtnRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 14.0f, box.getY() + 224.0f, 118.0f, 24.0f };
}

juce::Rectangle<float> eqLcFreqReadoutRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 14.0f, box.getY() + 252.0f, 118.0f, 18.0f };
}

juce::Rectangle<float> compModeBtnRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 88.0f, box.getY() + 8.0f, 60.0f, 18.0f };
}

juce::Rectangle<float> compAutoBtnRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 36.0f, box.getY() + 224.0f, 28.0f, 18.0f };
}

template <typename ProcT>
ProcT* findNodeProcessor(const MainComponent& comp, const juce::String& nodeId)
{
    return dynamic_cast<ProcT*>(MixingEffectsUi::findRawNodeProcessor(comp, nodeId));
}

void computeRtaBins(mimo::dsp::ParametricEqNode* eq, double sr, EqVisualCache& cache)
{
    if (eq == nullptr)
        return;

    static juce::dsp::FFT fft(10); // 1024 points
    static std::array<float, 1024> hann = []()
    {
        std::array<float, 1024> w {};
        for (int i = 0; i < 1024; ++i)
            w[static_cast<size_t>(i)] = 0.5f * (1.0f - std::cos(2.0f * 3.14159265f * static_cast<float>(i) / 1023.0f));
        return w;
    }();

    std::array<float, 1024> mainTime {};
    std::array<float, 1024> refTime {};
    bool hasRef = false;
    eq->copySpectrumTimeBuffers(mainTime, refTime, hasRef);
    cache.hasRef = hasRef;

    auto runFftIntoBins = [&](const std::array<float, 1024>& src, std::array<float, kRtaBins>& dst)
    {
        std::array<float, 2048> fftData {};
        for (int i = 0; i < 1024; ++i)
            fftData[static_cast<size_t>(i)] = src[static_cast<size_t>(i)] * hann[static_cast<size_t>(i)];
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        const float nyquist = static_cast<float>(std::max(8000.0, sr)) * 0.5f;
        for (int b = 0; b < kRtaBins; ++b)
        {
            const float t0 = static_cast<float>(b) / static_cast<float>(kRtaBins);
            const float t1 = static_cast<float>(b + 1) / static_cast<float>(kRtaBins);
            const float f0 = kMinHz * std::pow(kMaxHz / kMinHz, t0);
            const float f1 = kMinHz * std::pow(kMaxHz / kMinHz, t1);
            const int k0 = juce::jlimit(1, 511, static_cast<int>(std::floor(f0 * 512.0f / nyquist)));
            const int k1 = juce::jlimit(k0, 511, static_cast<int>(std::ceil(f1 * 512.0f / nyquist)));
            float peakMag = 0.0f;
            for (int k = k0; k <= k1; ++k)
                peakMag = std::max(peakMag, fftData[static_cast<size_t>(k)]);
            const float normMag = peakMag / 256.0f;
            const float db = juce::jlimit(-72.0f, 0.0f, 20.0f * std::log10(std::max(1.0e-4f, normMag)));
            const float prev = dst[static_cast<size_t>(b)];
            dst[static_cast<size_t>(b)] = (db > prev) ? (prev * 0.45f + db * 0.55f) : (prev * 0.80f + db * 0.20f);
        }
    };

    runFftIntoBins(mainTime, cache.mainDb);
    if (hasRef)
        runFftIntoBins(refTime, cache.refDb);
    else
        cache.refDb.fill(-72.0f);
}

juce::Colour bandColour(int b) noexcept
{
    switch (b)
    {
        case 0: return MiMOLookAndFeel::familyInput;
        case 1: return MiMOLookAndFeel::crayonOchre;
        case 2: return MiMOLookAndFeel::familyEffect;
        case 3: return MiMOLookAndFeel::familyInstrument;
        case 4: return MiMOLookAndFeel::familyMix;
        default: return MiMOLookAndFeel::fountainInk;
    }
}

juce::String formatHzShort(float hz)
{
    if (hz >= 1000.0f)
        return juce::String(hz / 1000.0f, 1) + "k";
    return juce::String(juce::roundToInt(hz)) + " Hz";
}
} // namespace

bool MixingEffectsUi::isCompressorId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("fx-compressor");
}

bool MixingEffectsUi::isParametricEqId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("fx-parametric-eq");
}

mimo::audio::NodeAudioProcessor* MixingEffectsUi::findRawNodeProcessor(const MainComponent& comp, const juce::String& nodeId)
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return gn->processor.get();
    return nullptr;
}

bool MixingEffectsUi::isHandledId(const juce::String& id) noexcept
{
    return isCompressorId(id) || isParametricEqId(id);
}

void MixingEffectsUi::paintIfHandled(juce::Graphics& g,
                                     MainComponent& comp,
                                     const CanvasNode& node,
                                     const juce::Rectangle<float>& box,
                                     int seed,
                                     bool isNodeSelected,
                                     juce::Colour glow)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::Effect, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);
    CanvasRenderer::drawMuteLed(g, box.getX() + 15.0f, box.getY() + 17.0f, node.isBypassed, seed);

    const juce::Rectangle<float> closeBtn(box.getRight() - 24.0f, box.getY() + 8.0f, 17.0f, 17.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    if (isCompressorId(node.id))
    {
        auto* compProc = findNodeProcessor<mimo::dsp::CompressorSidechainNode>(comp, node.id);
        const bool scOn = (compProc != nullptr && compProc->isSidechainActive());
        const float grDb = (compProc != nullptr) ? compProc->getGainReductionDb() : 0.0f;

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.2f, juce::Font::bold));
        g.drawText("Compressor & SC", static_cast<int>(box.getX() + 26.0f), static_cast<int>(box.getY() + 7.0f),
                   static_cast<int>(box.getWidth() - 122.0f), 18, juce::Justification::centredLeft, true);

        g.setColour(scOn ? MiMOLookAndFeel::familyInput : MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.5f, scOn ? juce::Font::bold : juce::Font::plain));
        g.drawText(scOn ? "Sidechain ATTIVO (audio:sidechain)" : "Dinamica Studio (SC libero)",
                   static_cast<int>(box.getX() + 26.0f), static_cast<int>(box.getY() + 23.0f),
                   static_cast<int>(box.getWidth() - 122.0f), 14, juce::Justification::centredLeft, true);

        const auto modeBtn = compModeBtnRect(box);
        ui::drawStudioPanel(g, modeBtn, 5.0f, node.showExpertParams ? MiMOLookAndFeel::familyEffect : MiMOLookAndFeel::paperBg,
                            node.showExpertParams ? 0.25f : 0.70f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(node.showExpertParams ? "Pro" : "Base", modeBtn.toNearestInt(), juce::Justification::centred);

        // Knobs (handled via collectCanvasKnobs)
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

        // Gain Reduction Meter verticale a destra
        const float meterH = box.getHeight() - 96.0f;
        const juce::Rectangle<float> grTrack(box.getRight() - 26.0f, box.getY() + 60.0f, 12.0f, std::max(40.0f, meterH));
        ui::drawRecessedRail(g, grTrack, 4.0f);
        const float grNorm = juce::jlimit(0.0f, 1.0f, grDb / 24.0f);
        if (grNorm > 0.01f)
        {
            const float fh = grTrack.getHeight() * grNorm;
            g.setColour(grDb > 10.0f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonOchre);
            g.fillRoundedRectangle(grTrack.getX() + 1.5f, grTrack.getY() + 1.5f, grTrack.getWidth() - 3.0f,
                                   std::max(2.0f, fh - 3.0f), 3.0f);
        }
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(8.4f, juce::Font::bold));
        g.drawText("-" + juce::String(grDb, 1), static_cast<int>(box.getRight() - 36.0f),
                   static_cast<int>(grTrack.getBottom() + 3.0f), 32, 12, juce::Justification::centred);

        if (node.showExpertParams)
        {
            const auto autoBtn = compAutoBtnRect(box);
            const bool autoMk = (compProc != nullptr) ? compProc->isAutoMakeup() : true;
            ui::drawStudioPanel(g, autoBtn, 4.5f, autoMk ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::paperBg,
                                autoMk ? 0.30f : 0.7f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.2f, juce::Font::bold));
            g.drawText("AUTO", autoBtn.toNearestInt(), juce::Justification::centred);
        }

        drawEffectSignalBar(g, box, node.peakLevel, node.isBypassed);
        return;
    }

    // =========================================================================
    // Parametric EQ + Spettro RTA + Assistente Visivo Anti-Mascheramento
    // =========================================================================
    auto* eqProc = findNodeProcessor<mimo::dsp::ParametricEqNode>(comp, node.id);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("Parametric EQ + RTA", static_cast<int>(box.getX() + 26.0f), static_cast<int>(box.getY() + 7.0f),
               static_cast<int>(box.getWidth() - 200.0f), 18, juce::Justification::centredLeft, true);

    juce::String refLabel = "Off";
    if (eqProc != nullptr)
    {
        const juce::String refId = eqProc->getReferenceNodeIdString();
        if (refId.isNotEmpty())
        {
            for (const auto& n : comp.nodes)
                if (n.id == refId) { refLabel = n.label; break; }
        }
        else
        {
            for (const auto& c : comp.cables)
                if (c.targetNodeId == node.id && c.targetPinId == "audio:ref")
                    { refLabel = "Cavo Ref"; break; }
        }
    }

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.2f, juce::Font::plain));
    g.drawText("Trascina nodi • Rotella Q • Doppio clic reset",
               static_cast<int>(box.getX() + 26.0f), static_cast<int>(box.getY() + 23.0f),
               static_cast<int>(box.getWidth() - 200.0f), 14, juce::Justification::centredLeft, true);

    const auto cmpBtn = eqCompareBtnRect(box);
    const bool cmpOn = (refLabel != "Off");
    ui::drawStudioPanel(g, cmpBtn, 5.0f, cmpOn ? MiMOLookAndFeel::familyInput : MiMOLookAndFeel::paperBg, cmpOn ? 0.24f : 0.72f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.drawText("Confronta: " + refLabel + " v", cmpBtn.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);

    const auto rstBtn = eqResetBtnRect(box);
    ui::drawStudioPanel(g, rstBtn, 5.0f, MiMOLookAndFeel::paperBg, 0.72f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.drawText("Rst", rstBtn.toNearestInt(), juce::Justification::centred);

    // Viewport Spettro RTA
    const auto plot = eqPlotRect(box);
    ui::drawRecessedRail(g, plot, 7.0f);

    {
        juce::Graphics::ScopedSaveState gs(g);
        g.reduceClipRegion(plot.toNearestInt());

        // Griglia log frequenze & dB
        const float freqs[] = { 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f };
        for (float f : freqs)
        {
            const float gx = freqToX(f, plot);
            g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.35f));
            g.drawVerticalLine(juce::roundToInt(gx), plot.getY(), plot.getBottom());
            g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.75f));
            g.setFont(juce::Font(7.8f, juce::Font::plain));
            g.drawText(f >= 1000.0f ? (juce::String(juce::roundToInt(f / 1000.0f)) + "k") : juce::String(juce::roundToInt(f)),
                       static_cast<int>(gx - 12.0f), static_cast<int>(plot.getBottom() - 12.0f), 24, 11, juce::Justification::centred);
        }
        const float yZero = dbToY(0.0f, plot);
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.55f));
        g.drawHorizontalLine(juce::roundToInt(yZero), plot.getX(), plot.getRight());

        auto& cache = getEqCacheMap()[node.id.toStdString()];
        computeRtaBins(eqProc, comp.audioEngine.getCurrentSampleRate(), cache);

        // Curva Spettro Reference + Evidenziazione Anti-Mascheramento
        float maxConflictHz = 0.0f;
        float maxConflictScore = 0.0f;
        if (cache.hasRef)
        {
            juce::Path refPath;
            for (int b = 0; b < kRtaBins; ++b)
            {
                const float f = kMinHz * std::pow(kMaxHz / kMinHz, (static_cast<float>(b) + 0.5f) / static_cast<float>(kRtaBins));
                const float rx = freqToX(f, plot);
                const float ry = rtaDbToY(cache.refDb[static_cast<size_t>(b)], plot);
                if (b == 0) refPath.startNewSubPath(rx, ry);
                else        refPath.lineTo(rx, ry);

                const float mDb = cache.mainDb[static_cast<size_t>(b)];
                const float rDb = cache.refDb[static_cast<size_t>(b)];
                if (mDb > -34.0f && rDb > -34.0f && std::abs(mDb - rDb) < 9.5f)
                {
                    const float score = std::min(mDb, rDb) + 34.0f;
                    const float bw = plot.getWidth() / static_cast<float>(kRtaBins);
                    g.setColour(MiMOLookAndFeel::crayonOchre.withAlpha(juce::jlimit(0.10f, 0.34f, score * 0.015f)));
                    g.fillRect(rx - bw * 0.5f, plot.getY(), bw + 1.0f, plot.getHeight());
                    if (score > maxConflictScore)
                    {
                        maxConflictScore = score;
                        maxConflictHz = f;
                    }
                }
            }
            g.setColour(MiMOLookAndFeel::familyInput.withAlpha(0.85f));
            g.strokePath(refPath, juce::PathStrokeType(1.4f));
        }

        // Curva Spettro Principale RTA
        {
            juce::Path mainPath;
            juce::Path fillPath;
            fillPath.startNewSubPath(plot.getX(), plot.getBottom());
            for (int b = 0; b < kRtaBins; ++b)
            {
                const float f = kMinHz * std::pow(kMaxHz / kMinHz, (static_cast<float>(b) + 0.5f) / static_cast<float>(kRtaBins));
                const float mx = freqToX(f, plot);
                const float my = rtaDbToY(cache.mainDb[static_cast<size_t>(b)], plot);
                if (b == 0) mainPath.startNewSubPath(mx, my);
                else        mainPath.lineTo(mx, my);
                fillPath.lineTo(mx, my);
            }
            fillPath.lineTo(plot.getRight(), plot.getBottom());
            fillPath.closeSubPath();
            g.setColour(MiMOLookAndFeel::familyEffect.withAlpha(0.22f));
            g.fillPath(fillPath);
            g.setColour(MiMOLookAndFeel::familyEffect.withAlpha(0.82f));
            g.strokePath(mainPath, juce::PathStrokeType(1.5f));
        }

        // Curva risposta EQ composita + 5 maniglie trascinabili
        if (eqProc != nullptr)
        {
            juce::Path eqCurve;
            const int numSteps = 72;
            for (int i = 0; i <= numSteps; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(numSteps);
                const float f = kMinHz * std::pow(kMaxHz / kMinHz, t);
                const float cx = freqToX(f, plot);
                const float cy = dbToY(eqProc->getMagnitudeDbAtFreq(f), plot);
                if (i == 0) eqCurve.startNewSubPath(cx, cy);
                else        eqCurve.lineTo(cx, cy);
            }
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.90f));
            g.strokePath(eqCurve, juce::PathStrokeType(2.0f));

            const int lcSlope = eqProc->getLowCutSlope();
            for (int b = 0; b < mimo::dsp::ParametricEqNode::kNumBands; ++b)
            {
                const float bf = eqProc->getBandFreq(b);
                const float bg = (b == 0) ? 0.0f : eqProc->getBandGain(b);
                const float hx = freqToX(bf, plot);
                const float hy = (b == 0) ? dbToY(0.0f, plot) : dbToY(bg, plot);
                const bool activeDrag = (getActiveEqDrag().nodeId == node.id && getActiveEqDrag().bandIdx == b);
                const float rad = activeDrag ? 8.0f : 6.5f;
                const juce::Colour bc = (b == 0 && lcSlope == 0) ? MiMOLookAndFeel::inkMuted.withAlpha(0.55f) : bandColour(b);

                g.setColour(bc);
                g.fillEllipse(hx - rad, hy - rad, rad * 2.0f, rad * 2.0f);
                g.setColour(MiMOLookAndFeel::paperCard);
                g.drawEllipse(hx - rad, hy - rad, rad * 2.0f, rad * 2.0f, 1.4f);
                g.setColour(ui::contrastTextOn(bc));
                g.setFont(juce::Font(7.8f, juce::Font::bold));
                g.drawText(b == 0 ? "LC" : juce::String(b),
                           juce::Rectangle<float>(hx - rad, hy - rad, rad * 2.0f, rad * 2.0f).toNearestInt(),
                           juce::Justification::centred);
            }
        }

        // Hint bar Anti-Mascheramento
        g.restoreState();
        const auto hintR = eqHintRect(box);
        const bool conflictFound = (cache.hasRef && maxConflictScore > 2.5f);
        ui::drawStudioPanel(g, hintR, 5.0f,
                            conflictFound ? MiMOLookAndFeel::crayonOchre : (cache.hasRef ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::paperBg),
                            conflictFound ? 0.24f : (cache.hasRef ? 0.16f : 0.6f));
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.4f, conflictFound ? juce::Font::bold : juce::Font::plain));
        juce::String hintText = "Spettro RTA live — usa 'Confronta' o pin audio:ref per Anti-Mascheramento";
        if (conflictFound)
            hintText = "Sovrapposizione ~" + formatHzShort(maxConflictHz) + " — scava leggermente qui o usa Sidechain";
        else if (cache.hasRef)
            hintText = "Spettro pulito rispetto al canale di confronto";
        g.drawText(hintText, hintR.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
    }

    // Bottom Strip: Low-Cut Slope + Vol/Mix knobs
    if (eqProc != nullptr)
    {
        const int slope = eqProc->getLowCutSlope();
        const auto lcBtn = eqLcSlopeBtnRect(box);
        ui::drawStudioPanel(g, lcBtn, 5.5f, slope > 0 ? MiMOLookAndFeel::familyInput : MiMOLookAndFeel::paperBg,
                            slope > 0 ? 0.24f : 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        const char* slopeLbl = (slope == 0) ? "Low-Cut: OFF" : (slope == 1 ? "Low-Cut: 12dB" : "Low-Cut: 24dB");
        g.drawText(slopeLbl, lcBtn.toNearestInt(), juce::Justification::centred);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.0f, juce::Font::plain));
        g.drawText("Taglio: " + formatHzShort(eqProc->getBandFreq(0)),
                   eqLcFreqReadoutRect(box).toNearestInt(), juce::Justification::centredLeft);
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

    drawEffectSignalBar(g, box, node.peakLevel, node.isBypassed);
}

bool MixingEffectsUi::handleMouseDownIfHandled(MainComponent& comp,
                                               CanvasNode& node,
                                               const juce::Point<float>& worldPt)
{
    if (!isHandledId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, CanvasGeometry::getNodeCalculatedHeight(node));
    const juce::Point<float> ledCenter(box.getX() + 15.0f, box.getY() + 17.0f);
    if (worldPt.getDistanceFrom(ledCenter) <= 9.0f)
    {
        node.isBypassed = !node.isBypassed;
        comp.audioEngine.setNodeBypass(node.id, node.isBypassed);
        comp.repaint();
        return true;
    }

    const juce::Rectangle<float> closeBtn(box.getRight() - 24.0f, box.getY() + 8.0f, 17.0f, 17.0f);
    if (closeBtn.contains(worldPt))
    {
        comp.deleteNode(node.id);
        return true;
    }

    if (isCompressorId(node.id))
    {
        if (compModeBtnRect(box).contains(worldPt))
        {
            node.showExpertParams = !node.showExpertParams;
            node.size.y = CanvasGeometry::getNodeCalculatedHeight(node);
            comp.repaint();
            return true;
        }
        if (node.showExpertParams && compAutoBtnRect(box).contains(worldPt))
        {
            if (auto* proc = findNodeProcessor<mimo::dsp::CompressorSidechainNode>(comp, node.id))
                proc->setParameter("automakeup", proc->isAutoMakeup() ? 0.0f : 1.0f);
            comp.repaint();
            return true;
        }
        return false;
    }

    // Parametric EQ
    auto* eqProc = findNodeProcessor<mimo::dsp::ParametricEqNode>(comp, node.id);
    if (eqResetBtnRect(box).contains(worldPt))
    {
        if (eqProc != nullptr) eqProc->resetBandDefaults();
        comp.repaint();
        return true;
    }

    if (eqLcSlopeBtnRect(box).contains(worldPt))
    {
        if (eqProc != nullptr)
            eqProc->setLowCut(eqProc->getBandFreq(0), (eqProc->getLowCutSlope() + 1) % 3);
        comp.repaint();
        return true;
    }

    if (eqCompareBtnRect(box).contains(worldPt))
    {
        juce::PopupMenu menu;
        const juce::String eqNodeId = node.id;
        menu.addItem(1, "Off (nessun confronto)", true, eqProc != nullptr && eqProc->getReferenceNodeIdString().isEmpty());
        std::vector<juce::String> candidateIds;
        int nextId = 2;
        for (const auto& n : comp.nodes)
        {
            if (n.id == eqNodeId || n.type == NodeType::SongMixer || n.type == NodeType::RockPiCentral || n.type == NodeType::MasterOut)
                continue;
            if (n.type == NodeType::InstrumentNode || n.type == NodeType::NestedEffect
                || n.id == "hw-mic" || n.id == "hw-drum")
            {
                const bool sel = (eqProc != nullptr && eqProc->getReferenceNodeIdString() == n.id);
                menu.addItem(nextId++, n.label + " (" + n.id + ")", true, sel);
                candidateIds.push_back(n.id);
            }
        }
        menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, eqNodeId, candidateIds](int res)
        {
            if (res <= 0) return;
            if (auto* eq = findNodeProcessor<mimo::dsp::ParametricEqNode>(comp, eqNodeId))
            {
                if (res == 1)
                    eq->setReferenceNodeId({});
                else if (res - 2 >= 0 && res - 2 < static_cast<int>(candidateIds.size()))
                    eq->setReferenceNodeId(candidateIds[static_cast<size_t>(res - 2)]);
                comp.repaint();
            }
        });
        return true;
    }

    const auto plot = eqPlotRect(box);
    if (plot.contains(worldPt) && eqProc != nullptr)
    {
        int bestBand = -1;
        float bestDist = 16.0f;
        for (int b = 0; b < mimo::dsp::ParametricEqNode::kNumBands; ++b)
        {
            const float hx = freqToX(eqProc->getBandFreq(b), plot);
            const float hy = (b == 0) ? dbToY(0.0f, plot) : dbToY(eqProc->getBandGain(b), plot);
            const float d = worldPt.getDistanceFrom({ hx, hy });
            if (d < bestDist)
            {
                bestDist = d;
                bestBand = b;
            }
        }
        if (bestBand >= 0)
        {
            if (bestBand == 0 && eqProc->getLowCutSlope() == 0)
                eqProc->setLowCut(eqProc->getBandFreq(0), 1);
            getActiveEqDrag() = { node.id, bestBand };
            comp.dragMode = MainComponent::DragMode::InteractModule;
            comp.draggedNodeId = node.id;
            comp.repaint();
            return true;
        }
    }

    return false;
}

bool MixingEffectsUi::handleMouseDragIfHandled(MainComponent& comp,
                                               CanvasNode& node,
                                               const juce::Point<float>& worldPt)
{
    if (!isParametricEqId(node.id))
        return false;
    auto& drag = getActiveEqDrag();
    if (drag.nodeId != node.id || drag.bandIdx < 0)
        return false;

    auto* eqProc = findNodeProcessor<mimo::dsp::ParametricEqNode>(comp, node.id);
    if (eqProc == nullptr)
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, CanvasGeometry::getNodeCalculatedHeight(node));
    const auto plot = eqPlotRect(box);
    const float newFreq = xToFreq(worldPt.x, plot);
    if (drag.bandIdx == 0)
        eqProc->setLowCut(newFreq, std::max(1, eqProc->getLowCutSlope()));
    else
        eqProc->setBandFreqGainQ(drag.bandIdx, newFreq, yToDb(worldPt.y, plot), eqProc->getBandQ(drag.bandIdx));

    comp.markProjectDirty();
    comp.repaint();
    return true;
}

bool MixingEffectsUi::handleMouseUpIfHandled(MainComponent&, CanvasNode& node)
{
    auto& drag = getActiveEqDrag();
    if (drag.nodeId == node.id && drag.bandIdx >= 0)
    {
        drag.nodeId.clear();
        drag.bandIdx = -1;
        return true;
    }
    return false;
}

bool MixingEffectsUi::handleMouseWheelIfHandled(MainComponent& comp,
                                                const juce::Point<float>& worldPt,
                                                float deltaY)
{
    for (auto it = comp.nodes.rbegin(); it != comp.nodes.rend(); ++it)
    {
        if (!isParametricEqId(it->id))
            continue;
        const juce::Rectangle<float> box(it->pos.x, it->pos.y, it->size.x, CanvasGeometry::getNodeCalculatedHeight(*it));
        const auto plot = eqPlotRect(box);
        if (!plot.contains(worldPt))
            continue;
        auto* eqProc = findNodeProcessor<mimo::dsp::ParametricEqNode>(comp, it->id);
        if (eqProc == nullptr)
            return false;

        int bestBand = -1;
        float bestDist = 26.0f;
        for (int b = 1; b < mimo::dsp::ParametricEqNode::kNumBands; ++b)
        {
            const float hx = freqToX(eqProc->getBandFreq(b), plot);
            const float hy = dbToY(eqProc->getBandGain(b), plot);
            const float d = worldPt.getDistanceFrom({ hx, hy });
            if (d < bestDist)
            {
                bestDist = d;
                bestBand = b;
            }
        }
        if (bestBand >= 1)
        {
            const float curQ = eqProc->getBandQ(bestBand);
            const float nextQ = juce::jlimit(0.35f, 8.0f, curQ + (deltaY > 0.0f ? 0.25f : -0.25f));
            eqProc->setBandFreqGainQ(bestBand, eqProc->getBandFreq(bestBand), eqProc->getBandGain(bestBand), nextQ);
            comp.repaint();
            return true;
        }
    }
    return false;
}

bool MixingEffectsUi::handleDoubleClickIfHandled(MainComponent& comp,
                                                 CanvasNode& node,
                                                 const juce::Point<float>& worldPt)
{
    if (!isParametricEqId(node.id))
        return false;
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, CanvasGeometry::getNodeCalculatedHeight(node));
    const auto plot = eqPlotRect(box);
    if (!plot.contains(worldPt))
        return false;
    auto* eqProc = findNodeProcessor<mimo::dsp::ParametricEqNode>(comp, node.id);
    if (eqProc == nullptr)
        return false;

    for (int b = 0; b < mimo::dsp::ParametricEqNode::kNumBands; ++b)
    {
        const float hx = freqToX(eqProc->getBandFreq(b), plot);
        const float hy = (b == 0) ? dbToY(0.0f, plot) : dbToY(eqProc->getBandGain(b), plot);
        if (worldPt.getDistanceFrom({ hx, hy }) <= 16.0f)
        {
            if (b == 0)
                eqProc->setLowCut(28.0f, 0);
            else
                eqProc->setBandFreqGainQ(b, eqProc->getBandFreq(b), 0.0f, (b == 1 || b == 4) ? 0.71f : 1.1f);
            comp.markProjectDirty();
            comp.repaint();
            return true;
        }
    }
    return false;
}

} // namespace mimo
