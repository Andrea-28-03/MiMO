#include "WindModuleUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Instruments/WindscapeVoice.h"
#include "../Audio/Modules/Instruments/AeolianHarpVoice.h"
#include "../Audio/Modules/Instruments/EoloHybridVoice.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace mimo
{

namespace
{

struct TrailPoint
{
    float x = 0.5f;
    float y = 0.35f;
    float gust = 0.0f;
};

struct WindTrailState
{
    static constexpr size_t kCap = 22;
    std::array<TrailPoint, kCap> pts {};
    size_t head = 0;
    size_t count = 0;
    float lastX = 0.5f;
    float lastY = 0.35f;
    float animPhase = 0.0f;

    void push(float nx, float ny, float ng) noexcept
    {
        pts[head] = { nx, ny, ng };
        head = (head + 1) % kCap;
        if (count < kCap)
            count++;
        lastX = nx;
        lastY = ny;
    }
};

struct WindUiSnapshot
{
    bool valid = false;
    bool micOn = false;
    bool ditaOn = true;
    float tx = 0.5f;
    float ty = 0.35f;
    float windLvl = 0.18f;
    float gustLvl = 0.0f;
    float birdPres = 0.0f;
    float startleFlash = 0.0f;
    float chirpPulse = 0.0f;
    float morph = 0.0f;
    float fingerActivity = 0.0f;
    std::array<float, 5> fingers {};
    std::array<float, 6> stringEnergies {};
    int sourceCode = 0;
    int chordRoot = 0;
    int chordType = 0;
};

std::unordered_map<std::string, WindTrailState>& getTrailMap()
{
    static std::unordered_map<std::string, WindTrailState> trails;
    return trails;
}

juce::Rectangle<float> getPadRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 14.0f, box.getY() + 42.0f, box.getWidth() - 28.0f, 122.0f };
}

juce::Rectangle<float> getMicPillRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 70.0f, box.getY() + 8.0f, 40.0f, 17.0f };
}

juce::Rectangle<float> getDitaPillRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 116.0f, box.getY() + 8.0f, 42.0f, 17.0f };
}

juce::String sourceNameForCode(int code)
{
    switch (code)
    {
        case 1: return "PAD XY";
        case 2: return "MANO 3D";
        case 3: return "MIDI";
        case 4: return "MIC";
        case 0:
        default: return "BREZZA";
    }
}

juce::String formatChordName(int root, int type)
{
    static constexpr const char* kNotes[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    static constexpr const char* kTypes[8]  = { "Maj", "Min", "7", "Maj7", "Min7", "Sus4", "Dim", "Aug" };
    return juce::String(kNotes[((root % 12) + 12) % 12]) + " " + kTypes[juce::jlimit(0, 7, type)];
}

void drawHeaderPill(juce::Graphics& g,
                    const juce::Rectangle<float>& r,
                    const juce::String& text,
                    bool isOn,
                    juce::Colour activeCol)
{
    const juce::Colour col = isOn ? activeCol : MiMOLookAndFeel::inkMuted;
    g.setColour(col.withAlpha(isOn ? 0.28f : 0.14f));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(col.withAlpha(isOn ? 0.85f : 0.45f));
    g.drawRoundedRectangle(r, 4.0f, 1.1f);
    g.setColour(isOn ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText(text, r.toNearestInt(), juce::Justification::centred);
}

void drawPadStreamlines(juce::Graphics& g,
                        const juce::Rectangle<float>& pad,
                        float animPhase,
                        float windLvl,
                        float gustLvl,
                        float panX,
                        float alphaScale,
                        juce::Colour accent)
{
    if (alphaScale <= 0.02f)
        return;

    const float speedDir = (panX - 0.5f) * 2.0f;
    const int numLines = 4;
    for (int i = 0; i < numLines; ++i)
    {
        const float yFrac = 0.22f + static_cast<float>(i) * 0.19f;
        const float baseY = pad.getY() + pad.getHeight() * yFrac;
        juce::Path wave;
        const int segs = 24;
        for (int s = 0; s <= segs; ++s)
        {
            const float u = static_cast<float>(s) / static_cast<float>(segs);
            const float px = pad.getX() + 6.0f + u * (pad.getWidth() - 12.0f);
            const float freq = 4.2f + static_cast<float>(i) * 0.8f;
            const float phase = u * freq - animPhase * (1.2f + gustLvl * 3.8f) * (speedDir >= 0.0f ? 1.0f : -1.0f)
                              + static_cast<float>(i) * 1.1f;
            const float amp = (2.5f + windLvl * 5.0f + gustLvl * 7.5f) * std::sin(u * juce::MathConstants<float>::pi);
            const float py = baseY + std::sin(phase) * amp;
            if (s == 0) wave.startNewSubPath(px, py);
            else        wave.lineTo(px, py);
        }
        g.setColour(accent.withAlpha((0.11f + gustLvl * 0.22f) * alphaScale));
        g.strokePath(wave, juce::PathStrokeType(1.1f + gustLvl * 1.1f));
    }
}

void drawHarpStrings(juce::Graphics& g,
                     const juce::Rectangle<float>& pad,
                     float animPhase,
                     const std::array<float, 6>& stringEnergies,
                     float visibilityScale,
                     juce::Colour accent)
{
    if (visibilityScale <= 0.02f)
        return;

    const float padX0 = pad.getX() + 26.0f;
    const float padW = pad.getWidth() - 52.0f;
    const float yTop = pad.getY() + 24.0f;
    const float yBot = pad.getBottom() - 20.0f;
    const float h = yBot - yTop;

    for (int s = 0; s < 6; ++s)
    {
        const float fracX = static_cast<float>(s) / 5.0f;
        const float x0 = padX0 + fracX * padW;
        const float energy = juce::jlimit(0.0f, 1.0f, stringEnergies[static_cast<size_t>(s)]);

        juce::Path strPath;
        const int segs = 14;
        const float vibFreq = 18.0f + static_cast<float>(s) * 4.5f;
        const float vibAmp = (0.4f + energy * 7.8f) * visibilityScale;
        for (int k = 0; k <= segs; ++k)
        {
            const float v = static_cast<float>(k) / static_cast<float>(segs);
            const float envelope = std::sin(v * juce::MathConstants<float>::pi);
            const float disp = std::sin(animPhase * vibFreq + v * 3.14159f * 2.0f) * vibAmp * envelope;
            const float sx = x0 + disp;
            const float sy = yTop + v * h;
            if (k == 0) strPath.startNewSubPath(sx, sy);
            else        strPath.lineTo(sx, sy);
        }

        const juce::Colour strCol = accent.interpolatedWith(MiMOLookAndFeel::crayonOchre, energy * 0.75f);
        if (energy > 0.12f)
        {
            g.setColour(strCol.withAlpha((0.18f + energy * 0.35f) * visibilityScale));
            g.strokePath(strPath, juce::PathStrokeType(3.4f + energy * 2.4f));
        }
        g.setColour(strCol.brighter(0.2f).withAlpha((0.35f + energy * 0.65f) * visibilityScale));
        g.strokePath(strPath, juce::PathStrokeType(1.2f + energy * 0.9f));

        // Ancoraggi superiore e inferiore della corda
        g.setColour(juce::Colours::white.withAlpha(0.42f * visibilityScale));
        g.fillEllipse(x0 - 2.0f, yTop - 2.0f, 4.0f, 4.0f);
        g.fillEllipse(x0 - 2.0f, yBot - 2.0f, 4.0f, 4.0f);
    }
}

void drawFingerMiniMeters(juce::Graphics& g,
                          const juce::Rectangle<float>& pad,
                          const std::array<float, 5>& fingers,
                          float activity,
                          juce::Colour accent)
{
    const float baseX = pad.getX() + 8.0f;
    const float baseY = pad.getBottom() - 6.0f;
    const float barW = 3.2f;
    const float gap = 2.0f;
    const float maxH = 14.0f;

    for (int f = 0; f < 5; ++f)
    {
        const float val = juce::jlimit(0.08f, 1.0f, fingers[static_cast<size_t>(f)] * 0.75f + activity * 0.55f);
        const float bh = 2.5f + val * maxH;
        const float bx = baseX + static_cast<float>(f) * (barW + gap);
        g.setColour(accent.brighter(0.35f).withAlpha(0.45f + val * 0.5f));
        g.fillRoundedRectangle(bx, baseY - bh, barW, bh, 1.2f);
    }

    g.setColour(juce::Colours::white.withAlpha(0.55f));
    g.setFont(juce::Font(7.0f, juce::Font::bold));
    g.drawText("DITA", static_cast<int>(baseX + 28.0f), static_cast<int>(baseY - 11.0f),
               26, 11, juce::Justification::centredLeft);
}

} // namespace

dsp::WindscapeVoice* WindModuleUi::findWindProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::WindscapeVoice*>(gn->processor.get());
    return nullptr;
}

dsp::AeolianHarpVoice* WindModuleUi::findHarpProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::AeolianHarpVoice*>(gn->processor.get());
    return nullptr;
}

dsp::EoloHybridVoice* WindModuleUi::findHybridProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::EoloHybridVoice*>(gn->processor.get());
    return nullptr;
}

bool WindModuleUi::isWindscapeId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("ins-wind-theremin");
}

bool WindModuleUi::isAeolianHarpId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("ins-aeolian-harp");
}

bool WindModuleUi::isWindHybridId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("ins-wind-hybrid");
}

bool WindModuleUi::isHandledId(const juce::String& id) noexcept
{
    return isWindscapeId(id) || isAeolianHarpId(id) || isWindHybridId(id);
}

bool WindModuleUi::paintIfHandled(juce::Graphics& g,
                                  MainComponent& comp,
                                  const CanvasNode& node,
                                  const juce::Rectangle<float>& box,
                                  int seed,
                                  bool isNodeSelected,
                                  juce::Colour glow)
{
    if (!isHandledId(node.id))
        return false;

    const bool isWind = isWindscapeId(node.id);
    const bool isHarp = isAeolianHarpId(node.id);
    const bool isHybrid = isWindHybridId(node.id);

    const juce::Colour accent = node.crayonColour.isTransparent()
        ? (isHarp ? juce::Colour(0xFF42B8A6) : (isHybrid ? juce::Colour(0xFF6B8CE8) : juce::Colour(0xFF4BA3C7)))
        : node.crayonColour;

    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::Instrument, accent,
                                           node.isBypassed, isNodeSelected, glow);
    CanvasRenderer::drawMuteLed(g, box.getX() + 15.0f, box.getY() + 17.0f, node.isBypassed, seed);

    // Pulsante Chiudi [X]
    const juce::Rectangle<float> closeBtn(box.getRight() - 24.0f, box.getY() + 8.0f, 17.0f, 17.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // Raccogli telemetria live dal processore attivo
    WindUiSnapshot snap;
    if (auto* wind = findWindProc(comp, node.id))
    {
        snap.valid = true;
        snap.micOn = wind->isMicBreathEnabled();
        snap.ditaOn = wind->isFingerModEnabled();
        snap.tx = wind->getTelemetryX();
        snap.ty = wind->getTelemetryY();
        snap.windLvl = wind->getTelemetryWind();
        snap.gustLvl = wind->getTelemetryGust();
        snap.birdPres = wind->getTelemetryBirdPresence();
        snap.startleFlash = wind->getTelemetryStartleFlash();
        snap.chirpPulse = wind->getTelemetryBirdChirpPulse();
        snap.fingerActivity = wind->getTelemetryFingerActivity();
        for (int f = 0; f < 5; ++f) snap.fingers[static_cast<size_t>(f)] = wind->getTelemetryFinger(f);
        snap.sourceCode = wind->getTelemetrySourceCode();
    }
    else if (auto* harp = findHarpProc(comp, node.id))
    {
        snap.valid = true;
        snap.micOn = harp->isMicBreathEnabled();
        snap.ditaOn = harp->isFingerModEnabled();
        snap.tx = harp->getTelemetryX();
        snap.ty = harp->getTelemetryY();
        snap.windLvl = harp->getTelemetryWind();
        snap.gustLvl = snap.windLvl * 0.75f;
        snap.fingerActivity = harp->getTelemetryFingerActivity();
        for (int f = 0; f < 5; ++f) snap.fingers[static_cast<size_t>(f)] = harp->getTelemetryFinger(f);
        for (int s = 0; s < 6; ++s) snap.stringEnergies[static_cast<size_t>(s)] = harp->getStringEnergy(s);
        snap.sourceCode = harp->getTelemetrySourceCode();
        snap.chordRoot = harp->getTelemetryChordRoot();
        snap.chordType = harp->getTelemetryChordType();
    }
    else if (auto* hybrid = findHybridProc(comp, node.id))
    {
        snap.valid = true;
        snap.micOn = hybrid->isMicBreathEnabled();
        snap.ditaOn = hybrid->isFingerModEnabled();
        snap.tx = hybrid->getTelemetryX();
        snap.ty = hybrid->getTelemetryY();
        snap.windLvl = hybrid->getTelemetryWind();
        snap.gustLvl = hybrid->getTelemetryGust();
        snap.birdPres = hybrid->getTelemetryBirdPresence();
        snap.startleFlash = hybrid->getTelemetryStartleFlash();
        snap.chirpPulse = hybrid->getTelemetryBirdChirpPulse();
        snap.morph = hybrid->getTelemetryMorph();
        snap.fingerActivity = hybrid->getTelemetryFingerActivity();
        for (int f = 0; f < 5; ++f) snap.fingers[static_cast<size_t>(f)] = hybrid->getTelemetryFinger(f);
        for (int s = 0; s < 6; ++s) snap.stringEnergies[static_cast<size_t>(s)] = hybrid->getStringEnergy(s);
        snap.sourceCode = hybrid->getTelemetrySourceCode();
        snap.chordRoot = hybrid->getTelemetryChordRoot();
        snap.chordType = hybrid->getTelemetryChordType();
    }

    // Pillole Toggle DITA (movimento dita MediaPipe) e MIC (soffio dal microfono)
    drawHeaderPill(g, getDitaPillRect(box), "DITA", snap.ditaOn, MiMOLookAndFeel::crayonOchre);
    drawHeaderPill(g, getMicPillRect(box),  "MIC",  snap.micOn,  MiMOLookAndFeel::crayonSage);

    // Titolo
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 7),
               static_cast<int>(std::max(40.0f, box.getWidth() - 148.0f)), 18,
               juce::Justification::centredLeft, true);

    // Aggiorna scia locale del vento per questo nodo
    auto& trail = getTrailMap()[node.id.toStdString()];
    trail.animPhase += 0.035f + snap.gustLvl * 0.06f;
    if (trail.animPhase > 1000.0f) trail.animPhase -= 1000.0f;
    if (trail.count == 0
        || std::abs(snap.tx - trail.lastX) > 0.004f
        || std::abs(snap.ty - trail.lastY) > 0.004f
        || snap.gustLvl > 0.12f)
    {
        trail.push(snap.tx, snap.ty, snap.gustLvl);
    }

    // Pad XY del Vento (Sfondo notturno ad alto contrasto per Studio/Live)
    const juce::Rectangle<float> pad = getPadRect(box);
    {
        juce::Graphics::ScopedSaveState clipState(g);
        g.reduceClipRegion(pad.toNearestInt());

        juce::ColourGradient bgGrad(juce::Colour(0xFF0C1520), pad.getX(), pad.getY(),
                                    juce::Colour(0xFF142536), pad.getRight(), pad.getBottom(), false);
        g.setGradientFill(bgGrad);
        g.fillRoundedRectangle(pad, 7.0f);

        // Griglia bussola discreta
        g.setColour(accent.withAlpha(0.12f));
        const float midX = pad.getCentreX();
        const float midY = pad.getCentreY();
        g.drawLine(midX, pad.getY() + 6.0f, midX, pad.getBottom() - 6.0f, 1.0f);
        g.drawLine(pad.getX() + 6.0f, midY, pad.getRight() - 6.0f, midY, 1.0f);

        // Etichette cardinali intuitive
        g.setColour(juce::Colours::white.withAlpha(0.32f));
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.drawText("SX", static_cast<int>(pad.getX() + 5), static_cast<int>(midY - 7), 18, 14, juce::Justification::centredLeft);
        g.drawText("DX", static_cast<int>(pad.getRight() - 23), static_cast<int>(midY - 7), 18, 14, juce::Justification::centredRight);
        if (isWind)
            g.drawText("ULULATO", static_cast<int>(midX - 30), static_cast<int>(pad.getBottom() - 16), 60, 12, juce::Justification::centred);
        else if (isHarp)
            g.drawText("ARMONICI", static_cast<int>(midX - 32), static_cast<int>(pad.getBottom() - 16), 64, 12, juce::Justification::centred);

        // Onde di corrente d'aria animate
        const float windVis = isWind ? 1.0f : (isHarp ? 0.55f : (1.1f - snap.morph * 0.45f));
        drawPadStreamlines(g, pad, trail.animPhase, snap.windLvl, snap.gustLvl, snap.tx, windVis, accent);

        // Corde vibranti Arpa Eolica (Module 2 & Module 3)
        if (isHarp || isHybrid)
        {
            const float harpVis = isHarp ? 1.0f : juce::jlimit(0.18f, 1.0f, 0.25f + snap.morph * 0.85f);
            drawHarpStrings(g, pad, trail.animPhase, snap.stringEnergies, harpVis, accent);
        }

        // Barra Morph Natura <-> Musica (Module 3)
        if (isHybrid)
        {
            const juce::Rectangle<float> mBar(midX - 52.0f, pad.getBottom() - 13.0f, 104.0f, 4.0f);
            g.setColour(juce::Colours::white.withAlpha(0.14f));
            g.fillRoundedRectangle(mBar, 2.0f);
            g.setColour(accent.withAlpha(0.85f));
            g.fillRoundedRectangle(mBar.getX(), mBar.getY(), mBar.getWidth() * snap.morph, mBar.getHeight(), 2.0f);
            const float mx = mBar.getX() + mBar.getWidth() * snap.morph;
            g.setColour(juce::Colours::white);
            g.fillEllipse(mx - 3.5f, mBar.getCentreY() - 3.5f, 7.0f, 7.0f);
        }

        // Cerchi cinguettio uccelli (Module 1 & Module 3 lato Natura)
        const float birdScale = isHybrid ? juce::jlimit(0.0f, 1.0f, 1.0f - snap.morph * 0.75f) : (isWind ? 1.0f : 0.0f);
        if (snap.birdPres * birdScale > 0.18f)
        {
            const float bAlpha = snap.birdPres * birdScale;
            const std::array<juce::Point<float>, 2> birdSpots = {
                juce::Point<float>(pad.getX() + pad.getWidth() * 0.24f, pad.getY() + pad.getHeight() * 0.34f),
                juce::Point<float>(pad.getX() + pad.getWidth() * 0.76f, pad.getY() + pad.getHeight() * 0.30f)
            };
            for (size_t b = 0; b < birdSpots.size(); ++b)
            {
                const float pulseR = 6.0f + snap.chirpPulse * 14.0f + static_cast<float>(b) * 1.5f;
                g.setColour(MiMOLookAndFeel::crayonMint.withAlpha(bAlpha * (0.25f + snap.chirpPulse * 0.55f)));
                g.drawEllipse(birdSpots[b].x - pulseR, birdSpots[b].y - pulseR, pulseR * 2.0f, pulseR * 2.0f, 1.3f);
                g.setColour(MiMOLookAndFeel::crayonMint.withAlpha(bAlpha * 0.90f));
                g.fillEllipse(birdSpots[b].x - 3.0f, birdSpots[b].y - 3.0f, 6.0f, 6.0f);
            }
        }

        // Flash caldo quando una raffica improvvisa spaventa gli uccelli
        if (snap.startleFlash > 0.02f && birdScale > 0.1f)
        {
            g.setColour(MiMOLookAndFeel::crayonPeach.withAlpha(snap.startleFlash * 0.28f * birdScale));
            g.fillRoundedRectangle(pad, 7.0f);
        }

        // Scia del cursore vento
        if (trail.count >= 2)
        {
            for (size_t i = 1; i < trail.count; ++i)
            {
                const size_t prevIdx = (trail.head + WindTrailState::kCap - trail.count + i - 1) % WindTrailState::kCap;
                const size_t currIdx = (trail.head + WindTrailState::kCap - trail.count + i) % WindTrailState::kCap;
                const auto& p0 = trail.pts[prevIdx];
                const auto& p1 = trail.pts[currIdx];

                const float x0 = pad.getX() + 10.0f + p0.x * (pad.getWidth() - 20.0f);
                const float y0 = pad.getBottom() - 10.0f - p0.y * (pad.getHeight() - 20.0f);
                const float x1 = pad.getX() + 10.0f + p1.x * (pad.getWidth() - 20.0f);
                const float y1 = pad.getBottom() - 10.0f - p1.y * (pad.getHeight() - 20.0f);

                const float ageFrac = static_cast<float>(i) / static_cast<float>(trail.count);
                g.setColour(accent.brighter(0.25f).withAlpha(ageFrac * (0.30f + p1.gust * 0.55f)));
                g.drawLine(x0, y0, x1, y1, 1.5f + ageFrac * (1.8f + p1.gust * 3.5f));
            }
        }

        // Cursore sfera del vento (Y=0 in basso, Y=1 in alto)
        const float cx = pad.getX() + 10.0f + juce::jlimit(0.0f, 1.0f, snap.tx) * (pad.getWidth() - 20.0f);
        const float cy = pad.getBottom() - 10.0f - juce::jlimit(0.0f, 1.0f, snap.ty) * (pad.getHeight() - 20.0f);
        const float auraR = 13.0f + snap.gustLvl * 16.0f;
        g.setColour(accent.withAlpha(0.22f + snap.gustLvl * 0.35f));
        g.drawEllipse(cx - auraR, cy - auraR, auraR * 2.0f, auraR * 2.0f, 1.6f);
        g.setColour(snap.gustLvl > 0.45f ? MiMOLookAndFeel::crayonOchre : accent.brighter(0.2f));
        g.fillEllipse(cx - 5.5f, cy - 5.5f, 11.0f, 11.0f);
        g.setColour(juce::Colours::white);
        g.fillEllipse(cx - 2.2f, cy - 2.2f, 4.4f, 4.4f);

        // Micro-barre dita attive in basso a sinistra quando DITA e' ON
        if (snap.ditaOn)
            drawFingerMiniMeters(g, pad, snap.fingers, snap.fingerActivity, MiMOLookAndFeel::crayonOchre);

        // Badge stato (alto-sinistra) & sorgente attiva (alto-destra)
        juce::String stateLabel;
        juce::Colour stateCol = accent.brighter(0.25f);
        if (isHarp)
        {
            stateLabel = "Accordo: " + formatChordName(snap.chordRoot, snap.chordType);
            stateCol = accent.brighter(0.35f);
        }
        else if (isHybrid)
        {
            const int musPct = static_cast<int>(std::round(snap.morph * 100.0f));
            stateLabel = "Nat " + juce::String(100 - musPct) + " / Mus " + juce::String(musPct)
                       + " • " + formatChordName(snap.chordRoot, snap.chordType);
            stateCol = accent.brighter(0.35f);
        }
        else
        {
            stateLabel = "Brezza";
            if (snap.startleFlash > 0.20f)
            {
                stateLabel = "Uccelli in fuga!";
                stateCol = MiMOLookAndFeel::crayonPeach;
            }
            else if (snap.gustLvl > 0.44f)
            {
                stateLabel = "Raffica forte";
                stateCol = MiMOLookAndFeel::crayonOchre;
            }
            else if (snap.birdPres > 0.25f)
            {
                stateLabel = "Quiete • Uccelli";
                stateCol = MiMOLookAndFeel::crayonMint;
            }
        }

        const juce::Rectangle<float> statusBadge(pad.getX() + 6.0f, pad.getY() + 6.0f, isHybrid ? 136.0f : 112.0f, 17.0f);
        g.setColour(juce::Colour(0xCC091018));
        g.fillRoundedRectangle(statusBadge, 4.0f);
        g.setColour(stateCol);
        g.setFont(juce::Font(8.8f, juce::Font::bold));
        g.drawText(stateLabel, statusBadge.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);

        const juce::Rectangle<float> srcBadge(pad.getRight() - 68.0f, pad.getY() + 6.0f, 62.0f, 17.0f);
        g.setColour(juce::Colour(0xCC091018));
        g.fillRoundedRectangle(srcBadge, 4.0f);
        g.setColour(juce::Colours::white.withAlpha(0.82f));
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(sourceNameForCode(snap.sourceCode), srcBadge.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
    }

    g.setColour(accent.withAlpha(0.55f));
    g.drawRoundedRectangle(pad, 7.0f, 1.2f);

    // 5 Manopole fisiche sotto il Pad XY
    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.nodeId != node.id) continue;
        for (const auto& p : node.directParams)
        {
            if (p.key != kh.paramKey) continue;
            MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), accent,
                                            p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
            break;
        }
    }

    return true;
}

bool WindModuleUi::handleMouseDownIfHandled(MainComponent& comp,
                                            CanvasNode& node,
                                            const juce::Point<float>& worldPt,
                                            const juce::MouseEvent& /*e*/)
{
    if (!isHandledId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);

    // Toggle pillola DITA in testata
    if (getDitaPillRect(box).contains(worldPt))
    {
        if (auto* wind = findWindProc(comp, node.id))
            wind->setFingerModEnabled(!wind->isFingerModEnabled());
        else if (auto* harp = findHarpProc(comp, node.id))
            harp->setFingerModEnabled(!harp->isFingerModEnabled());
        else if (auto* hybrid = findHybridProc(comp, node.id))
            hybrid->setFingerModEnabled(!hybrid->isFingerModEnabled());
        else
            return false;

        comp.repaint();
        return true;
    }

    // Toggle pillola MIC in testata
    if (getMicPillRect(box).contains(worldPt))
    {
        if (auto* wind = findWindProc(comp, node.id))
            wind->setMicBreathEnabled(!wind->isMicBreathEnabled());
        else if (auto* harp = findHarpProc(comp, node.id))
            harp->setMicBreathEnabled(!harp->isMicBreathEnabled());
        else if (auto* hybrid = findHybridProc(comp, node.id))
            hybrid->setMicBreathEnabled(!hybrid->isMicBreathEnabled());
        else
            return false;

        comp.repaint();
        return true;
    }

    // Interazione diretta nel Pad XY del Vento
    const juce::Rectangle<float> pad = getPadRect(box);
    if (pad.contains(worldPt))
    {
        const float nx = juce::jlimit(0.0f, 1.0f, (worldPt.x - pad.getX()) / pad.getWidth());
        const float ny = juce::jlimit(0.0f, 1.0f, (pad.getBottom() - worldPt.y) / pad.getHeight());
        if (auto* wind = findWindProc(comp, node.id))
            wind->setPadXY(nx, ny, true);
        else if (auto* harp = findHarpProc(comp, node.id))
            harp->setPadXY(nx, ny, true);
        else if (auto* hybrid = findHybridProc(comp, node.id))
            hybrid->setPadXY(nx, ny, true);

        comp.dragMode = MainComponent::DragMode::InteractModule;
        comp.draggedNodeId = node.id;
        comp.repaint();
        return true;
    }

    return false;
}

bool WindModuleUi::handleMouseDragIfHandled(MainComponent& comp,
                                            CanvasNode& node,
                                            const juce::Point<float>& worldPt,
                                            const juce::MouseEvent& /*e*/)
{
    if (!isHandledId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const juce::Rectangle<float> pad = getPadRect(box);
    const float nx = juce::jlimit(0.0f, 1.0f, (worldPt.x - pad.getX()) / pad.getWidth());
    const float ny = juce::jlimit(0.0f, 1.0f, (pad.getBottom() - worldPt.y) / pad.getHeight());

    if (auto* wind = findWindProc(comp, node.id))
        wind->setPadXY(nx, ny, true);
    else if (auto* harp = findHarpProc(comp, node.id))
        harp->setPadXY(nx, ny, true);
    else if (auto* hybrid = findHybridProc(comp, node.id))
        hybrid->setPadXY(nx, ny, true);

    return true;
}

void WindModuleUi::handleMouseUpIfHandled(MainComponent& comp, CanvasNode& node)
{
    if (!isHandledId(node.id))
        return;

    if (auto* wind = findWindProc(comp, node.id))
        wind->setPadXY(wind->getTelemetryX(), wind->getTelemetryY(), false);
    else if (auto* harp = findHarpProc(comp, node.id))
        harp->setPadXY(harp->getTelemetryX(), harp->getTelemetryY(), false);
    else if (auto* hybrid = findHybridProc(comp, node.id))
        hybrid->setPadXY(hybrid->getTelemetryX(), hybrid->getTelemetryY(), false);
}

bool WindModuleUi::handleDoubleClickIfHandled(MainComponent& comp,
                                              CanvasNode& node,
                                              const juce::Point<float>& worldPt)
{
    if (!isHandledId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    if (getPadRect(box).contains(worldPt))
    {
        if (auto* wind = findWindProc(comp, node.id))
            wind->setParameter("calm_reset", 1.0f);
        else if (auto* harp = findHarpProc(comp, node.id))
            harp->setParameter("calm_reset", 1.0f);
        else if (auto* hybrid = findHybridProc(comp, node.id))
            hybrid->setParameter("calm_reset", 1.0f);

        comp.repaint();
        return true;
    }
    return false;
}

} // namespace mimo
