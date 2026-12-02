#include "CanvasStage14Modules.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Utilities/HarmonicDirectorNode.h"
#include "../Audio/Modules/Utilities/MasterClockDirectorNode.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{

static inline juce::Colour getChordGreen() noexcept { return juce::Colour(0xFF34A853); }
static inline juce::Colour getTrigOrange() noexcept { return juce::Colour(0xFFFF7A18); }
static inline juce::Colour getHarmViolet() noexcept { return juce::Colour(0xFF9C7CE3); }

static const char* getChordTypeShortName(int typeIdx) noexcept
{
    static const char* kTypes[8] = { "Maj", "Min", "7", "Maj7", "Min7", "Sus4", "Dim", "Aug" };
    return kTypes[juce::jlimit(0, 7, typeIdx)];
}

static const KnobParam* findDirectParam(const CanvasNode& node, const juce::String& key) noexcept
{
    for (const auto& p : node.directParams)
        if (p.key == key)
            return &p;
    return nullptr;
}

static void setDirectParamValue(CanvasNode& node, const juce::String& key, float val) noexcept
{
    for (auto& p : node.directParams)
    {
        if (p.key == key)
        {
            p.value = juce::jlimit(p.minVal, p.maxVal, val);
            break;
        }
    }
}

static void drawMuteLedWidget(juce::Graphics& g, float cx, float cy, bool isBypassed)
{
    const juce::Rectangle<float> led(cx - 5.5f, cy - 5.5f, 11.0f, 11.0f);
    g.setColour(isBypassed ? juce::Colour(0xFF4A443F) : juce::Colour(0xFF1E3A24));
    g.fillEllipse(led);
    g.setColour(isBypassed ? juce::Colour(0xFF888888) : juce::Colour(0xFF43A047));
    g.drawEllipse(led, 1.2f);
    g.setColour(isBypassed ? juce::Colour(0xFF666666) : juce::Colour(0xFF69F0AE));
    g.fillEllipse(led.reduced(2.0f));
    if (!isBypassed)
    {
        g.setColour(juce::Colours::white.withAlpha(0.85f));
        g.fillEllipse(cx - 2.5f, cy - 2.5f, 2.5f, 2.5f);
    }
}

static void drawPillBtn(juce::Graphics& g, const juce::Rectangle<float>& r, int seed,
                        const juce::String& text, juce::Colour accent, bool active, float fontSize = 9.5f)
{
    MiMOLookAndFeel::drawSketchBox(g, r, seed, accent, active ? 0.58f : 0.22f,
                                   juce::Colours::transparentBlack, active ? 1.4f : 1.0f, false, MiMOLookAndFeel::paperBg);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(fontSize, active ? juce::Font::bold : juce::Font::plain));
    g.drawText(text, r.toNearestInt(), juce::Justification::centred, true);
}

static void drawStage14Header(juce::Graphics& g, const CanvasNode& node, const juce::Rectangle<float>& box,
                              int seed, const juce::String& badgeText, const juce::String& titleText,
                              const juce::String& subText, juce::Colour accent, const juce::String& stpLabel)
{
    drawMuteLedWidget(g, box.getX() + 18.0f, box.getY() + 19.0f, node.isBypassed);

    const juce::Rectangle<float> badge(box.getX() + 30.0f, box.getY() + 10.0f, 52.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, badge, seed + 1, accent, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.8f, juce::Font::bold));
    g.drawText(badgeText, badge.toNearestInt(), juce::Justification::centred);

    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(titleText, static_cast<int>(box.getX() + 88), static_cast<int>(box.getY() + 6),
               static_cast<int>(box.getWidth() - 182), 18, juce::Justification::centredLeft, true);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.2f, juce::Font::plain));
    g.drawText(subText, static_cast<int>(box.getX() + 88), static_cast<int>(box.getY() + 23),
               static_cast<int>(box.getWidth() - 182), 14, juce::Justification::centredLeft, true);

    const auto pill = CanvasGraphHelper::getTriggerModePillBounds(box);
    const juce::Colour pCol = node.triggerInResetMode ? getTrigOrange() : MiMOLookAndFeel::crayonOchre;
    MiMOLookAndFeel::drawSketchBox(g, pill, seed + 77, pCol, node.triggerInResetMode ? 0.55f : 0.30f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText(node.triggerInResetMode ? "IN: RST" : stpLabel, pill.toNearestInt(), juce::Justification::centred);

    const juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);
}

// =============================================================================
// Geometria Widget 14.5 Harmonic Brain (Condivisa tra Paint e Click)
// =============================================================================
struct HarmonicLayout
{
    juce::Rectangle<float> rootPrev, rootNext, scalePrev, scaleNext, lcd;
    juce::Rectangle<float> btnAuto, btnPass, btnClear;
    std::array<juce::Rectangle<float>, 12> pitchBtns {};
    std::array<juce::Rectangle<float>, 4> suggestBtns {};
    std::array<juce::Rectangle<float>, 3> knobRects {};
    juce::Rectangle<float> tensionBox;

    static HarmonicLayout build(const juce::Rectangle<float>& b) noexcept
    {
        HarmonicLayout l;
        const float lx = b.getX() + 16.0f;
        const float rw = b.getWidth() - 32.0f;

        l.rootPrev  = { lx, b.getY() + 44.0f, 22.0f, 38.0f };
        l.lcd       = { lx + 25.0f, b.getY() + 44.0f, rw - 208.0f, 38.0f };
        l.rootNext  = { l.lcd.getRight() + 3.0f, b.getY() + 44.0f, 22.0f, 38.0f };
        l.scalePrev = { l.rootNext.getRight() + 5.0f, b.getY() + 44.0f, 20.0f, 38.0f };
        l.scaleNext = { l.scalePrev.getRight() + 2.0f, b.getY() + 44.0f, 20.0f, 38.0f };

        const float bx = l.scaleNext.getRight() + 6.0f;
        l.btnAuto   = { bx, b.getY() + 44.0f, 44.0f, 18.0f };
        l.btnPass   = { bx + 48.0f, b.getY() + 44.0f, 54.0f, 18.0f };
        l.btnClear  = { bx, b.getY() + 65.0f, 102.0f, 17.0f };

        const float pcGap = 3.0f;
        const float pcW = (rw - pcGap * 11.0f) / 12.0f;
        for (int i = 0; i < 12; ++i)
            l.pitchBtns[static_cast<size_t>(i)] = { lx + static_cast<float>(i) * (pcW + pcGap), b.getY() + 92.0f, pcW, 40.0f };

        const float sugGap = 6.0f;
        const float sugW = (rw - sugGap * 3.0f) / 4.0f;
        for (int i = 0; i < 4; ++i)
            l.suggestBtns[static_cast<size_t>(i)] = { lx + static_cast<float>(i) * (sugW + sugGap), b.getY() + 142.0f, sugW, 44.0f };

        l.knobRects[0] = { lx,         b.getY() + 196.0f, 62.0f, 76.0f };
        l.knobRects[1] = { lx + 68.0f, b.getY() + 196.0f, 62.0f, 76.0f };
        l.knobRects[2] = { lx + 136.0f,b.getY() + 196.0f, 62.0f, 76.0f };
        l.tensionBox   = { lx + 206.0f, b.getY() + 198.0f, rw - 206.0f, 72.0f };
        return l;
    }
};

// =============================================================================
// Geometria Widget 14.6a Clocked Master
// =============================================================================
struct ClockedLayout
{
    juce::Rectangle<float> btnRun, btnRst;
    juce::Rectangle<float> bpmMinus, bpmLcd, bpmPlus;
    std::array<juce::Rectangle<float>, 2> knobRects {};
    std::array<juce::Rectangle<float>, 3> chPrev {};
    std::array<juce::Rectangle<float>, 3> chNext {};
    std::array<juce::Rectangle<float>, 3> chRow {};

    static ClockedLayout build(const juce::Rectangle<float>& b) noexcept
    {
        ClockedLayout l;
        const float lx = b.getX() + 16.0f;
        const float rx = b.getRight() - 18.0f;

        l.btnRun   = { lx, b.getY() + 44.0f, 70.0f, 36.0f };
        l.btnRst   = { lx + 76.0f, b.getY() + 44.0f, 44.0f, 36.0f };
        l.bpmMinus = { lx + 126.0f, b.getY() + 44.0f, 22.0f, 36.0f };
        l.bpmPlus  = { rx - 22.0f, b.getY() + 44.0f, 22.0f, 36.0f };
        l.bpmLcd   = { l.bpmMinus.getRight() + 3.0f, b.getY() + 44.0f, l.bpmPlus.getX() - l.bpmMinus.getRight() - 6.0f, 36.0f };

        l.knobRects[0] = { lx + 2.0f,  b.getY() + 100.0f, 66.0f, 80.0f };
        l.knobRects[1] = { lx + 74.0f, b.getY() + 100.0f, 66.0f, 80.0f };

        const float chX = lx + 152.0f;
        const float chW = rx - chX;
        for (int i = 0; i < 3; ++i)
        {
            const float y0 = b.getY() + 94.0f + static_cast<float>(i) * 42.0f;
            l.chRow[static_cast<size_t>(i)]  = { chX, y0, chW, 34.0f };
            l.chPrev[static_cast<size_t>(i)] = { chX + 46.0f, y0 + 5.0f, 20.0f, 24.0f };
            l.chNext[static_cast<size_t>(i)] = { chX + chW - 24.0f, y0 + 5.0f, 20.0f, 24.0f };
        }
        return l;
    }
};

// =============================================================================
// Geometria Widget 14.6b Phrase-Seq Director
// =============================================================================
struct PhraseLayout
{
    juce::Rectangle<float> btnPlay, btnRst, btnMeter, btnLoop, btnRemBlk, btnAddBlk, statusLcd, knobBpm, progressBar;
    struct BlockBoxes
    {
        juce::Rectangle<float> card;
        juce::Rectangle<float> hdrJump;
        juce::Rectangle<float> typeBtn;
        juce::Rectangle<float> barsBtn;
        juce::Rectangle<float> slotBtn;
        juce::Rectangle<float> chordRootBtn;
        juce::Rectangle<float> chordTypeBtn;
    };
    std::array<BlockBoxes, dsp::PhraseDirectorNode::kMaxBlocks> blocks {};

    static PhraseLayout build(const juce::Rectangle<float>& b, int activeBlocks) noexcept
    {
        PhraseLayout l;
        const float lx = b.getX() + 16.0f;
        const float rx = b.getRight() - 18.0f;

        l.btnPlay   = { lx, b.getY() + 44.0f, 60.0f, 28.0f };
        l.btnRst    = { lx + 64.0f, b.getY() + 44.0f, 38.0f, 28.0f };
        l.btnMeter  = { lx + 106.0f, b.getY() + 44.0f, 40.0f, 28.0f };
        l.btnLoop   = { lx + 150.0f, b.getY() + 44.0f, 46.0f, 28.0f };

        l.btnAddBlk = { rx - 24.0f, b.getY() + 44.0f, 24.0f, 28.0f };
        l.btnRemBlk = { rx - 92.0f, b.getY() + 44.0f, 24.0f, 28.0f };
        l.statusLcd = { l.btnLoop.getRight() + 6.0f, b.getY() + 44.0f, l.btnRemBlk.getX() - l.btnLoop.getRight() - 12.0f, 28.0f };

        l.progressBar = { lx, b.getY() + 78.0f, rx - lx, 8.0f };
        l.knobBpm     = { lx + 2.0f, b.getY() + 98.0f, 66.0f, 82.0f };

        const float areaX = lx + 78.0f;
        const float areaW = rx - areaX;
        const int n = juce::jlimit(2, dsp::PhraseDirectorNode::kMaxBlocks, activeBlocks);
        const float gap = 6.0f;
        const float cardW = std::max(74.0f, (areaW - gap * static_cast<float>(n - 1)) / static_cast<float>(n));
        const float cardY = b.getY() + 94.0f;
        const float cardH = b.getBottom() - cardY - 14.0f;

        for (int i = 0; i < n; ++i)
        {
            const float cx = areaX + static_cast<float>(i) * (cardW + gap);
            auto& bk = l.blocks[static_cast<size_t>(i)];
            bk.card         = { cx, cardY, cardW, cardH };
            bk.hdrJump      = { cx + 3.0f, cardY + 3.0f,  cardW - 6.0f, 22.0f };
            bk.typeBtn      = { cx + 3.0f, cardY + 28.0f, cardW - 6.0f, 22.0f };
            bk.barsBtn      = { cx + 3.0f, cardY + 53.0f, cardW - 6.0f, 21.0f };
            bk.slotBtn      = { cx + 3.0f, cardY + 77.0f, cardW - 6.0f, 22.0f };
            const float hw  = (cardW - 9.0f) * 0.5f;
            bk.chordRootBtn = { cx + 3.0f, cardY + 102.0f, hw, 24.0f };
            bk.chordTypeBtn = { cx + 6.0f + hw, cardY + 102.0f, hw, 24.0f };
        }
        return l;
    }
};

} // namespace

// =============================================================================
// Identificatori & Topologia Pin
// =============================================================================
bool CanvasStage14Modules::isHarmonicDirectorId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("util-harmonic-brain") || id.containsIgnoreCase("harmonic-brain");
}

bool CanvasStage14Modules::isClockedMasterId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("util-clocked-master") || id.startsWithIgnoreCase("util-master-clock") ||
           id.containsIgnoreCase("clocked-master");
}

bool CanvasStage14Modules::isPhraseDirectorId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("util-phrase-director") || id.containsIgnoreCase("phrase-director");
}

bool CanvasStage14Modules::isStage14ModuleId(const juce::String& id) noexcept
{
    return isHarmonicDirectorId(id) || isClockedMasterId(id) || isPhraseDirectorId(id);
}

void CanvasStage14Modules::syncPhraseNodeWidth(CanvasNode& node, int activeBlocks) noexcept
{
    if (!isPhraseDirectorId(node.id))
        return;
    const int n = juce::jlimit(2, dsp::PhraseDirectorNode::kMaxBlocks, activeBlocks);
    node.phraseBlockCount = n;
    node.size.x = std::max(470.0f, 118.0f + static_cast<float>(n) * 86.0f);
    node.size.y = 256.0f;
}

void CanvasStage14Modules::collectPins(const CanvasNode& node, std::vector<PinHit>& pins)
{
    if (isHarmonicDirectorId(node.id))
    {
        // Ingressi Sinistra: MIDI IN, TRIG IN (STP|RST), CV Pitch IN, Sync Chord IN
        pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonLilac,
                         { node.pos.x, node.pos.y + 42.0f }, { -1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::MidiPentagon });
        pins.push_back({ node.id, "trigger:in", false, false, getTrigOrange(),
                         { node.pos.x, node.pos.y + 78.0f }, { -1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });
        pins.push_back({ node.id, "mod:in", false, true, MiMOLookAndFeel::crayonCyan,
                         { node.pos.x, node.pos.y + 114.0f }, { -1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::ModulationTri });
        pins.push_back({ node.id, "sync:chord", false, false, getChordGreen(),
                         { node.pos.x, node.pos.y + 150.0f }, { -1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::SyncSquare });

        // Uscite Destra: Sync Chord OUT, MIDI OUT, TRIG OUT, CV Scale OUT, CV Tension OUT
        pins.push_back({ node.id, "sync:chord", true, false, getChordGreen(),
                         { node.pos.x + node.size.x, node.pos.y + 40.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::SyncSquare });
        pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                         { node.pos.x + node.size.x, node.pos.y + 76.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::MidiPentagon });
        pins.push_back({ node.id, "trigger:out", true, false, getTrigOrange(),
                         { node.pos.x + node.size.x, node.pos.y + 112.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });
        pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonMint,
                         { node.pos.x + node.size.x, node.pos.y + 148.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::ModulationTri });
        pins.push_back({ node.id, "mod:tension", true, true, MiMOLookAndFeel::crayonPeach,
                         { node.pos.x + node.size.x, node.pos.y + 184.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::ModulationTri });
    }
    else if (isClockedMasterId(node.id))
    {
        // Ingressi Sinistra: Sync BPM IN (da Aria Condivisa o Buddy BPM) + TRIG IN (Tap Tempo o Reset)
        pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                         { node.pos.x, node.pos.y + 38.0f }, { -1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::SyncSquare });
        pins.push_back({ node.id, "trigger:in", false, false, getTrigOrange(),
                         { node.pos.x, node.pos.y + 74.0f }, { -1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });

        // Uscite Destra: Sync BPM, Div1, Div2, Div3, Reset Pulse, Phase CV
        pins.push_back({ node.id, "sync:bpm", true, false, MiMOLookAndFeel::crayonOchre,
                         { node.pos.x + node.size.x, node.pos.y + 40.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::SyncSquare });
        pins.push_back({ node.id, "trigger:div1", true, false, getTrigOrange(),
                         { node.pos.x + node.size.x, node.pos.y + 74.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });
        pins.push_back({ node.id, "trigger:div2", true, false, getTrigOrange(),
                         { node.pos.x + node.size.x, node.pos.y + 108.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });
        pins.push_back({ node.id, "trigger:div3", true, false, getTrigOrange(),
                         { node.pos.x + node.size.x, node.pos.y + 142.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });
        pins.push_back({ node.id, "trigger:reset", true, false, getTrigOrange(),
                         { node.pos.x + node.size.x, node.pos.y + 176.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });
        pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonOchre,
                         { node.pos.x + node.size.x, node.pos.y + 210.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::ModulationTri });
    }
    else if (isPhraseDirectorId(node.id))
    {
        // Ingressi Sinistra: Sync BPM IN, TRIG IN (Step Beat o Reset Song)
        pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                         { node.pos.x, node.pos.y + 52.0f }, { -1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::SyncSquare });
        pins.push_back({ node.id, "trigger:in", false, false, getTrigOrange(),
                         { node.pos.x, node.pos.y + 92.0f }, { -1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });

        // Uscite Destra: Sync Chord OUT, Sync BPM OUT, TRIG Section, TRIG Bar, Song Progress CV, Audio OUT
        pins.push_back({ node.id, "sync:chord", true, false, getChordGreen(),
                         { node.pos.x + node.size.x, node.pos.y + 42.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::SyncSquare });
        pins.push_back({ node.id, "sync:bpm", true, false, MiMOLookAndFeel::crayonOchre,
                         { node.pos.x + node.size.x, node.pos.y + 78.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::SyncSquare });
        pins.push_back({ node.id, "trigger:section", true, false, getTrigOrange(),
                         { node.pos.x + node.size.x, node.pos.y + 114.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });
        pins.push_back({ node.id, "trigger:bar", true, false, getTrigOrange(),
                         { node.pos.x + node.size.x, node.pos.y + 150.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::TriggerDiamond });
        pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonSage,
                         { node.pos.x + node.size.x, node.pos.y + 186.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::ModulationTri });
        pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                         { node.pos.x + node.size.x, node.pos.y + 222.0f }, { 1.0f, 0.0f },
                         MiMOLookAndFeel::PinShapeType::AudioCircle });

        // Ingressi Audio per singolo Blocco (sotto ogni blocco)
        const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
        const int nBlocks = juce::jlimit(2, dsp::PhraseDirectorNode::kMaxBlocks, node.phraseBlockCount);
        const auto lay = PhraseLayout::build(box, nBlocks);
        for (int i = 0; i < nBlocks; ++i)
        {
            const auto& bk = lay.blocks[static_cast<size_t>(i)];
            pins.push_back({ node.id, "audio:blk" + juce::String(i), false, false, MiMOLookAndFeel::fountainInk,
                             { bk.card.getCentreX(), box.getBottom() }, { 0.0f, 1.0f },
                             MiMOLookAndFeel::PinShapeType::AudioCircle });
        }
    }
}

bool CanvasStage14Modules::collectKnobs(const CanvasNode& node, std::vector<KnobHit>& list)
{
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    if (isHarmonicDirectorId(node.id))
    {
        const auto lay = HarmonicLayout::build(box);
        if (findDirectParam(node, "sens"))  list.push_back({ node.id, "direct", "sens",  lay.knobRects[0] });
        if (findDirectParam(node, "harm"))  list.push_back({ node.id, "direct", "harm",  lay.knobRects[1] });
        if (findDirectParam(node, "quant")) list.push_back({ node.id, "direct", "quant", lay.knobRects[2] });
        return true;
    }
    if (isClockedMasterId(node.id))
    {
        const auto lay = ClockedLayout::build(box);
        if (findDirectParam(node, "bpm"))   list.push_back({ node.id, "direct", "bpm",   lay.knobRects[0] });
        if (findDirectParam(node, "swing")) list.push_back({ node.id, "direct", "swing", lay.knobRects[1] });
        return true;
    }
    if (isPhraseDirectorId(node.id))
    {
        const auto lay = PhraseLayout::build(box, 4);
        if (findDirectParam(node, "bpm"))   list.push_back({ node.id, "direct", "bpm",   lay.knobBpm });
        return true;
    }
    return false;
}

bool CanvasStage14Modules::initCreatedNode(const CatalogItem& item, CanvasNode& node)
{
    if (isHarmonicDirectorId(item.id))
    {
        node.size = { 420.0f, 290.0f };
        if (node.crayonColour.isTransparent()) node.crayonColour = MiMOLookAndFeel::familyTempo;
        node.directParams.push_back({ "sens",  "Memoria",    0.0f, 100.0f, 70.0f, 70.0f, "%", true });
        node.directParams.push_back({ "harm",  "Voicing",    0.0f, 3.0f,   1.0f,  1.0f,  "",  true });
        node.directParams.push_back({ "quant", "Attraz.",    0.0f, 100.0f, 85.0f, 85.0f, "%", true });
        return true;
    }
    if (isClockedMasterId(item.id))
    {
        node.size = { 348.0f, 252.0f };
        if (node.crayonColour.isTransparent()) node.crayonColour = MiMOLookAndFeel::familyTempo;
        node.directParams.push_back({ "bpm",   "BPM",   30.0f, 300.0f, 120.0f, 120.0f, "BPM", true });
        node.directParams.push_back({ "swing", "Swing", 0.0f,  75.0f,  0.0f,   0.0f,   "%",   true });
        return true;
    }
    if (isPhraseDirectorId(item.id))
    {
        node.size = { 470.0f, 256.0f };
        if (node.crayonColour.isTransparent()) node.crayonColour = MiMOLookAndFeel::familyMix;
        node.directParams.push_back({ "bpm", "BPM", 30.0f, 300.0f, 120.0f, 120.0f, "BPM", true });
        return true;
    }
    return false;
}

// =============================================================================
// Propagazione UI Master -> Target
// =============================================================================
void CanvasStage14Modules::propagateBpmUiFromNode(MainComponent& comp, const juce::String& srcNodeId, float newBpm)
{
    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId == srcNodeId && c.sourcePinId.startsWith("sync:bpm"))
        {
            for (auto& tn : comp.nodes)
            {
                if (tn.id == c.targetNodeId)
                    setDirectParamValue(tn, "bpm", newBpm);
            }
        }
    }
    comp.audioEngine.setNodeBpm(srcNodeId, newBpm);
}

void CanvasStage14Modules::propagateChordUiFromNode(MainComponent& comp, const juce::String& srcNodeId, int root, int chordType)
{
    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId == srcNodeId && c.sourcePinId.startsWith("sync:chord"))
        {
            for (auto& tn : comp.nodes)
            {
                if (tn.id == c.targetNodeId)
                {
                    setDirectParamValue(tn, "root", static_cast<float>(root));
                    setDirectParamValue(tn, "type", static_cast<float>(chordType));
                }
            }
        }
    }
    comp.audioEngine.setNodeChord(srcNodeId, root, chordType);
}

// =============================================================================
// Rendering Modern Flat & Pastel (14.5 + 14.6)
// =============================================================================
bool CanvasStage14Modules::paintNodeIfHandled(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                              const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    if (!isStage14ModuleId(node.id))
        return false;

    const auto fam = ThemeManager::classifyNodeFamily(node);
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, fam, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);

    if (isHarmonicDirectorId(node.id))
    {
        const auto lay = HarmonicLayout::build(box);
        const auto st = comp.audioEngine.getHarmonicUiState(node.id);
        drawStage14Header(g, node, box, seed, "HELIO",
                          node.label.isNotEmpty() ? node.label : "Harmonic Brain",
                          juce::String(juce::CharPointer_UTF8("Analisi Tonale Real-Time \xe2\x80\xa2 Consonanza")),
                          getHarmViolet(), "IN: STP");

        drawPillBtn(g, lay.rootPrev, seed + 2, "<", getHarmViolet(), false, 11.0f);
        drawPillBtn(g, lay.rootNext, seed + 3, ">", getHarmViolet(), false, 11.0f);
        drawPillBtn(g, lay.scalePrev, seed + 4, "-", getChordGreen(), false, 11.0f);
        drawPillBtn(g, lay.scaleNext, seed + 5, "+", getChordGreen(), false, 11.0f);

        // LCD Tonalita + Scala Attiva
        g.setColour(juce::Colour(0xFF171324));
        g.fillRoundedRectangle(lay.lcd, 5.0f);
        MiMOLookAndFeel::drawSketchBox(g, lay.lcd, seed + 6, getHarmViolet(), 0.28f, juce::Colours::transparentBlack);

        const juce::String keyLabel = dsp::HarmonicDirectorNode::getNoteName(st.root) + " "
                                    + dsp::HarmonicDirectorNode::getScaleName(st.scaleIdx);
        g.setColour(getHarmViolet().brighter(0.35f));
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        g.drawText(keyLabel, lay.lcd.toNearestInt().withTrimmedBottom(12), juce::Justification::centred, true);

        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.9f));
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        const juce::String subInfo = "CONF " + juce::String(st.confidencePct) + "%  |  ACT: "
                                   + dsp::HarmonicDirectorNode::getNoteName(st.chordRoot)
                                   + getChordTypeShortName(st.chordType);
        g.drawText(subInfo, lay.lcd.toNearestInt().withTrimmedTop(21), juce::Justification::centred, true);

        drawPillBtn(g, lay.btnAuto, seed + 7, "AUTO", MiMOLookAndFeel::crayonSage, st.autoKey, 8.2f);
        drawPillBtn(g, lay.btnPass, seed + 8, "PASS", MiMOLookAndFeel::crayonCyan, st.melodyPass, 8.2f);
        drawPillBtn(g, lay.btnClear, seed + 9, "CLR MEM", MiMOLookAndFeel::crayonCherry, false, 8.0f);

        // Matrice 12 Note (Heat Melodica + Scala + Accordo Attivo + Cliccabile per Audition!)
        for (int pc = 0; pc < 12; ++pc)
        {
            const auto& r = lay.pitchBtns[static_cast<size_t>(pc)];
            const int degOffset = (pc - st.root + 12) % 12;
            const bool inScale = ((st.scaleMask >> degOffset) & 1u) != 0;
            const int chOffset = (pc - st.chordRoot + 12) % 12;
            const bool inChord = ((st.chordMask >> chOffset) & 1u) != 0;
            const bool isLastNote = (pc == st.lastNotePc);
            const float heat = juce::jlimit(0.0f, 1.0f, st.pitchHeat[pc]);

            const juce::Colour cellCol = inChord ? getChordGreen()
                                       : (inScale ? getHarmViolet() : MiMOLookAndFeel::inkMuted);
            MiMOLookAndFeel::drawSketchBox(g, r, seed + 20 + pc, cellCol,
                                           inChord ? 0.50f : (inScale ? 0.28f : 0.08f),
                                           isLastNote ? MiMOLookAndFeel::crayonOchre : juce::Colours::transparentBlack,
                                           inChord ? 1.5f : 1.0f, false, MiMOLookAndFeel::paperBg);

            // Barra verticale memoria melodica sul fondo del tasto
            if (heat > 0.03f)
            {
                const float bh = (r.getHeight() - 18.0f) * heat;
                g.setColour(cellCol.withAlpha(0.65f));
                g.fillRoundedRectangle(r.getX() + 3.0f, r.getBottom() - 3.0f - bh, r.getWidth() - 6.0f, bh, 2.0f);
            }

            g.setColour(inScale || inChord ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, (inChord || isLastNote) ? juce::Font::bold : juce::Font::plain));
            g.drawText(dsp::HarmonicDirectorNode::getNoteName(pc), r.toNearestInt().withHeight(18), juce::Justification::centred);
        }

        // 4 Card Accordi Consonanti Consigliati (Cliccabili!)
        for (int i = 0; i < 4; ++i)
        {
            const auto& sr = lay.suggestBtns[static_cast<size_t>(i)];
            const auto& s = st.suggestions[i];
            const bool isCurrent = (s.root == st.chordRoot && s.chordType == st.chordType);
            MiMOLookAndFeel::drawSketchBox(g, sr, seed + 40 + i, getChordGreen(),
                                           isCurrent ? 0.62f : 0.24f,
                                           isCurrent ? getChordGreen().withAlpha(0.55f) : juce::Colours::transparentBlack,
                                           isCurrent ? 1.8f : 1.1f, false, MiMOLookAndFeel::paperBg);

            const juce::String chTitle = dsp::HarmonicDirectorNode::getNoteName(s.root) + " "
                                       + getChordTypeShortName(s.chordType);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText(dsp::HarmonicDirectorNode::getRomanDegreeLabel(s.degreeIdx),
                       static_cast<int>(sr.getX() + 4), static_cast<int>(sr.getY() + 2), 28, 13, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.drawText(juce::String(s.scorePct) + "%",
                       static_cast<int>(sr.getRight() - 32), static_cast<int>(sr.getY() + 2), 28, 13, juce::Justification::centredRight);

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.5f, juce::Font::bold));
            g.drawText(chTitle, sr.toNearestInt().withTrimmedTop(13), juce::Justification::centred, true);
        }

        // 3 Manopole Crayon + Indicatore Tensione Armonica
        const float sensNorm = findDirectParam(node, "sens") ? findDirectParam(node, "sens")->getNormalized() : 0.70f;
        const float harmNorm = findDirectParam(node, "harm") ? findDirectParam(node, "harm")->getNormalized() : 0.33f;
        const float quantNorm = findDirectParam(node, "quant") ? findDirectParam(node, "quant")->getNormalized() : 0.85f;
        const int harmIdx = juce::jlimit(0, 3, juce::roundToInt(harmNorm * 3.0f));
        static const char* kVoicLabels[4] = { "Triad", "7th", "Wide", "Bass7" };

        MiMOLookAndFeel::drawCrayonKnob(g, lay.knobRects[0], sensNorm, getHarmViolet(), "MEM",
                                        juce::String(juce::roundToInt(sensNorm * 100.0f)) + "%", seed + 50);
        MiMOLookAndFeel::drawCrayonKnob(g, lay.knobRects[1], harmNorm, getChordGreen(), "VOIC",
                                        kVoicLabels[harmIdx], seed + 51);
        MiMOLookAndFeel::drawCrayonKnob(g, lay.knobRects[2], quantNorm, MiMOLookAndFeel::crayonCyan, "QUANT",
                                        juce::String(juce::roundToInt(quantNorm * 100.0f)) + "%", seed + 52);

        MiMOLookAndFeel::drawSketchBox(g, lay.tensionBox, seed + 60, MiMOLookAndFeel::crayonPeach, 0.22f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("TENSIONE ARMONICA: " + juce::String(juce::roundToInt(st.tension * 100.0f)) + "%",
                   static_cast<int>(lay.tensionBox.getX() + 8), static_cast<int>(lay.tensionBox.getY() + 6),
                   static_cast<int>(lay.tensionBox.getWidth() - 16), 14, juce::Justification::centredLeft);

        const juce::Rectangle<float> barBg(lay.tensionBox.getX() + 8.0f, lay.tensionBox.getY() + 24.0f,
                                           lay.tensionBox.getWidth() - 16.0f, 10.0f);
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.12f));
        g.fillRoundedRectangle(barBg, 4.0f);
        const juce::Colour tCol = st.tension > 0.65f ? MiMOLookAndFeel::crayonCherry
                                : (st.tension > 0.3f ? MiMOLookAndFeel::crayonOchre : getChordGreen());
        g.setColour(tCol);
        g.fillRoundedRectangle(barBg.withWidth(std::max(4.0f, barBg.getWidth() * juce::jlimit(0.0f, 1.0f, st.tension))), 4.0f);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(8.2f, juce::Font::plain));
        g.drawText(juce::String(juce::CharPointer_UTF8("OUT: sync:chord \xe2\x80\xa2 midi \xe2\x80\xa2 mod:tension")),
                   static_cast<int>(lay.tensionBox.getX() + 8), static_cast<int>(lay.tensionBox.getBottom() - 22),
                   static_cast<int>(lay.tensionBox.getWidth() - 16), 16, juce::Justification::centredLeft, true);
        return true;
    }

    if (isClockedMasterId(node.id))
    {
        const auto lay = ClockedLayout::build(box);
        const auto st = comp.audioEngine.getClockedUiState(node.id);
        drawStage14Header(g, node, box, seed, "CLK DIV",
                          node.label.isNotEmpty() ? node.label : "Clock Divider (3ch)",
                          juce::String(juce::CharPointer_UTF8("Divisore 3 Canali \xe2\x80\xa2 Sync Progetto / Tap")),
                          MiMOLookAndFeel::crayonOchre, "IN: SYNC");

        drawPillBtn(g, lay.btnRun, seed + 2, st.playing ? "STOP" : "RUN",
                    st.playing ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonOchre, st.playing, 10.5f);
        drawPillBtn(g, lay.btnRst, seed + 3, "RST", getTrigOrange(), false, 10.0f);
        drawPillBtn(g, lay.bpmMinus, seed + 4, "-", MiMOLookAndFeel::crayonOchre, false, 12.0f);
        drawPillBtn(g, lay.bpmPlus,  seed + 5, "+", MiMOLookAndFeel::crayonOchre, false, 12.0f);

        g.setColour(juce::Colour(0xFF1A1610));
        g.fillRoundedRectangle(lay.bpmLcd, 5.0f);
        MiMOLookAndFeel::drawSketchBox(g, lay.bpmLcd, seed + 6, MiMOLookAndFeel::crayonOchre, 0.25f, juce::Colours::transparentBlack);
        g.setColour(MiMOLookAndFeel::crayonOchre.brighter(0.25f));
        g.setFont(juce::Font(14.5f, juce::Font::bold));
        g.drawText(juce::String(st.bpm, 1) + " BPM", lay.bpmLcd.toNearestInt(), juce::Justification::centred);

        const float bpmNorm = findDirectParam(node, "bpm") ? findDirectParam(node, "bpm")->getNormalized()
                                                           : juce::jlimit(0.0f, 1.0f, (st.bpm - 30.0f) / 270.0f);
        const float swNorm  = findDirectParam(node, "swing") ? findDirectParam(node, "swing")->getNormalized() : 0.0f;
        MiMOLookAndFeel::drawCrayonKnob(g, lay.knobRects[0], bpmNorm, MiMOLookAndFeel::crayonOchre, "BPM",
                                        juce::String(juce::roundToInt(st.bpm)), seed + 10);
        MiMOLookAndFeel::drawCrayonKnob(g, lay.knobRects[1], swNorm, MiMOLookAndFeel::crayonPeach, "SWING",
                                        juce::String(juce::roundToInt(swNorm * 75.0f)) + "%", seed + 11);

        // 3 Canali Divisori / Moltiplicatori indipendenti con LED beat
        for (int ch = 0; ch < 3; ++ch)
        {
            const auto& row = lay.chRow[static_cast<size_t>(ch)];
            const float ledGlow = juce::jlimit(0.0f, 1.0f, st.ledGlow[ch]);
            MiMOLookAndFeel::drawSketchBox(g, row, seed + 20 + ch, getTrigOrange(), 0.14f + ledGlow * 0.30f);

            const juce::Rectangle<float> led(row.getX() + 7.0f, row.getCentreY() - 5.0f, 10.0f, 10.0f);
            g.setColour(juce::Colour(0xFF2B1C10));
            g.fillEllipse(led);
            g.setColour(getTrigOrange().withAlpha(0.25f + ledGlow * 0.75f));
            g.fillEllipse(led.reduced(1.5f));

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText("CH" + juce::String(ch + 1), static_cast<int>(row.getX() + 20), static_cast<int>(row.getY()),
                       26, static_cast<int>(row.getHeight()), juce::Justification::centredLeft);

            drawPillBtn(g, lay.chPrev[static_cast<size_t>(ch)], seed + 30 + ch, "<", getTrigOrange(), false, 10.0f);
            drawPillBtn(g, lay.chNext[static_cast<size_t>(ch)], seed + 40 + ch, ">", getTrigOrange(), false, 10.0f);

            const juce::Rectangle<float> ratioLcd(lay.chPrev[static_cast<size_t>(ch)].getRight() + 3.0f, row.getY() + 5.0f,
                                                  lay.chNext[static_cast<size_t>(ch)].getX() - lay.chPrev[static_cast<size_t>(ch)].getRight() - 6.0f, 24.0f);
            g.setColour(juce::Colour(0xFF181410));
            g.fillRoundedRectangle(ratioLcd, 4.0f);
            g.setColour(MiMOLookAndFeel::crayonOchre.brighter(0.25f));
            g.setFont(juce::Font(11.0f, juce::Font::bold));
            g.drawText(dsp::ClockedMasterNode::getShortRatioLabel(st.ratioIdx[ch]), ratioLcd.toNearestInt(), juce::Justification::centred);
        }

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(8.5f, juce::Font::plain));
        g.drawText(juce::String(juce::CharPointer_UTF8("In sync:bpm \xe2\x80\xa2 div1/2/3 \xe2\x80\xa2 rst")),
                   static_cast<int>(box.getX() + 16), static_cast<int>(box.getBottom() - 22),
                   static_cast<int>(box.getWidth() - 32), 14, juce::Justification::centredLeft);
        return true;
    }

    if (isPhraseDirectorId(node.id))
    {
        const auto st = comp.audioEngine.getPhraseUiState(node.id);
        const auto lay = PhraseLayout::build(box, st.activeBlocks);
        drawStage14Header(g, node, box, seed, "PHRASE",
                          node.label.isNotEmpty() ? node.label : "Phrase-Seq Director",
                          juce::String(juce::CharPointer_UTF8("Regia Struttura Brano \xe2\x80\xa2 Cambio Scene Auto")),
                          MiMOLookAndFeel::crayonSage, "IN: STP");

        drawPillBtn(g, lay.btnPlay,  seed + 2, st.playing ? "STOP" : "PLAY",
                    st.playing ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonOchre, st.playing, 10.0f);
        drawPillBtn(g, lay.btnRst,   seed + 3, "RST", getTrigOrange(), false, 9.5f);
        drawPillBtn(g, lay.btnMeter, seed + 4, juce::String(st.beatsPerBar) + "/4", MiMOLookAndFeel::crayonCyan, false, 9.5f);
        drawPillBtn(g, lay.btnLoop,  seed + 5, st.loopSong ? "LOOP" : "1x", MiMOLookAndFeel::crayonSage, st.loopSong, 9.5f);

        drawPillBtn(g, lay.btnRemBlk, seed + 6, "-", MiMOLookAndFeel::crayonCherry, false, 11.5f);
        drawPillBtn(g, lay.btnAddBlk, seed + 7, "+", MiMOLookAndFeel::crayonSage, false, 11.5f);
        const juce::Rectangle<float> blkCountBox(lay.btnRemBlk.getRight() + 3.0f, lay.btnRemBlk.getY(),
                                                 lay.btnAddBlk.getX() - lay.btnRemBlk.getRight() - 6.0f, lay.btnRemBlk.getHeight());
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(juce::String(st.activeBlocks) + " BLK", blkCountBox.toNearestInt(), juce::Justification::centred);

        g.setColour(juce::Colour(0xFF131B16));
        g.fillRoundedRectangle(lay.statusLcd, 5.0f);
        g.setColour(MiMOLookAndFeel::crayonSage.brighter(0.30f));
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        const juce::String statusTxt = "B" + juce::String(st.currentBlock + 1)
                                     + " (" + dsp::PhraseDirectorNode::getSectionName(st.blocks[st.currentBlock].sectionType) + ")  |  "
                                     + "BAR " + juce::String(st.currentBar + 1) + "/" + juce::String(st.blocks[st.currentBlock].bars)
                                     + "  |  ." + juce::String(st.currentBeat + 1);
        g.drawText(statusTxt, lay.statusLcd.toNearestInt(), juce::Justification::centred, true);

        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.12f));
        g.fillRoundedRectangle(lay.progressBar, 3.0f);
        g.setColour(MiMOLookAndFeel::crayonSage);
        g.fillRoundedRectangle(lay.progressBar.withWidth(std::max(6.0f, lay.progressBar.getWidth() * juce::jlimit(0.0f, 1.0f, st.progress))), 3.0f);

        const float bpmNorm = findDirectParam(node, "bpm") ? findDirectParam(node, "bpm")->getNormalized()
                                                           : juce::jlimit(0.0f, 1.0f, (st.bpm - 30.0f) / 270.0f);
        MiMOLookAndFeel::drawCrayonKnob(g, lay.knobBpm, bpmNorm, MiMOLookAndFeel::crayonSage, "BPM",
                                        juce::String(juce::roundToInt(st.bpm)), seed + 12);

        // Card delle Sezioni Strutturali (2..8 Blocchi)
        static const juce::Colour kSecCols[8] = {
            MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonOchre,
            MiMOLookAndFeel::crayonPeach, MiMOLookAndFeel::crayonLilac, MiMOLookAndFeel::crayonCherry,
            MiMOLookAndFeel::crayonMint, MiMOLookAndFeel::crayonCyan
        };

        for (int i = 0; i < st.activeBlocks && i < dsp::PhraseDirectorNode::kMaxBlocks; ++i)
        {
            const auto& bk = lay.blocks[static_cast<size_t>(i)];
            const auto& bd = st.blocks[i];
            const bool isCur = (i == st.currentBlock);
            const juce::Colour secCol = kSecCols[juce::jlimit(0, 7, bd.sectionType)];

            MiMOLookAndFeel::drawSketchBox(g, bk.card, seed + 80 + i, secCol, isCur ? 0.45f : 0.16f,
                                           isCur ? MiMOLookAndFeel::crayonOchre.withAlpha(0.55f) : juce::Colours::transparentBlack,
                                           isCur ? 2.0f : 1.0f, false, MiMOLookAndFeel::paperBg);

            drawPillBtn(g, bk.hdrJump, seed + 90 + i, "GO #" + juce::String(i + 1), secCol, isCur, 8.8f);
            drawPillBtn(g, bk.typeBtn, seed + 100 + i, dsp::PhraseDirectorNode::getSectionName(bd.sectionType), secCol, false, 8.5f);
            drawPillBtn(g, bk.barsBtn, seed + 110 + i, juce::String(bd.bars) + " BAR", MiMOLookAndFeel::crayonOchre, false, 8.5f);

            const juce::String slotStr = (bd.sceneSlot >= 0) ? ("SCENA S" + juce::String(bd.sceneSlot + 1)) : "S: --";
            drawPillBtn(g, bk.slotBtn, seed + 120 + i, slotStr, MiMOLookAndFeel::crayonCyan, bd.sceneSlot >= 0, 8.3f);

            drawPillBtn(g, bk.chordRootBtn, seed + 130 + i, dsp::HarmonicDirectorNode::getNoteName(bd.chordRoot), getChordGreen(), false, 8.8f);
            drawPillBtn(g, bk.chordTypeBtn, seed + 140 + i, getChordTypeShortName(bd.chordType), getChordGreen(), false, 8.5f);

            // Indicatore Audio IN per blocco sotto la card
            g.setColour(isCur ? MiMOLookAndFeel::crayonSage.brighter(0.25f) : MiMOLookAndFeel::inkMuted.withAlpha(0.75f));
            g.setFont(juce::Font(7.8f, isCur ? juce::Font::bold : juce::Font::plain));
            g.drawText(isCur ? "AUD IN (ON)" : "AUD IN",
                       static_cast<int>(bk.card.getX()), static_cast<int>(bk.card.getBottom() - 14.0f),
                       static_cast<int>(bk.card.getWidth()), 12, juce::Justification::centred);
        }

        // Grip di ridimensionamento sul bordo destro (allunga/accorcia per aggiungere/togliere blocchi)
        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.45f));
        g.drawLine(box.getRight() - 6.0f, box.getBottom() - 14.0f, box.getRight() - 3.0f, box.getBottom() - 14.0f, 1.4f);
        g.drawLine(box.getRight() - 6.0f, box.getBottom() - 10.0f, box.getRight() - 3.0f, box.getBottom() - 10.0f, 1.4f);
        g.drawLine(box.getRight() - 6.0f, box.getBottom() - 6.0f,  box.getRight() - 3.0f, box.getBottom() - 6.0f,  1.4f);
        return true;
    }

    return false;
}

// =============================================================================
// Interazione Mouse (Click su Pulsanti, Scale Matrix, Suggest Cards, Blocchi)
// =============================================================================
bool CanvasStage14Modules::handleCommonHeaderClick(MainComponent& comp, CanvasNode& node, const juce::Rectangle<float>& box,
                                                   const juce::Point<float>& worldPt)
{
    const juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    if (closeBtn.contains(worldPt))
    {
        comp.deleteNode(node.id);
        return true;
    }

    const juce::Rectangle<float> muteHit(box.getX() + 10.0f, box.getY() + 11.0f, 16.0f, 16.0f);
    if (muteHit.contains(worldPt))
    {
        node.isBypassed = !node.isBypassed;
        comp.syncAudioRoutes();
        comp.repaint();
        return true;
    }

    if (CanvasGraphHelper::getTriggerModePillBounds(box).contains(worldPt))
    {
        node.triggerInResetMode = !node.triggerInResetMode;
        comp.audioEngine.setNodeTriggerMode(node.id, node.triggerInResetMode);
        comp.pushUndoSnapshot();
        comp.repaint();
        return true;
    }

    return false;
}

bool CanvasStage14Modules::handleMouseDownIfHandled(MainComponent& comp, CanvasNode& node,
                                                    const juce::Rectangle<float>& box, const juce::Point<float>& worldPt,
                                                    const juce::MouseEvent& /*e*/)
{
    if (!isStage14ModuleId(node.id))
        return false;

    if (handleCommonHeaderClick(comp, node, box, worldPt))
        return true;

    if (isHarmonicDirectorId(node.id))
    {
        const auto lay = HarmonicLayout::build(box);
        auto pushAction = [&](const juce::String& act, int arg) {
            comp.audioEngine.harmonicAction(node.id, act, arg);
            const auto after = comp.audioEngine.getHarmonicUiState(node.id);
            propagateChordUiFromNode(comp, node.id, after.chordRoot, after.chordType);
            comp.pushUndoSnapshot();
            comp.repaint();
        };

        if (lay.rootPrev.contains(worldPt))  { pushAction("stepRoot", -1); return true; }
        if (lay.rootNext.contains(worldPt))  { pushAction("stepRoot", +1); return true; }
        if (lay.scalePrev.contains(worldPt)) { pushAction("stepScale", -1); return true; }
        if (lay.scaleNext.contains(worldPt)) { pushAction("stepScale", +1); return true; }
        if (lay.btnAuto.contains(worldPt))   { comp.audioEngine.harmonicAction(node.id, "toggleAuto", 0); comp.repaint(); return true; }
        if (lay.btnPass.contains(worldPt))   { comp.audioEngine.harmonicAction(node.id, "togglePass", 0); comp.repaint(); return true; }
        if (lay.btnClear.contains(worldPt))  { pushAction("clear", 0); return true; }

        for (int pc = 0; pc < 12; ++pc)
        {
            if (lay.pitchBtns[static_cast<size_t>(pc)].contains(worldPt))
            {
                comp.audioEngine.harmonicAction(node.id, "audition", pc);
                const auto after = comp.audioEngine.getHarmonicUiState(node.id);
                propagateChordUiFromNode(comp, node.id, after.chordRoot, after.chordType);
                comp.repaint();
                return true;
            }
        }
        for (int i = 0; i < 4; ++i)
        {
            if (lay.suggestBtns[static_cast<size_t>(i)].contains(worldPt))
            {
                pushAction("suggest", i);
                return true;
            }
        }
        return false;
    }

    if (isClockedMasterId(node.id))
    {
        const auto lay = ClockedLayout::build(box);
        if (lay.btnRun.contains(worldPt))  { comp.audioEngine.clockedAction(node.id, "togglePlay"); comp.repaint(); return true; }
        if (lay.btnRst.contains(worldPt))  { comp.audioEngine.clockedAction(node.id, "restart"); comp.repaint(); return true; }

        if (lay.bpmMinus.contains(worldPt) || lay.bpmPlus.contains(worldPt))
        {
            const float delta = lay.bpmMinus.contains(worldPt) ? -1.0f : 1.0f;
            const auto st = comp.audioEngine.getClockedUiState(node.id);
            const float nextBpm = juce::jlimit(30.0f, 300.0f, std::round(st.bpm + delta));
            setDirectParamValue(node, "bpm", nextBpm);
            propagateBpmUiFromNode(comp, node.id, nextBpm);
            comp.pushUndoSnapshot();
            comp.repaint();
            return true;
        }

        for (int ch = 0; ch < 3; ++ch)
        {
            if (lay.chPrev[static_cast<size_t>(ch)].contains(worldPt))
            {
                comp.audioEngine.clockedAction(node.id, "stepRatio", ch, -1);
                comp.pushUndoSnapshot();
                comp.repaint();
                return true;
            }
            if (lay.chNext[static_cast<size_t>(ch)].contains(worldPt))
            {
                comp.audioEngine.clockedAction(node.id, "stepRatio", ch, +1);
                comp.pushUndoSnapshot();
                comp.repaint();
                return true;
            }
        }
        return false;
    }

    if (isPhraseDirectorId(node.id))
    {
        const auto st = comp.audioEngine.getPhraseUiState(node.id);
        const auto lay = PhraseLayout::build(box, st.activeBlocks);

        if (lay.btnPlay.contains(worldPt))  { comp.audioEngine.phraseAction(node.id, "togglePlay"); comp.repaint(); return true; }
        if (lay.btnRst.contains(worldPt))   { comp.audioEngine.phraseAction(node.id, "restart"); comp.repaint(); return true; }
        if (lay.btnMeter.contains(worldPt)) { comp.audioEngine.phraseAction(node.id, "toggleMeter"); comp.repaint(); return true; }
        if (lay.btnLoop.contains(worldPt))  { comp.audioEngine.phraseAction(node.id, "toggleLoop"); comp.repaint(); return true; }

        if (lay.btnAddBlk.contains(worldPt) || lay.btnRemBlk.contains(worldPt))
        {
            comp.audioEngine.phraseAction(node.id, lay.btnAddBlk.contains(worldPt) ? "addBlock" : "remBlock");
            const auto after = comp.audioEngine.getPhraseUiState(node.id);
            syncPhraseNodeWidth(node, after.activeBlocks);
            comp.pushUndoSnapshot();
            comp.repaint();
            return true;
        }

        for (int i = 0; i < st.activeBlocks && i < dsp::PhraseDirectorNode::kMaxBlocks; ++i)
        {
            const auto& bk = lay.blocks[static_cast<size_t>(i)];
            if (bk.hdrJump.contains(worldPt))
            {
                comp.audioEngine.phraseAction(node.id, "jump", i);
                const auto after = comp.audioEngine.getPhraseUiState(node.id);
                const auto& curBlk = after.blocks[after.currentBlock];
                propagateChordUiFromNode(comp, node.id, curBlk.chordRoot, curBlk.chordType);
                comp.repaint();
                return true;
            }
            if (bk.typeBtn.contains(worldPt))      { comp.audioEngine.phraseAction(node.id, "cycleType", i); comp.pushUndoSnapshot(); comp.repaint(); return true; }
            if (bk.barsBtn.contains(worldPt))      { comp.audioEngine.phraseAction(node.id, "cycleBars", i); comp.pushUndoSnapshot(); comp.repaint(); return true; }
            if (bk.slotBtn.contains(worldPt))      { comp.audioEngine.phraseAction(node.id, "cycleSlot", i); comp.pushUndoSnapshot(); comp.repaint(); return true; }
            if (bk.chordRootBtn.contains(worldPt) || bk.chordTypeBtn.contains(worldPt))
            {
                const int d = bk.chordTypeBtn.contains(worldPt) ? 1 : 0;
                comp.audioEngine.phraseAction(node.id, "cycleChord", i, d);
                const auto after = comp.audioEngine.getPhraseUiState(node.id);
                if (i == after.currentBlock)
                    propagateChordUiFromNode(comp, node.id, after.blocks[i].chordRoot, after.blocks[i].chordType);
                comp.pushUndoSnapshot();
                comp.repaint();
                return true;
            }
        }
        return false;
    }

    return false;
}

} // namespace mimo
