#include "BuddyBandUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Utilities/BuddyStyleDirectorNode.h"
#include "../Audio/Modules/Utilities/BuddyDrummerNode.h"
#include "../Audio/Modules/Utilities/BuddyBassistNode.h"
#include "../Audio/Modules/Utilities/BuddyPianoNode.h"
#include "../Audio/Modules/Utilities/BuddyGuitaristNode.h"
#include "../Audio/Modules/Utilities/BuddyMelodistNode.h"
#include "../Audio/Modules/Utilities/BuddyBandCasiotoneMap.h"
#include <unordered_map>
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{

struct DiffFlashState
{
    uint32_t lastRevision = 0u;
    double lastChangeMs = -10000.0;
    uint32_t mask = 0u;
};

std::unordered_map<std::string, DiffFlashState>& getDiffFlashMap()
{
    static std::unordered_map<std::string, DiffFlashState> map;
    return map;
}

float updateAndGetFlashAlpha(const juce::String& nodeId, uint32_t rev, uint32_t mask, uint32_t& outMask) noexcept
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    auto& st = getDiffFlashMap()[nodeId.toStdString()];
    if (rev != st.lastRevision)
    {
        st.lastRevision = rev;
        st.lastChangeMs = nowMs;
        st.mask = mask;
    }
    outMask = st.mask;
    const double elapsed = nowMs - st.lastChangeMs;
    if (elapsed >= 0.0 && elapsed < 360.0)
        return static_cast<float>(1.0 - elapsed / 360.0);
    return 0.0f;
}

void drawPillButton(juce::Graphics& g,
                    const juce::Rectangle<float>& r,
                    const juce::String& label,
                    bool active,
                    juce::Colour activeCol,
                    float fontSize = 8.2f)
{
    const juce::Colour col = active ? activeCol : MiMOLookAndFeel::inkMuted;
    g.setColour(col.withAlpha(active ? 0.28f : 0.12f));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(col.withAlpha(active ? 0.88f : 0.40f));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    g.setColour(active ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(fontSize, juce::Font::bold));
    g.drawText(label, r.toNearestInt(), juce::Justification::centred, true);
}

void drawDarkPill(juce::Graphics& g,
                  const juce::Rectangle<float>& r,
                  const juce::String& label,
                  bool active,
                  juce::Colour col)
{
    g.setColour(active ? col.withAlpha(0.28f) : juce::Colour(0xFF141A24));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(active ? col.withAlpha(0.90f) : juce::Colours::white.withAlpha(0.18f));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    g.setColour(active ? juce::Colours::white : juce::Colours::white.withAlpha(0.68f));
    g.setFont(juce::Font(8.2f, juce::Font::bold));
    g.drawText(label, r.toNearestInt(), juce::Justification::centred, true);
}

juce::Rectangle<float> getCloseBtnRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 24.0f, box.getY() + 8.0f, 17.0f, 17.0f };
}

juce::Rectangle<float> getFollowPillRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 154.0f, box.getY() + 8.0f, 46.0f, 17.0f };
}

juce::Rectangle<float> getLockPillRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 104.0f, box.getY() + 8.0f, 38.0f, 17.0f };
}

juce::Rectangle<float> getMidiPillRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 62.0f, box.getY() + 8.0f, 34.0f, 17.0f };
}

juce::Rectangle<float> getPlayerPanelRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 14.0f, box.getY() + 34.0f, box.getWidth() - 28.0f, 152.0f };
}

juce::Rectangle<float> getQuickInstBtnRect(const juce::Rectangle<float>& panel) noexcept
{
    return { panel.getRight() - 118.0f, panel.getBottom() - 22.0f, 112.0f, 18.0f };
}

juce::Rectangle<float> getCreaBandBtnRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 14.0f, box.getY() + 161.0f, 150.0f, 22.0f };
}

juce::Rectangle<float> getAutoTimbreBtnRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 170.0f, box.getY() + 161.0f, 114.0f, 22.0f };
}

const char* bassStyleName(int i) noexcept
{
    static constexpr const char* kNames[7] = { "Root Pulse", "Root-5th", "Oct Bounce", "Funk Sync", "Walk Jazz", "808 Glide", "Pedal" };
    return kNames[std::clamp(i, 0, 6)];
}

const char* pianoCompName(int i) noexcept
{
    static constexpr const char* kNames[7] = { "Pad", "Pop Block", "Stab", "Lazy Lo-Fi", "Arp", "Montuno", "Jazz Comp" };
    return kNames[std::clamp(i, 0, 6)];
}

const char* pianoVoicingName(int i) noexcept
{
    static constexpr const char* kNames[6] = { "Triade", "7a", "9a Color", "Shell 3-7", "Drop-2", "Open" };
    return kNames[std::clamp(i, 0, 5)];
}

const char* guitarTechName(int i) noexcept
{
    static constexpr const char* kNames[6] = { "Strum", "Funk Skank", "Reggae", "Rock Pwr", "Arpeggio", "Mute Pulse" };
    return kNames[std::clamp(i, 0, 5)];
}

const char* guitarVoicingName(int i) noexcept
{
    static constexpr const char* kNames[5] = { "Open", "Barre", "Power 5", "Funk High", "Arp" };
    return kNames[std::clamp(i, 0, 4)];
}

const char* melodyContourName(int i) noexcept
{
    static constexpr const char* kNames[5] = { "Arco", "Ascendente", "Discendente", "Onda", "Call&Resp" };
    return kNames[std::clamp(i, 0, 4)];
}

const char* fillModeName(int i) noexcept
{
    static constexpr const char* kNames[4] = { "Fill Off", "Fill 4B", "Fill 8B", "Fill Auto" };
    return kNames[std::clamp(i, 0, 3)];
}

const char* bassDegreeLabel(int deg) noexcept
{
    static constexpr const char* kLbl[7] = { "-", "R", "5", "8", "3", "7", "->" };
    return kLbl[std::clamp(deg, 0, 6)];
}

const char* strumSymbol(int act) noexcept
{
    static constexpr const char* kSym[5] = { ".", "D", "U", "X", "A" };
    return kSym[std::clamp(act, 0, 4)];
}

float readDirectParam(const CanvasNode& node, const juce::String& key, float fallback) noexcept
{
    for (const auto& p : node.directParams)
        if (p.key == key) return p.value;
    return fallback;
}

void drawPlayerCardChrome(juce::Graphics& g,
                          const CanvasNode& node,
                          const juce::Rectangle<float>& box,
                          int seed,
                          bool isNodeSelected,
                          juce::Colour glow,
                          juce::Colour accent,
                          bool followOn,
                          bool lockedOn,
                          bool connected)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, accent,
                                           node.isBypassed, isNodeSelected, glow);
    CanvasRenderer::drawMuteLed(g, box.getX() + 15.0f, box.getY() + 17.0f, node.isBypassed, seed);

    const auto closeBtn = getCloseBtnRect(box);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    drawPillButton(g, getFollowPillRect(box), followOn ? "FOLLOW" : "LOCAL", followOn, accent);
    drawPillButton(g, getLockPillRect(box),   "LOCK", lockedOn, MiMOLookAndFeel::crayonOchre);
    drawPillButton(g, getMidiPillRect(box),   "->MIDI", connected, MiMOLookAndFeel::crayonSage);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 26.0f), static_cast<int>(box.getY() + 7.0f),
               static_cast<int>(std::max(40.0f, box.getWidth() - 186.0f)), 18,
               juce::Justification::centredLeft, true);
}

void drawGlassBoxBanner(juce::Graphics& g,
                        const juce::Rectangle<float>& panel,
                        const juce::String& text,
                        float flashAlpha,
                        juce::Colour accent)
{
    const juce::Rectangle<float> banner(panel.getX() + 5.0f, panel.getY() + 4.0f, panel.getWidth() - 10.0f, 17.0f);
    const juce::Colour bg = (flashAlpha > 0.05f)
        ? juce::Colour(0xFF101620).interpolatedWith(MiMOLookAndFeel::crayonOchre, flashAlpha * 0.28f)
        : juce::Colour(0xFF101620);
    g.setColour(bg);
    g.fillRoundedRectangle(banner, 4.0f);
    g.setColour((flashAlpha > 0.05f ? MiMOLookAndFeel::crayonOchre : accent).withAlpha(0.55f + flashAlpha * 0.40f));
    g.drawRoundedRectangle(banner, 4.0f, 0.9f);
    g.setColour(juce::Colours::white.withAlpha(0.92f));
    g.setFont(juce::Font(8.4f, juce::Font::bold));
    g.drawText(text, banner.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
}

void drawQuickInstrumentFooter(juce::Graphics& g,
                               const juce::Rectangle<float>& panel,
                               bool connected,
                               const juce::String& statusHint,
                               juce::Colour accent)
{
    const float w = connected ? (panel.getWidth() - 12.0f) : (panel.getWidth() - 126.0f);
    g.setColour(juce::Colours::white.withAlpha(0.58f));
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    g.drawText(statusHint, static_cast<int>(panel.getX() + 6.0f), static_cast<int>(panel.getBottom() - 20.0f),
               static_cast<int>(std::max(40.0f, w)), 15, juce::Justification::centredLeft, true);

    if (!connected)
    {
        const auto btn = getQuickInstBtnRect(panel);
        g.setColour(accent.withAlpha(0.24f));
        g.fillRoundedRectangle(btn, 4.0f);
        g.setColour(accent.withAlpha(0.85f));
        g.drawRoundedRectangle(btn, 4.0f, 1.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(8.2f, juce::Font::bold));
        g.drawText("+ Crea Strumento", btn.toNearestInt(), juce::Justification::centred);
    }
}

} // namespace

// ============================================================================
// Processor Lookup Helpers (Member per MSVC friend access)
// ============================================================================
dsp::BuddyStyleDirectorNode* BuddyBandUi::findDirectorProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::BuddyStyleDirectorNode*>(gn->processor.get());
    return nullptr;
}

dsp::BuddyDrummerNode* BuddyBandUi::findDrummerProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::BuddyDrummerNode*>(gn->processor.get());
    return nullptr;
}

dsp::BuddyBassistNode* BuddyBandUi::findBassistProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::BuddyBassistNode*>(gn->processor.get());
    return nullptr;
}

dsp::BuddyPianoNode* BuddyBandUi::findPianoProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::BuddyPianoNode*>(gn->processor.get());
    return nullptr;
}

dsp::BuddyGuitaristNode* BuddyBandUi::findGuitarProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::BuddyGuitaristNode*>(gn->processor.get());
    return nullptr;
}

dsp::BuddyMelodistNode* BuddyBandUi::findMelodistProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::BuddyMelodistNode*>(gn->processor.get());
    return nullptr;
}

bool BuddyBandUi::hasOutgoingConnection(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId == nodeId && (c.sourcePinId == "midi:out" || c.sourcePinId.startsWith("trigger:")))
            return true;
    }
    return false;
}

void BuddyBandUi::syncParamFromProcessor(CanvasNode& node, const juce::String& key, float rawVal)
{
    for (auto& p : node.directParams)
        if (p.key == key) p.value = juce::jlimit(p.minVal, p.maxVal, rawVal);
}

void BuddyBandUi::createPairedInstrument(MainComponent& comp, CanvasNode& node)
{
    using namespace dsp::styles;
    BandRole role = BandRole::Melodist;
    if (isDrummerId(node.id))        role = BandRole::Drummer;
    else if (isBassistId(node.id))   role = BandRole::Bassist;
    else if (isPianoId(node.id))     role = BandRole::Piano;
    else if (isGuitaristId(node.id)) role = BandRole::Guitarist;

    // Cerca lo stile attivo da un Director eventualmente gia' collegato al Buddy
    int activeStyleIdx = 6; // Pop neutro come fallback se nessun Director e' collegato
    for (const auto& c : comp.cables)
    {
        if (c.targetNodeId == node.id && c.targetPinId == "sync:style")
        {
            if (auto* sd = findDirectorProc(comp, c.sourceNodeId))
            {
                activeStyleIdx = sd->getStyleIdx();
                break;
            }
        }
    }

    const auto preset = getBandCasiotonePreset(activeStyleIdx, role);
    const juce::String targetCatId = getCatalogIdForCategory(preset.categoryId);

    const CatalogItem* foundItem = nullptr;
    for (const auto& item : comp.instrumentCatalog)
    {
        if (item.id == targetCatId) { foundItem = &item; break; }
    }
    if (foundItem == nullptr)
        return;

    const juce::Point<float> spawnPos(node.pos.x + node.size.x + 54.0f, node.pos.y);
    auto instNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*foundItem, spawnPos, ++comp.fxCounter);
    instNode.id = foundItem->id + "-band-" + juce::String(++comp.fxCounter);
    instNode.catalogSourceId = foundItem->id;

    const juce::String srcBuddyId = node.id;
    const juce::String srcBuddyLabel = node.label;
    const juce::String instId = instNode.id;
    const juce::Colour instColour = instNode.crayonColour;

    comp.pushUndoSnapshot();
    comp.nodes.push_back(std::move(instNode));

    // Cavo singolo MIDI pulito (evita doppi trigger su Drummer SF2)
    {
        CanvasCable mc;
        mc.id = "cab-band-midi-" + juce::String(++comp.fxCounter);
        mc.sourceNodeId = srcBuddyId;
        mc.sourcePinId = "midi:out";
        mc.targetNodeId = instId;
        mc.targetPinId = "midi:in";
        mc.colour = MiMOLookAndFeel::crayonLilac;
        comp.cables.push_back(std::move(mc));
    }

    // Collega audio:out a una nuova linea del SongMixer se presente, altrimenti al MasterOut
    juce::String mixerId;
    juce::String mixerPin;
    for (auto& mn : comp.nodes)
    {
        if (mn.type == NodeType::SongMixer)
        {
            mixerPin = comp.addChannelToSongMixer(mn, preset.roleLabel, preset.mixerVolume, preset.mixerPan);
            if (mixerPin.isNotEmpty())
                mixerId = mn.id;
            break;
        }
    }
    if (mixerId.isNotEmpty() && mixerPin.isNotEmpty())
    {
        CanvasCable ac;
        ac.id = "cab-band-aud-" + juce::String(++comp.fxCounter);
        ac.sourceNodeId = instId;
        ac.sourcePinId = "audio:out";
        ac.targetNodeId = mixerId;
        ac.targetPinId = mixerPin;
        ac.colour = instColour;
        comp.cables.push_back(std::move(ac));
    }
    else
    {
        for (const auto& mn : comp.nodes)
        {
            if (mn.type == NodeType::MasterOut)
            {
                CanvasCable ac;
                ac.id = "cab-band-aud-" + juce::String(++comp.fxCounter);
                ac.sourceNodeId = instId;
                ac.sourcePinId = "audio:out";
                ac.targetNodeId = mn.id;
                ac.targetPinId = "audio:in";
                ac.colour = instColour;
                comp.cables.push_back(std::move(ac));
                break;
            }
        }
    }

    comp.syncAudioRoutes();
    comp.applyCt200ToneToNode(instId, preset.localPreset1Based, true, false);
    comp.syncTimelineTracksWithStudio();
    comp.showProjectToast("Casiotone (" + juce::String(preset.roleLabel) + ") collegato a " + srcBuddyLabel + "!");
    comp.repaint();
}

int BuddyBandUi::countLinkedBandBuddies(const MainComponent& comp, const juce::String& directorId) noexcept
{
    int count = 0;
    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId == directorId && c.sourcePinId == "sync:style")
        {
            if (isDrummerId(c.targetNodeId) || isBassistId(c.targetNodeId)
                || isPianoId(c.targetNodeId) || isGuitaristId(c.targetNodeId)
                || isMelodistId(c.targetNodeId))
            {
                ++count;
            }
        }
    }
    return count;
}

void BuddyBandUi::applyStyleTimbreToInstrumentNode(MainComponent& comp,
                                                  const juce::String& instNodeId,
                                                  int targetCatId,
                                                  int localPreset1Based)
{
    if (!instNodeId.startsWithIgnoreCase("ins-cat-"))
        return; // Preserva eventuali synth/VST diversi scelti manualmente dall'utente

    int nodeIdx = -1;
    for (int i = 0; i < static_cast<int>(comp.nodes.size()); ++i)
    {
        if (comp.nodes[static_cast<size_t>(i)].id == instNodeId)
        {
            nodeIdx = i;
            break;
        }
    }
    if (nodeIdx < 0)
        return;

    auto& node = comp.nodes[static_cast<size_t>(nodeIdx)];
    const int curCatId = CanvasGraphHelper::getLockedCategoryId(node);
    if (curCatId == targetCatId)
    {
        comp.applyCt200ToneToNode(node.id, localPreset1Based, true, false);
        return;
    }

    // Cambio categoria Casiotone in-place (es. Pop Piano ins-cat-01 -> Lo-Fi Rhodes ins-cat-02)
    const juce::String targetCatStr = dsp::styles::getCatalogIdForCategory(targetCatId);
    const CatalogItem* catItem = nullptr;
    for (const auto& item : comp.instrumentCatalog)
    {
        if (item.id == targetCatStr)
        {
            catItem = &item;
            break;
        }
    }

    const juce::String oldId = node.id;
    const juce::String newId = targetCatStr + "-band-" + juce::String(++comp.fxCounter);
    node.id = newId;
    node.catalogSourceId = targetCatStr;
    if (catItem != nullptr)
        node.crayonColour = catItem->colour;
    node.size.x = (targetCatId == 1) ? 403.0f : 352.0f;

    // Aggiorna pitch_bend se entriamo/usciamo da Cat 01 Piano
    bool hasPitch = false;
    for (const auto& dp : node.directParams)
        if (dp.key == "pitch_bend") { hasPitch = true; break; }
    if (targetCatId == 1 && !hasPitch)
        node.directParams.push_back({ "pitch_bend", "Pitch", -2.0f, 2.0f, 0.0f, 0.0f, " st", true });
    else if (targetCatId != 1 && hasPitch)
    {
        node.directParams.erase(std::remove_if(node.directParams.begin(), node.directParams.end(),
            [](const KnobParam& p) { return p.key == "pitch_bend"; }), node.directParams.end());
    }

    for (auto& c : comp.cables)
    {
        if (c.sourceNodeId == oldId) c.sourceNodeId = newId;
        if (c.targetNodeId == oldId) c.targetNodeId = newId;
    }
    for (auto& trk : comp.timeline.tracks)
    {
        if (trk.nodeId == oldId) trk.nodeId = newId;
        for (auto& aid : trk.attachedInstrumentIds)
            if (aid == oldId) aid = newId;
    }
    if (comp.selectedNodeId == oldId) comp.selectedNodeId = newId;
    for (auto& sid : comp.selectedNodeIds)
        if (sid == oldId) sid = newId;
    for (auto& grp : comp.groups)
    {
        for (auto& mid : grp.memberNodeIds)
            if (mid == oldId) mid = newId;
        for (auto& mid : grp.nodeIds)
            if (mid == oldId) mid = newId;
    }

    comp.syncAudioRoutes();
    comp.applyCt200ToneToNode(newId, localPreset1Based, true, false);
}

void BuddyBandUi::applyAutoTimbresForDirector(MainComponent& comp,
                                              const juce::String& directorId,
                                              int styleIdx,
                                              bool forceEvenIfAutoOff)
{
    auto* sd = findDirectorProc(comp, directorId);
    if (sd == nullptr)
        return;
    if (!forceEvenIfAutoOff && !sd->isAutoTimbreEnabled())
        return;

    struct PendingUpdate { juce::String instId; dsp::styles::BandRole role; };
    std::vector<PendingUpdate> updates;

    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId != directorId || c.sourcePinId != "sync:style")
            continue;

        dsp::styles::BandRole role = dsp::styles::BandRole::Melodist;
        if (isDrummerId(c.targetNodeId))        role = dsp::styles::BandRole::Drummer;
        else if (isBassistId(c.targetNodeId))   role = dsp::styles::BandRole::Bassist;
        else if (isPianoId(c.targetNodeId))     role = dsp::styles::BandRole::Piano;
        else if (isGuitaristId(c.targetNodeId)) role = dsp::styles::BandRole::Guitarist;
        else if (isMelodistId(c.targetNodeId))  role = dsp::styles::BandRole::Melodist;
        else continue;

        for (const auto& mc : comp.cables)
        {
            if (mc.sourceNodeId == c.targetNodeId && mc.sourcePinId == "midi:out"
                && mc.targetPinId == "midi:in" && mc.targetNodeId.startsWithIgnoreCase("ins-cat-"))
            {
                updates.push_back({ mc.targetNodeId, role });
                break;
            }
        }
    }

    if (updates.empty())
        return;

    for (const auto& u : updates)
    {
        const auto preset = dsp::styles::getBandCasiotonePreset(styleIdx, u.role);
        applyStyleTimbreToInstrumentNode(comp, u.instId, preset.categoryId, preset.localPreset1Based);
    }

    comp.syncTimelineTracksWithStudio();
    comp.repaint();
}

void BuddyBandUi::pollAutoTimbreUpdates(MainComponent& comp)
{
    static std::unordered_map<std::string, uint32_t> lastSeenSerial;
    for (size_t i = 0; i < comp.nodes.size(); ++i)
    {
        const juce::String nodeId = comp.nodes[i].id;
        if (!isStyleDirectorId(nodeId))
            continue;
        auto* sd = findDirectorProc(comp, nodeId);
        if (sd == nullptr)
            continue;

        const uint32_t curSerial = sd->getStyleChangeSerial();
        const std::string key = nodeId.toStdString();
        auto it = lastSeenSerial.find(key);
        if (it == lastSeenSerial.end())
        {
            lastSeenSerial[key] = curSerial;
            continue;
        }
        if (it->second != curSerial)
        {
            it->second = curSerial;
            syncParamFromProcessor(comp.nodes[i], "style", static_cast<float>(sd->getStyleIdx()));
            if (sd->isAutoTimbreEnabled())
                applyAutoTimbresForDirector(comp, nodeId, sd->getStyleIdx(), false);
        }
    }
}

void BuddyBandUi::realignBandLayout(MainComponent& comp, const juce::String& directorId)
{
    juce::Point<float> dirPos { 0.0f, 0.0f };
    juce::Point<float> dirSz { 350.0f, 284.0f };
    bool foundDir = false;
    for (const auto& n : comp.nodes)
    {
        if (n.id == directorId)
        {
            dirPos = n.pos;
            dirSz = n.size;
            foundDir = true;
            break;
        }
    }
    if (!foundDir) return;

    struct LinkedPair { juce::String buddyId; juce::String instId; int roleOrder = 4; };
    std::vector<LinkedPair> pairs;

    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId != directorId || c.sourcePinId != "sync:style")
            continue;
        int order = -1;
        if (isDrummerId(c.targetNodeId))        order = 0;
        else if (isBassistId(c.targetNodeId))   order = 1;
        else if (isPianoId(c.targetNodeId))     order = 2;
        else if (isGuitaristId(c.targetNodeId)) order = 3;
        else if (isMelodistId(c.targetNodeId))  order = 4;
        if (order < 0) continue;

        juce::String instId;
        for (const auto& mc : comp.cables)
        {
            if (mc.sourceNodeId == c.targetNodeId && mc.sourcePinId == "midi:out")
            {
                instId = mc.targetNodeId;
                break;
            }
        }
        pairs.push_back({ c.targetNodeId, instId, order });
    }
    if (pairs.empty()) return;

    std::sort(pairs.begin(), pairs.end(), [](const LinkedPair& a, const LinkedPair& b) {
        return a.roleOrder < b.roleOrder;
    });

    comp.pushUndoSnapshot();
    const float col1X = dirPos.x + dirSz.x + 64.0f;
    const float col2X = col1X + 356.0f + 56.0f;
    float curY = dirPos.y;

    for (const auto& pr : pairs)
    {
        float rowH = 294.0f;
        for (auto& n : comp.nodes)
        {
            if (n.id == pr.buddyId)
            {
                n.pos = { col1X, curY };
                n.targetPos = n.pos;
                n.isAnimatingPos = false;
                rowH = std::max(rowH, n.size.y);
            }
            else if (pr.instId.isNotEmpty() && n.id == pr.instId)
            {
                n.pos = { col2X, curY };
                n.targetPos = n.pos;
                n.isAnimatingPos = false;
                rowH = std::max(rowH, n.size.y);
            }
        }
        curY += rowH + 22.0f;
    }
    comp.repaint();
}

void BuddyBandUi::createFullBandFromDirector(MainComponent& comp,
                                             const juce::String& directorId,
                                             int mode,
                                             bool addMissingOnly)
{
    using namespace dsp::styles;
    auto* sd = findDirectorProc(comp, directorId);
    const int styleIdx = sd != nullptr ? sd->getStyleIdx() : 0;

    juce::Point<float> dirPos { 0.0f, 0.0f };
    juce::Point<float> dirSz { 350.0f, 284.0f };
    for (const auto& n : comp.nodes)
    {
        if (n.id == directorId)
        {
            dirPos = n.pos;
            dirSz = n.size;
            break;
        }
    }

    std::vector<BandRole> roles;
    if (mode == 2)      roles = { BandRole::Drummer, BandRole::Bassist };
    else if (mode == 1) roles = { BandRole::Drummer, BandRole::Bassist, BandRole::Piano };
    else                roles = { BandRole::Drummer, BandRole::Bassist, BandRole::Piano, BandRole::Guitarist, BandRole::Melodist };

    if (addMissingOnly)
    {
        std::array<bool, kNumBandRoles> hasRole {};
        for (const auto& c : comp.cables)
        {
            if (c.sourceNodeId != directorId || c.sourcePinId != "sync:style")
                continue;
            if (isDrummerId(c.targetNodeId))        hasRole[0] = true;
            else if (isBassistId(c.targetNodeId))   hasRole[1] = true;
            else if (isPianoId(c.targetNodeId))     hasRole[2] = true;
            else if (isGuitaristId(c.targetNodeId)) hasRole[3] = true;
            else if (isMelodistId(c.targetNodeId))  hasRole[4] = true;
        }
        roles.erase(std::remove_if(roles.begin(), roles.end(), [&](BandRole r) {
            return hasRole[static_cast<size_t>(r)];
        }), roles.end());
        if (roles.empty())
        {
            comp.showProjectToast("Tutti i Buddy della band sono gia' collegati!");
            return;
        }
    }

    auto findCatalog = [](const std::vector<CatalogItem>& cat, const juce::String& id) -> const CatalogItem*
    {
        for (const auto& item : cat)
            if (item.id == id) return &item;
        return nullptr;
    };

    comp.pushUndoSnapshot();

    const float col1X = dirPos.x + dirSz.x + 64.0f;
    const float col2X = col1X + 356.0f + 56.0f;
    const float col3X = col2X + 410.0f + 64.0f;

    float curY = dirPos.y;
    if (addMissingOnly)
    {
        for (const auto& c : comp.cables)
        {
            if (c.sourceNodeId == directorId && c.sourcePinId == "sync:style")
            {
                for (const auto& n : comp.nodes)
                    if (n.id == c.targetNodeId)
                        curY = std::max(curY, n.pos.y + n.size.y + 22.0f);
            }
        }
    }

    // Trova un SongMixer esistente o creane uno dedicato a destra della colonna strumenti
    juce::String mixerId;
    for (const auto& mn : comp.nodes)
    {
        if (mn.type == NodeType::SongMixer)
        {
            mixerId = mn.id;
            break;
        }
    }

    if (mixerId.isEmpty())
    {
        CanvasNode mixerNode;
        mixerNode.id = "song-mixer-band-" + juce::String(++comp.fxCounter);
        mixerNode.type = NodeType::SongMixer;
        mixerNode.label = "Song Part Mixer";
        mixerNode.subtitle = "Band Casiotone & Sommatore";
        mixerNode.pos = { col3X, dirPos.y };
        mixerNode.targetPos = mixerNode.pos;
        mixerNode.isAnimatingPos = false;
        mixerNode.crayonColour = MiMOLookAndFeel::familyMix;
        mixerNode.hasInstrument = false;
        mixerNode.size = { 210.0f, 496.0f };
        mixerNode.directParams = { { "vol", "Master Vol", 0.0f, 1.5f, 1.0f, 1.0f, "", true } };
        mixerId = mixerNode.id;
        comp.nodes.push_back(std::move(mixerNode));

        for (const auto& mn : comp.nodes)
        {
            if (mn.type == NodeType::MasterOut)
            {
                CanvasCable mc;
                mc.id = "cab-band-mixmaster-" + juce::String(++comp.fxCounter);
                mc.sourceNodeId = mixerId;
                mc.sourcePinId = "audio:out";
                mc.targetNodeId = mn.id;
                mc.targetPinId = "audio:in";
                mc.colour = MiMOLookAndFeel::familyMix;
                comp.cables.push_back(std::move(mc));
                break;
            }
        }
    }

    struct CreatedInstInfo { juce::String instId; int localPreset1Based = 1; };
    std::vector<CreatedInstInfo> createdInsts;
    int createdCount = 0;

    for (const BandRole role : roles)
    {
        const CatalogItem* buddyCat = findCatalog(comp.utilityCatalog, getBandRoleBuddyCatalogId(role));
        if (buddyCat == nullptr)
            buddyCat = findCatalog(comp.instrumentCatalog, getBandRoleBuddyCatalogId(role));
        if (buddyCat == nullptr)
            continue;

        const auto preset = getBandCasiotonePreset(styleIdx, role);
        const CatalogItem* instCat = findCatalog(comp.instrumentCatalog, getCatalogIdForCategory(preset.categoryId));
        if (instCat == nullptr)
            continue;

        auto buddyNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*buddyCat, { col1X, curY }, ++comp.fxCounter);
        const juce::String buddyId = buddyNode.id;
        const float buddyH = buddyNode.size.y;

        auto instNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*instCat, { col2X, curY }, ++comp.fxCounter);
        instNode.id = instCat->id + "-band-" + juce::String(++comp.fxCounter);
        instNode.catalogSourceId = instCat->id;
        const juce::String instId = instNode.id;
        const juce::Colour instColour = instNode.crayonColour;
        const float instH = instNode.size.y;

        comp.nodes.push_back(std::move(buddyNode));
        comp.nodes.push_back(std::move(instNode));
        createdInsts.push_back({ instId, preset.localPreset1Based });
        ++createdCount;

        // 1. Style Director -> Buddy (sync:style porta BPM, accordi, battuta, energia e stile)
        {
            CanvasCable sc;
            sc.id = "cab-band-sty-" + juce::String(++comp.fxCounter);
            sc.sourceNodeId = directorId;
            sc.sourcePinId = "sync:style";
            sc.targetNodeId = buddyId;
            sc.targetPinId = "sync:style";
            sc.colour = juce::Colour(0xFFE07A22);
            comp.cables.push_back(std::move(sc));
        }

        // 2. Buddy -> Strumento Casiotone (cavo singolo MIDI pulito)
        {
            CanvasCable mc;
            mc.id = "cab-band-midi-" + juce::String(++comp.fxCounter);
            mc.sourceNodeId = buddyId;
            mc.sourcePinId = "midi:out";
            mc.targetNodeId = instId;
            mc.targetPinId = "midi:in";
            mc.colour = MiMOLookAndFeel::crayonLilac;
            comp.cables.push_back(std::move(mc));
        }

        // 3. Strumento Casiotone -> Nuova linea dedicata nel SongMixer
        for (auto& mn : comp.nodes)
        {
            if (mn.id == mixerId)
            {
                const juce::String chPin = comp.addChannelToSongMixer(mn, preset.roleLabel, preset.mixerVolume, preset.mixerPan);
                if (chPin.isNotEmpty())
                {
                    CanvasCable ac;
                    ac.id = "cab-band-aud-" + juce::String(++comp.fxCounter);
                    ac.sourceNodeId = instId;
                    ac.sourcePinId = "audio:out";
                    ac.targetNodeId = mixerId;
                    ac.targetPinId = chPin;
                    ac.colour = instColour;
                    comp.cables.push_back(std::move(ac));
                }
                break;
            }
        }

        curY += std::max(buddyH, instH) + 22.0f;
    }

    comp.syncAudioRoutes();
    for (const auto& ci : createdInsts)
        comp.applyCt200ToneToNode(ci.instId, ci.localPreset1Based, true, false);
    comp.syncTimelineTracksWithStudio();
    comp.markProjectDirty();
    comp.showProjectToast("Band Casiotone (" + juce::String(createdCount) + " Buddy + linee Mixer) pronta! Premi Play");
    comp.repaint();
}

void BuddyBandUi::freezePatternToTimeline(MainComponent& comp, const CanvasNode& node)
{
    comp.syncTimelineTracksWithStudio();

    juce::String targetInstId;
    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId == node.id && (c.sourcePinId == "midi:out" || c.sourcePinId.startsWith("trigger:")))
        {
            targetInstId = c.targetNodeId;
            break;
        }
    }

    mimo::data::TimelineTrack* targetTrack = nullptr;
    for (auto& trk : comp.timeline.tracks)
    {
        if (trk.nodeId == targetInstId || trk.nodeId == node.id)
        {
            targetTrack = &trk;
            break;
        }
    }
    if (targetTrack == nullptr)
    {
        for (auto& trk : comp.timeline.tracks)
        {
            if (trk.kind == mimo::data::TimelineTrack::Kind::MidiInstrument && !trk.disconnectedFromMixer)
            {
                targetTrack = &trk;
                break;
            }
        }
    }
    if (targetTrack == nullptr)
    {
        comp.showProjectToast("Collega uno strumento al Song Mixer per esportare sulla Timeline.");
        return;
    }

    mimo::data::TimelineClip clip;
    clip.id = "clip-buddy-" + juce::String(juce::Time::currentTimeMillis());
    clip.name = node.label + " Pattern";
    clip.type = mimo::data::TimelineClip::Type::Midi;
    clip.lengthBeats = 4.0;
    clip.looped = true;
    clip.loopCycleBeats = 4.0;
    clip.colour = node.crayonColour.isTransparent() ? MiMOLookAndFeel::crayonOchre : node.crayonColour;

    double maxEnd = 0.0;
    for (const auto& existing : targetTrack->clips)
        maxEnd = std::max(maxEnd, existing.startBeat + existing.lengthBeats);
    clip.startBeat = std::ceil(maxEnd / 4.0) * 4.0;

    uint64_t noteUid = static_cast<uint64_t>(juce::Time::currentTimeMillis());
    auto addNote = [&](int pitch, float vel, double startB, double lenB)
    {
        if (pitch < 0 || pitch > 127) return;
        mimo::data::TimelineMidiNote mn;
        mn.id = noteUid++;
        mn.pitch = pitch;
        mn.velocity = vel;
        mn.startBeat = startB;
        mn.lengthBeats = lenB;
        clip.midiNotes.push_back(mn);
    };

    if (auto* dr = findDrummerProc(comp, node.id))
    {
        static constexpr int kNotes[5] = { 36, 38, 39, 42, 48 };
        for (int s = 0; s < 16; ++s)
            for (int t = 0; t < 5; ++t)
                if (dr->getStepOn(t, s))
                    addNote(kNotes[t], 0.88f, s * 0.25, 0.22);
    }
    else if (auto* ba = findBassistProc(comp, node.id))
    {
        for (int s = 0; s < 16; ++s)
        {
            const int m = ba->getStepMidi(s);
            if (m >= 0) addNote(m, 0.88f, s * 0.25, 0.23);
        }
    }
    else if (auto* pi = findPianoProc(comp, node.id))
    {
        const int cnt = pi->getVoicingCount();
        for (int s = 0; s < 16; ++s)
        {
            if (pi->getStepOn(s))
            {
                for (int k = 0; k < cnt; ++k)
                {
                    const int m = pi->getVoicingNote(k);
                    if (m >= 0) addNote(m, 0.82f, s * 0.25 + k * 0.015, 0.50);
                }
            }
        }
    }
    else if (auto* gu = findGuitarProc(comp, node.id))
    {
        for (int s = 0; s < 16; ++s)
        {
            const int act = gu->getStrumStep(s);
            if (act <= 0) continue;
            if (act == 4)
            {
                for (int str = 0; str < 6; ++str)
                    if (gu->getStringMidi(str) >= 0 && ((str % 3) == (s % 3)))
                        addNote(gu->getStringMidi(str), 0.80f, s * 0.25, 0.40);
            }
            else
            {
                for (int str = 0; str < 6; ++str)
                {
                    const int m = gu->getStringMidi(str);
                    if (m >= 0) addNote(m, act == 3 ? 0.45f : 0.84f, s * 0.25 + str * 0.012, act == 3 ? 0.15 : 0.45);
                }
            }
        }
    }
    else if (auto* me = findMelodistProc(comp, node.id))
    {
        for (int s = 0; s < 16; ++s)
        {
            const int m = me->getStepMidi(s);
            if (m >= 0) addNote(m, 0.86f, s * 0.25, 0.35);
        }
    }

    if (clip.midiNotes.empty())
    {
        comp.showProjectToast("Nessuna nota attiva nello step corrente da esportare.");
        return;
    }

    targetTrack->clips.push_back(std::move(clip));
    comp.audioEngine.getTimelinePlaybackEngine().syncFromProject(comp.timeline);
    comp.projectDirty = true;
    comp.showProjectToast("Clip MIDI esportata su " + targetTrack->name + "!");
}

void BuddyBandUi::drawKnobRow(juce::Graphics& g, MainComponent& comp, const CanvasNode& node, juce::Colour accent)
{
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
}

bool BuddyBandUi::isStyleDirectorId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("buddy-style-director"); }
bool BuddyBandUi::isDrummerId(const juce::String& id) noexcept       { return id.startsWithIgnoreCase("buddy-drummer"); }
bool BuddyBandUi::isBassistId(const juce::String& id) noexcept       { return id.startsWithIgnoreCase("buddy-bass"); }
bool BuddyBandUi::isPianoId(const juce::String& id) noexcept         { return id.startsWithIgnoreCase("buddy-piano"); }
bool BuddyBandUi::isGuitaristId(const juce::String& id) noexcept     { return id.startsWithIgnoreCase("buddy-guitar"); }
bool BuddyBandUi::isMelodistId(const juce::String& id) noexcept      { return id.startsWithIgnoreCase("buddy-melody"); }

bool BuddyBandUi::isHandledId(const juce::String& id) noexcept
{
    return isStyleDirectorId(id) || isDrummerId(id) || isBassistId(id)
        || isPianoId(id) || isGuitaristId(id) || isMelodistId(id);
}

// ============================================================================
// Paint
// ============================================================================
bool BuddyBandUi::paintIfHandled(juce::Graphics& g,
                                 MainComponent& comp,
                                 const CanvasNode& node,
                                 const juce::Rectangle<float>& box,
                                 int seed,
                                 bool isNodeSelected,
                                 juce::Colour glow)
{
    if (!isHandledId(node.id))
        return false;

    // ------------------------------------------------------------------------
    // A. BUDDY STYLE & BAND DIRECTOR 2.0
    // ------------------------------------------------------------------------
    if (isStyleDirectorId(node.id))
    {
        auto* sd = findDirectorProc(comp, node.id);
        const int sIdx = sd != nullptr ? sd->getStyleIdx() : juce::jlimit(0, dsp::styles::getStyleCount() - 1, juce::roundToInt(readDirectParam(node, "style", 0.0f)));
        const auto& desc = dsp::styles::getStyleDescriptor(sIdx);
        const int modeIdx = sd != nullptr ? sd->getModeIdx() : 0;
        const int pBars = sd != nullptr ? sd->getPhraseBars() : desc.defaultPhraseBars;
        const int barInPh = sd != nullptr ? sd->getBarInPhrase() : 0;
        const bool turnOn = sd != nullptr ? sd->isTurnaroundEnabled() : true;
        const int baseR = sd != nullptr ? sd->getBaseRoot() : 0;
        const int progIdx = sd != nullptr ? sd->getActiveProgStep() : 0;
        const int scIdx = sd != nullptr ? sd->getScaleIdx() : desc.defaultScaleIdx;
        const juce::Colour stCol(0xFFE07A22);

        MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, stCol,
                                               node.isBypassed, isNodeSelected, glow);
        CanvasRenderer::drawMuteLed(g, box.getX() + 15.0f, box.getY() + 17.0f, node.isBypassed, seed);

        const auto closeBtn = getCloseBtnRect(box);
        MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.45f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

        // Titolo + Pill DNA in testata
        const juce::Rectangle<float> dnaPill(box.getRight() - 72.0f, box.getY() + 8.0f, 42.0f, 17.0f);
        drawPillButton(g, dnaPill, "DNA", true, stCol);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        g.drawText("Style & Band Director", static_cast<int>(box.getX() + 26.0f), static_cast<int>(box.getY() + 7.0f),
                   static_cast<int>(box.getWidth() - 106.0f), 18, juce::Justification::centredLeft, true);

        // Riga 1 (y+34): Style Dropdown + SYNC BPM + Length/Turn
        const juce::Rectangle<float> styleDrop(box.getX() + 14.0f, box.getY() + 34.0f, 146.0f, 22.0f);
        const juce::Rectangle<float> syncBtn(styleDrop.getRight() + 5.0f, box.getY() + 34.0f, 64.0f, 22.0f);
        const juce::Rectangle<float> lenBtn(syncBtn.getRight() + 5.0f, box.getY() + 34.0f, 34.0f, 22.0f);
        const juce::Rectangle<float> turnBtn(lenBtn.getRight() + 4.0f, box.getY() + 34.0f, 42.0f, 22.0f);

        MiMOLookAndFeel::drawSketchBox(g, styleDrop, seed + 11, juce::Colour(0xFF1D2330), 0.92f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(9.2f, juce::Font::bold));
        g.drawText(juce::String(desc.name) + " (" + juce::String(juce::roundToInt(desc.defaultBpm)) + ") v",
                   styleDrop.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);

        drawDarkPill(g, syncBtn, "SYNC", false, stCol);
        drawDarkPill(g, lenBtn, juce::String(pBars) + "B", true, MiMOLookAndFeel::crayonCyan);
        drawDarkPill(g, turnBtn, "TURN", turnOn, MiMOLookAndFeel::crayonSage);

        // Riga 2 (y+60): Selettore Modalita [AUTO BAR | SONG | MANO] + Scala
        const float mw = (box.getWidth() - 156.0f) / 3.0f;
        static const char* kModes[3] = { "AUTO", "SONG", "MANO" };
        for (int m = 0; m < 3; ++m)
        {
            const juce::Rectangle<float> mb(box.getX() + 14.0f + static_cast<float>(m) * (mw + 3.0f), box.getY() + 60.0f, mw, 18.0f);
            drawDarkPill(g, mb, kModes[m], modeIdx == m, stCol);
        }
        const juce::Rectangle<float> scalePill(box.getX() + 14.0f + 3.0f * (mw + 3.0f) + 4.0f, box.getY() + 60.0f, 64.0f, 18.0f);
        drawDarkPill(g, scalePill, dsp::theory::getScaleName(scIdx), true, MiMOLookAndFeel::crayonLilac);

        // Area centrale (y+82..130): Progressione oppure Barre Mani 3D (se modo=MANO)
        if (modeIdx == 2 && sd != nullptr)
        {
            const float minLim = sd->getMinLimit();
            const float maxLim = sd->getMaxLimit();
            auto drawHandBar = [&](float ry, const juce::String& lbl, float rawV, float clampedV, juce::Colour col)
            {
                const juce::Rectangle<float> r(box.getX() + 14.0f, ry, box.getWidth() - 88.0f, 18.0f);
                g.setColour(juce::Colour(0xFF0E1118));
                g.fillRoundedRectangle(r, 4.0f);
                const float xLo = r.getX() + minLim * r.getWidth();
                const float xHi = r.getX() + maxLim * r.getWidth();
                g.setColour(col.withAlpha(0.18f));
                g.fillRect(xLo, r.getY() + 2.0f, std::max(2.0f, xHi - xLo), r.getHeight() - 4.0f);
                g.setColour(col);
                g.fillEllipse(r.getX() + clampedV * r.getWidth() - 3.5f, r.getCentreY() - 3.5f, 7.0f, 7.0f);
                g.setColour(juce::Colours::white.withAlpha(0.85f));
                g.setFont(juce::Font(8.2f, juce::Font::bold));
                g.drawText(lbl + ": " + juce::String(juce::roundToInt(clampedV * 100.0f)) + "% (" + juce::String(juce::roundToInt(rawV * 100.0f)) + ")",
                           r.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);
            };
            drawHandBar(box.getY() + 84.0f,  "H1 PAT", sd->getHand1Raw(), sd->getVarCv(), MiMOLookAndFeel::crayonCyan);
            drawHandBar(box.getY() + 106.0f, "H2 ENG", sd->getHand2Raw(), sd->getEnergyCv(), MiMOLookAndFeel::crayonSage);
        }
        else
        {
            // Stato frase + Prossimo accordo + barra battuta
            const juce::Rectangle<float> statusR(box.getX() + 14.0f, box.getY() + 84.0f, box.getWidth() - 88.0f, 40.0f);
            g.setColour(juce::Colour(0xFF0E141E));
            g.fillRoundedRectangle(statusR, 5.0f);
            g.setColour(stCol.withAlpha(0.40f));
            g.drawRoundedRectangle(statusR, 5.0f, 1.0f);

            const int curR = sd != nullptr ? sd->getOutChordRoot() : baseR;
            const int curT = sd != nullptr ? sd->getOutChordType() : 0;
            const int nxtR = sd != nullptr ? sd->getNextChordRoot() : baseR;
            const int nxtT = sd != nullptr ? sd->getNextChordType() : 0;
            const juce::String barText = "Bar " + juce::String(barInPh + 1) + "/" + juce::String(pBars)
                + "  •  Ora: " + dsp::theory::getNoteName(curR) + dsp::theory::getChordSuffix(curT)
                + "  →  Poi: " + dsp::theory::getNoteName(nxtR) + dsp::theory::getChordSuffix(nxtT);
            g.setColour(juce::Colours::white.withAlpha(0.92f));
            g.setFont(juce::Font(8.8f, juce::Font::bold));
            g.drawText(barText, statusR.withHeight(22.0f).reduced(7.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);

            // Mini LED battute
            const int visBars = std::min(8, pBars);
            const float bw = (statusR.getWidth() - 14.0f) / static_cast<float>(visBars);
            for (int b = 0; b < visBars; ++b)
            {
                const bool on = (b == (barInPh % visBars));
                const juce::Rectangle<float> br(statusR.getX() + 7.0f + static_cast<float>(b) * bw, statusR.getBottom() - 11.0f, bw - 3.0f, 5.0f);
                g.setColour(on ? stCol : juce::Colours::white.withAlpha(0.16f));
                g.fillRoundedRectangle(br, 2.0f);
            }
        }

        // Riga 3 (y+130..158): 4 Blocchi accordo editabili + bottone VARIA
        const float chordAreaW = box.getWidth() - 134.0f;
        const float cw = chordAreaW / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            const int off = sd != nullptr ? sd->getProgSlotOffset(i) : desc.progressions[0][static_cast<size_t>(i)].semitoneOffset;
            const int ct  = sd != nullptr ? sd->getProgSlotType(i)   : desc.progressions[0][static_cast<size_t>(i)].chordType;
            const int cr  = (baseR + off) % 12;
            const juce::Rectangle<float> cb(box.getX() + 14.0f + static_cast<float>(i) * (cw + 2.0f), box.getY() + 130.0f, cw - 1.0f, 26.0f);
            const bool cur = (i == progIdx);
            g.setColour(cur ? juce::Colour(0xFF34A853) : juce::Colour(0xFF161B26));
            g.fillRoundedRectangle(cb, 4.0f);
            g.setColour(cur ? juce::Colours::white.withAlpha(0.65f) : stCol.withAlpha(0.28f));
            g.drawRoundedRectangle(cb, 4.0f, 0.9f);
            g.setColour(cur ? juce::Colours::black : MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText(juce::String(dsp::theory::getNoteName(cr)) + dsp::theory::getChordSuffix(ct),
                       cb.toNearestInt(), juce::Justification::centred);
        }
        const juce::Rectangle<float> variaBtn(box.getX() + 18.0f + 4.0f * (cw + 2.0f), box.getY() + 130.0f, 44.0f, 26.0f);
        drawDarkPill(g, variaBtn, "VARIA", false, MiMOLookAndFeel::crayonCyan);

        // Barra azioni Band & Auto-Timbro Casiotone (y+161..183, sopra la fila di manopole a y+190)
        const int linkedBuddies = countLinkedBandBuddies(comp, node.id);
        const bool autoTimbreOn = (sd != nullptr) ? sd->isAutoTimbreEnabled() : true;
        const auto bandBtn = getCreaBandBtnRect(box);
        const auto autoTBtn = getAutoTimbreBtnRect(box);
        if (linkedBuddies == 0)
            drawPillButton(g, bandBtn, "+ CREA BAND", true, stCol, 8.6f);
        else
            drawPillButton(g, bandBtn, "BAND " + juce::String(linkedBuddies) + "/5 v", true, MiMOLookAndFeel::crayonSage, 8.6f);
        drawDarkPill(g, autoTBtn, autoTimbreOn ? "AUTO-TIMBRO ON" : "AUTO-TIMBRO OFF", autoTimbreOn, MiMOLookAndFeel::crayonCyan);

        // Pin Labels destra allineati ai pin CanvasGraph
        g.setFont(juce::Font(7.8f, juce::Font::bold));
        g.setColour(stCol);                         g.drawText("STY>", static_cast<int>(box.getRight() - 56), static_cast<int>(box.getY() + 56),  48, 12, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonOchre);  g.drawText("BPM>", static_cast<int>(box.getRight() - 56), static_cast<int>(box.getY() + 78),  48, 12, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonLilac);  g.drawText("STP>", static_cast<int>(box.getRight() - 56), static_cast<int>(box.getY() + 100), 48, 12, juce::Justification::centredRight);
        g.setColour(juce::Colour(0xFF34A853));      g.drawText("CHD>", static_cast<int>(box.getRight() - 56), static_cast<int>(box.getY() + 122), 48, 12, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonCyan);   g.drawText("VAR>", static_cast<int>(box.getRight() - 56), static_cast<int>(box.getY() + 144), 48, 12, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonSage);   g.drawText("ENG>", static_cast<int>(box.getRight() - 56), static_cast<int>(box.getY() + 166), 48, 12, juce::Justification::centredRight);

        drawKnobRow(g, comp, node, stCol);
        return true;
    }

    // ------------------------------------------------------------------------
    // B. I 5 BUDDY STRUMENTISTI (Drummer, Bassist, Piano, Guitarist, Melodist)
    // ------------------------------------------------------------------------
    const bool connected = hasOutgoingConnection(comp, node.id);
    const auto panel = getPlayerPanelRect(box);
    const juce::Colour accent = node.crayonColour.isTransparent() ? MiMOLookAndFeel::crayonOchre : node.crayonColour;

    if (isDrummerId(node.id))
    {
        auto* dr = findDrummerProc(comp, node.id);
        const bool followOn = dr != nullptr ? dr->getFollowStyle() : true;
        const bool lockOn   = dr != nullptr ? dr->isPatternLocked() : false;
        const int curStep   = dr != nullptr ? dr->getActiveStep() : 0;
        const int sIdx      = dr != nullptr ? dr->getEffectiveStyleIdx() : 0;
        const int bar       = dr != nullptr ? dr->getBarInPhrase() : 0;
        const int pBars     = dr != nullptr ? dr->getPhraseBars() : 4;
        const int fMode     = dr != nullptr ? dr->getFillMode() : 1;
        const bool fillNow  = dr != nullptr ? dr->isFillBarActive() : false;

        uint32_t diffMask = 0u;
        const float flashA = updateAndGetFlashAlpha(node.id, dr != nullptr ? dr->getUiChangeRevision() : 1u,
                                                    dr != nullptr ? dr->getChangedStepMask() : 0u, diffMask);

        drawPlayerCardChrome(g, node, box, seed, isNodeSelected, glow, accent, followOn, lockOn, connected);

        g.setColour(juce::Colour(0xFF0C121B));
        g.fillRoundedRectangle(panel, 6.0f);
        g.setColour(accent.withAlpha(0.45f));
        g.drawRoundedRectangle(panel, 6.0f, 1.1f);

        const juce::String summary = juce::String(dsp::styles::getStyleDescriptor(sIdx).name)
            + " • " + fillModeName(fMode)
            + " • Bar " + juce::String(bar + 1) + "/" + juce::String(pBars)
            + (fillNow ? " [FILL]" : "");
        drawGlassBoxBanner(g, panel, summary, flashA, accent);

        // Bottone rapido FILL ORA! in alto a destra dentro banner
        const juce::Rectangle<float> fillBtn(panel.getRight() - 62.0f, panel.getY() + 24.0f, 56.0f, 17.0f);
        drawDarkPill(g, fillBtn, "FILL!", fillNow, MiMOLookAndFeel::crayonPeach);

        // Label tracce + 5x16 griglia interattiva
        static const char* kRowLbl[5] = { "KD", "SD", "CP", "HH", "PC" };
        const juce::Colour kRowCols[5] = {
            MiMOLookAndFeel::crayonCherry, MiMOLookAndFeel::crayonPeach, MiMOLookAndFeel::crayonOchre,
            MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonSage
        };
        const float gridX = panel.getX() + 28.0f;
        const float gridW = panel.getWidth() - 36.0f;
        const float cw = gridW / 16.0f;
        const float gridY = panel.getY() + 45.0f;
        const float rh = 16.0f;

        for (int t = 0; t < 5; ++t)
        {
            const float y = gridY + static_cast<float>(t) * rh;
            g.setColour(kRowCols[t].withAlpha(0.85f));
            g.setFont(juce::Font(8.0f, juce::Font::bold));
            g.drawText(kRowLbl[t], static_cast<int>(panel.getX() + 4.0f), static_cast<int>(y), 22, static_cast<int>(rh), juce::Justification::centredLeft);

            for (int s = 0; s < 16; ++s)
            {
                const juce::Rectangle<float> cell(gridX + static_cast<float>(s) * cw + 1.0f, y + 1.5f, cw - 2.0f, rh - 3.0f);
                const bool on = dr != nullptr ? dr->getStepOn(t, s) : false;
                const bool locked = dr != nullptr ? dr->isStepLocked(t, s) : false;
                const bool isPlay = (s == curStep);
                const bool isDiff = flashA > 0.05f && ((diffMask & (1u << s)) != 0u);

                juce::Colour fill = on ? kRowCols[t].withAlpha(isPlay ? 1.0f : 0.78f)
                                       : ((s % 4 == 0) ? juce::Colour(0xFF1D2432) : juce::Colour(0xFF141923));
                if (isDiff)
                    fill = fill.interpolatedWith(juce::Colours::white, flashA * 0.45f);

                g.setColour(fill);
                g.fillRoundedRectangle(cell, 2.5f);
                if (isPlay)
                {
                    g.setColour(juce::Colours::white);
                    g.drawRoundedRectangle(cell, 2.5f, 1.2f);
                }
                if (locked)
                {
                    g.setColour(MiMOLookAndFeel::crayonOchre);
                    g.fillEllipse(cell.getRight() - 4.0f, cell.getY() + 1.0f, 3.0f, 3.0f);
                }
            }
        }

        drawQuickInstrumentFooter(g, panel, connected, "Click=Step • R-Click=Pin Lock", accent);
        drawKnobRow(g, comp, node, accent);
        return true;
    }

    if (isBassistId(node.id))
    {
        auto* ba = findBassistProc(comp, node.id);
        const bool followOn = ba != nullptr ? ba->getFollowStyle() : true;
        const bool lockOn   = ba != nullptr ? ba->isPatternLocked() : false;
        const int curStep   = ba != nullptr ? ba->getActiveStep() : 0;
        const int sIdx      = ba != nullptr ? ba->getEffectiveStyleIdx() : 0;
        const int cRoot     = ba != nullptr ? ba->getActiveChordRoot() : 0;
        const int cType     = ba != nullptr ? ba->getActiveChordType() : 0;
        const int lStyle    = ba != nullptr ? ba->getLineStyle() : 0;

        uint32_t diffMask = 0u;
        const float flashA = updateAndGetFlashAlpha(node.id, ba != nullptr ? ba->getUiChangeRevision() : 1u,
                                                    ba != nullptr ? ba->getChangedStepMask() : 0u, diffMask);

        drawPlayerCardChrome(g, node, box, seed, isNodeSelected, glow, accent, followOn, lockOn, connected);

        g.setColour(juce::Colour(0xFF0C121B));
        g.fillRoundedRectangle(panel, 6.0f);
        g.setColour(accent.withAlpha(0.45f));
        g.drawRoundedRectangle(panel, 6.0f, 1.1f);

        const juce::String summary = juce::String(dsp::styles::getStyleDescriptor(sIdx).name)
            + " • " + bassStyleName(lStyle)
            + " • " + dsp::theory::getNoteName(cRoot) + dsp::theory::getChordSuffix(cType);
        drawGlassBoxBanner(g, panel, summary, flashA, accent);

        // 16 step grado armonico (2 righe x 8 o 1 riga x 16) -> 16 colonne larghe con grado R/5/8/3/7/->
        const float cw = (panel.getWidth() - 16.0f) / 16.0f;
        const float cellY = panel.getY() + 34.0f;
        const float cellH = 82.0f;
        for (int s = 0; s < 16; ++s)
        {
            const int deg = ba != nullptr ? ba->getStepDegree(s) : 0;
            const int midi = ba != nullptr ? ba->getStepMidi(s) : -1;
            const bool locked = ba != nullptr ? ba->isStepLocked(s) : false;
            const bool isPlay = (s == curStep);
            const bool isDiff = flashA > 0.05f && ((diffMask & (1u << s)) != 0u);

            const juce::Rectangle<float> colR(panel.getX() + 8.0f + static_cast<float>(s) * cw + 1.0f, cellY, cw - 2.0f, cellH);
            g.setColour((s % 4 == 0) ? juce::Colour(0xFF1A2230) : juce::Colour(0xFF131822));
            g.fillRoundedRectangle(colR, 3.0f);

            if (deg > 0)
            {
                const float hFrac = juce::jlimit(0.28f, 0.92f, (midi > 0 ? static_cast<float>(midi - 28) / 28.0f : 0.5f));
                const juce::Rectangle<float> bar = colR.withTop(colR.getBottom() - colR.getHeight() * hFrac);
                juce::Colour c = (deg == 6) ? MiMOLookAndFeel::crayonOchre : (deg == 1 ? accent : MiMOLookAndFeel::crayonCyan);
                if (isDiff) c = c.interpolatedWith(juce::Colours::white, flashA * 0.5f);
                g.setColour(c.withAlpha(isPlay ? 0.95f : 0.70f));
                g.fillRoundedRectangle(bar, 3.0f);
            }

            if (isPlay)
            {
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(colR, 3.0f, 1.3f);
            }
            if (locked)
            {
                g.setColour(MiMOLookAndFeel::crayonOchre);
                g.fillEllipse(colR.getCentreX() - 2.0f, colR.getY() + 3.0f, 4.0f, 4.0f);
            }

            g.setColour(deg > 0 ? juce::Colours::white : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(8.2f, juce::Font::bold));
            g.drawText(bassDegreeLabel(deg), colR.withTop(colR.getBottom() - 18.0f).toNearestInt(), juce::Justification::centred);
        }

        drawQuickInstrumentFooter(g, panel, connected, "Click=Grado (R/5/8/3/->) • R-Click=Lock", accent);
        drawKnobRow(g, comp, node, accent);
        return true;
    }

    if (isPianoId(node.id))
    {
        auto* pi = findPianoProc(comp, node.id);
        const bool followOn = pi != nullptr ? pi->getFollowStyle() : true;
        const bool lockOn   = pi != nullptr ? pi->isPatternLocked() : false;
        const int curStep   = pi != nullptr ? pi->getActiveStep() : 0;
        const int cRoot     = pi != nullptr ? pi->getActiveChordRoot() : 0;
        const int cType     = pi != nullptr ? pi->getActiveChordType() : 0;
        const int compMode  = pi != nullptr ? pi->getCompingMode() : 1;
        const int vMode     = pi != nullptr ? pi->getVoicingMode() : 1;

        uint32_t diffMask = 0u;
        const float flashA = updateAndGetFlashAlpha(node.id, pi != nullptr ? pi->getUiChangeRevision() : 1u,
                                                    pi != nullptr ? pi->getChangedStepMask() : 0u, diffMask);

        drawPlayerCardChrome(g, node, box, seed, isNodeSelected, glow, accent, followOn, lockOn, connected);

        g.setColour(juce::Colour(0xFF0C121B));
        g.fillRoundedRectangle(panel, 6.0f);
        g.setColour(accent.withAlpha(0.45f));
        g.drawRoundedRectangle(panel, 6.0f, 1.1f);

        const juce::String summary = juce::String(pianoCompName(compMode))
            + " • " + pianoVoicingName(vMode)
            + " • " + dsp::theory::getNoteName(cRoot) + dsp::theory::getChordSuffix(cType);
        drawGlassBoxBanner(g, panel, summary, flashA, accent);

        // Mini tastiera 2 ottave (24 semitoni da C3=48 a B4=71) con colori Root / Chord / Ext
        const float kbX = panel.getX() + 8.0f;
        const float kbY = panel.getY() + 26.0f;
        const float kbW = panel.getWidth() - 16.0f;
        const float kbH = 54.0f;
        static constexpr bool kBlack[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
        const int cnt = pi != nullptr ? pi->getVoicingCount() : 0;

        auto findNoteRole = [&](int midiPitch) noexcept -> int
        {
            const int pc = ((midiPitch % 12) + 12) % 12;
            for (int k = 0; k < cnt; ++k)
                if (((pi->getVoicingNote(k) % 12) + 12) % 12 == pc)
                    return pi->getVoicingRole(k);
            return -1;
        };

        const float wkW = kbW / 14.0f;
        int wIdx = 0;
        for (int n = 0; n < 24; ++n)
        {
            if (kBlack[n % 12]) continue;
            const juce::Rectangle<float> kr(kbX + static_cast<float>(wIdx++) * wkW + 0.5f, kbY, wkW - 1.0f, kbH);
            const int role = findNoteRole(n);
            juce::Colour kc = juce::Colour(0xFFDDE3EC);
            if (role == 0) kc = MiMOLookAndFeel::crayonSage;
            else if (role == 1) kc = MiMOLookAndFeel::crayonCyan;
            else if (role == 2) kc = MiMOLookAndFeel::crayonOchre;
            g.setColour(kc);
            g.fillRoundedRectangle(kr, 2.0f);
            g.setColour(juce::Colour(0xFF101620));
            g.drawRoundedRectangle(kr, 2.0f, 0.8f);
        }
        wIdx = 0;
        for (int n = 0; n < 24; ++n)
        {
            if (!kBlack[n % 12]) { ++wIdx; continue; }
            const juce::Rectangle<float> kr(kbX + static_cast<float>(wIdx) * wkW - wkW * 0.34f, kbY, wkW * 0.68f, kbH * 0.60f);
            const int role = findNoteRole(n);
            juce::Colour kc = juce::Colour(0xFF1A202C);
            if (role == 0) kc = MiMOLookAndFeel::crayonSage;
            else if (role == 1) kc = MiMOLookAndFeel::crayonCyan;
            else if (role == 2) kc = MiMOLookAndFeel::crayonOchre;
            g.setColour(kc);
            g.fillRoundedRectangle(kr, 2.0f);
            g.setColour(juce::Colours::black.withAlpha(0.7f));
            g.drawRoundedRectangle(kr, 2.0f, 0.8f);
        }

        // Striscia ritmo Comping 16 step (y+88..120)
        const float cw = kbW / 16.0f;
        const float rY = panel.getY() + 88.0f;
        for (int s = 0; s < 16; ++s)
        {
            const juce::Rectangle<float> sr(kbX + static_cast<float>(s) * cw + 1.0f, rY, cw - 2.0f, 30.0f);
            const bool on = pi != nullptr ? pi->getStepOn(s) : false;
            const bool locked = pi != nullptr ? pi->isStepLocked(s) : false;
            const bool isPlay = (s == curStep);
            const bool isDiff = flashA > 0.05f && ((diffMask & (1u << s)) != 0u);

            juce::Colour c = on ? accent.withAlpha(isPlay ? 0.98f : 0.74f) : ((s % 4 == 0) ? juce::Colour(0xFF1D2432) : juce::Colour(0xFF141923));
            if (isDiff) c = c.interpolatedWith(juce::Colours::white, flashA * 0.45f);
            g.setColour(c);
            g.fillRoundedRectangle(sr, 3.0f);
            if (isPlay) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(sr, 3.0f, 1.2f); }
            if (locked) { g.setColour(MiMOLookAndFeel::crayonOchre); g.fillEllipse(sr.getCentreX() - 2.0f, sr.getY() + 3.0f, 4.0f, 4.0f); }
        }

        drawQuickInstrumentFooter(g, panel, connected, "Verde=Root • Ciano=3/5 • Ocra=7/9", accent);
        drawKnobRow(g, comp, node, accent);
        return true;
    }

    if (isGuitaristId(node.id))
    {
        auto* gu = findGuitarProc(comp, node.id);
        const bool followOn = gu != nullptr ? gu->getFollowStyle() : true;
        const bool lockOn   = gu != nullptr ? gu->isPatternLocked() : false;
        const int curStep   = gu != nullptr ? gu->getActiveStep() : 0;
        const int cRoot     = gu != nullptr ? gu->getActiveChordRoot() : 0;
        const int cType     = gu != nullptr ? gu->getActiveChordType() : 0;
        const int tech      = gu != nullptr ? gu->getTechnique() : 0;
        const int vMode     = gu != nullptr ? gu->getVoicingMode() : 0;
        const int sDir      = gu != nullptr ? gu->getLastStrumDir() : 0;

        uint32_t diffMask = 0u;
        const float flashA = updateAndGetFlashAlpha(node.id, gu != nullptr ? gu->getUiChangeRevision() : 1u,
                                                    gu != nullptr ? gu->getChangedStepMask() : 0u, diffMask);

        drawPlayerCardChrome(g, node, box, seed, isNodeSelected, glow, accent, followOn, lockOn, connected);

        g.setColour(juce::Colour(0xFF0C121B));
        g.fillRoundedRectangle(panel, 6.0f);
        g.setColour(accent.withAlpha(0.45f));
        g.drawRoundedRectangle(panel, 6.0f, 1.1f);

        const juce::String dirTxt = (sDir > 0) ? (sDir == 2 ? " [MUTE]" : " [↓]") : (sDir < 0 ? " [↑]" : "");
        const juce::String summary = juce::String(guitarTechName(tech))
            + " • " + guitarVoicingName(vMode)
            + " • " + dsp::theory::getNoteName(cRoot) + dsp::theory::getChordSuffix(cType) + dirTxt;
        drawGlassBoxBanner(g, panel, summary, flashA, accent);

        // 6 Corde orizzontali con tasti suonati (y+25..88)
        static const char* kStrNames[6] = { "E", "A", "D", "G", "B", "e" };
        for (int s = 0; s < 6; ++s)
        {
            const int strIdx = 5 - s; // e in alto, E grave in basso
            const float sy = panel.getY() + 27.0f + static_cast<float>(s) * 10.5f;
            const int fret = gu != nullptr ? gu->getStringFret(strIdx) : -1;
            const float strGlow = gu != nullptr ? gu->getStringGlow(strIdx) : 0.0f;
            const bool active = (fret >= 0);

            g.setColour(active ? accent.withAlpha(0.45f + strGlow * 0.55f) : juce::Colours::white.withAlpha(0.16f));
            g.drawLine(panel.getX() + 24.0f, sy, panel.getRight() - 12.0f, sy, 1.0f + strGlow * 1.4f);

            g.setColour(active ? juce::Colours::white.withAlpha(0.85f) : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(7.8f, juce::Font::bold));
            g.drawText(kStrNames[strIdx], static_cast<int>(panel.getX() + 6.0f), static_cast<int>(sy - 6.0f), 14, 12, juce::Justification::centredLeft);

            if (active)
            {
                const float fx = panel.getX() + 34.0f + std::min(12.0f, static_cast<float>(fret)) * ((panel.getWidth() - 60.0f) / 13.0f);
                g.setColour(strGlow > 0.1f ? MiMOLookAndFeel::crayonOchre : accent);
                g.fillEllipse(fx - 5.0f, sy - 5.0f, 10.0f, 10.0f);
                g.setColour(juce::Colours::black);
                g.setFont(juce::Font(7.2f, juce::Font::bold));
                g.drawText(juce::String(fret), static_cast<int>(fx - 6.0f), static_cast<int>(sy - 5.0f), 12, 10, juce::Justification::centred);
            }
        }

        // Striscia 16 step Strum (D / U / X / A)
        const float cw = (panel.getWidth() - 16.0f) / 16.0f;
        const float sY = panel.getY() + 94.0f;
        for (int s = 0; s < 16; ++s)
        {
            const int act = gu != nullptr ? gu->getStrumStep(s) : 0;
            const bool locked = gu != nullptr ? gu->isStepLocked(s) : false;
            const bool isPlay = (s == curStep);
            const bool isDiff = flashA > 0.05f && ((diffMask & (1u << s)) != 0u);

            const juce::Rectangle<float> sr(panel.getX() + 8.0f + static_cast<float>(s) * cw + 1.0f, sY, cw - 2.0f, 26.0f);
            juce::Colour c = (act == 0) ? ((s % 4 == 0) ? juce::Colour(0xFF1D2432) : juce::Colour(0xFF141923))
                                        : (act == 3 ? MiMOLookAndFeel::crayonOchre : accent);
            if (isDiff) c = c.interpolatedWith(juce::Colours::white, flashA * 0.45f);
            g.setColour(c.withAlpha(act > 0 ? (isPlay ? 0.98f : 0.72f) : 1.0f));
            g.fillRoundedRectangle(sr, 3.0f);
            if (isPlay) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(sr, 3.0f, 1.2f); }
            if (locked) { g.setColour(MiMOLookAndFeel::crayonOchre); g.fillEllipse(sr.getCentreX() - 2.0f, sr.getY() + 2.0f, 3.5f, 3.5f); }
            g.setColour(act > 0 ? juce::Colours::black : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(8.2f, juce::Font::bold));
            g.drawText(strumSymbol(act), sr.toNearestInt(), juce::Justification::centred);
        }

        drawQuickInstrumentFooter(g, panel, connected, "D=Giu • U=Su • X=Mute • A=Arp", accent);
        drawKnobRow(g, comp, node, accent);
        return true;
    }

    if (isMelodistId(node.id))
    {
        auto* me = findMelodistProc(comp, node.id);
        const bool followOn = me != nullptr ? me->getFollowStyle() : true;
        const bool lockOn   = me != nullptr ? me->isPatternLocked() : false;
        const int curStep   = me != nullptr ? me->getActiveStep() : 0;
        const int kRoot     = me != nullptr ? me->getActiveKeyRoot() : 0;
        const int scIdx     = me != nullptr ? me->getActiveScaleIdx() : 0;
        const int contour   = me != nullptr ? me->getContour() : 0;
        const int ideaSlot  = me != nullptr ? me->getIdeaSlot() : 0;

        uint32_t diffMask = 0u;
        const float flashA = updateAndGetFlashAlpha(node.id, me != nullptr ? me->getUiChangeRevision() : 1u,
                                                    me != nullptr ? me->getChangedStepMask() : 0u, diffMask);

        drawPlayerCardChrome(g, node, box, seed, isNodeSelected, glow, accent, followOn, lockOn, connected);

        g.setColour(juce::Colour(0xFF0C121B));
        g.fillRoundedRectangle(panel, 6.0f);
        g.setColour(accent.withAlpha(0.45f));
        g.drawRoundedRectangle(panel, 6.0f, 1.1f);

        const juce::String summary = juce::String(melodyContourName(contour))
            + " • " + dsp::theory::getNoteName(kRoot) + " " + dsp::theory::getScaleName(scIdx)
            + " • Idea #" + juce::String(ideaSlot + 1);
        drawGlassBoxBanner(g, panel, summary, flashA, accent);

        // Pulsanti Idea History (< NUOVA >)
        const juce::Rectangle<float> prevBtn(panel.getRight() - 88.0f, panel.getY() + 24.0f, 18.0f, 17.0f);
        const juce::Rectangle<float> newBtn (panel.getRight() - 68.0f, panel.getY() + 24.0f, 44.0f, 17.0f);
        const juce::Rectangle<float> nextBtn(panel.getRight() - 22.0f, panel.getY() + 24.0f, 16.0f, 17.0f);
        drawDarkPill(g, prevBtn, "<", false, accent);
        drawDarkPill(g, newBtn,  "NUOVA", true, accent);
        drawDarkPill(g, nextBtn, ">", false, accent);

        // Mini Piano Roll 16 step (y+44..122)
        const float prX = panel.getX() + 8.0f;
        const float prW = panel.getWidth() - 16.0f;
        const float prY = panel.getY() + 45.0f;
        const float prH = 77.0f;
        const float cw = prW / 16.0f;

        juce::Path contourLine;
        bool hasPrevPt = false;
        for (int s = 0; s < 16; ++s)
        {
            const int midi = me != nullptr ? me->getStepMidi(s) : -1;
            const int role = me != nullptr ? me->getStepRole(s) : 0;
            const bool locked = me != nullptr ? me->isStepLocked(s) : false;
            const bool isPlay = (s == curStep);
            const bool isDiff = flashA > 0.05f && ((diffMask & (1u << s)) != 0u);

            const juce::Rectangle<float> colR(prX + static_cast<float>(s) * cw + 1.0f, prY, cw - 2.0f, prH);
            g.setColour((s % 4 == 0) ? juce::Colour(0xFF1A2230) : juce::Colour(0xFF121822));
            g.fillRoundedRectangle(colR, 2.5f);

            if (midi >= 0)
            {
                const float normY = juce::jlimit(0.08f, 0.92f, static_cast<float>(midi - 55) / 33.0f);
                const float ny = colR.getBottom() - normY * (colR.getHeight() - 10.0f) - 5.0f;
                const juce::Rectangle<float> noteBox(colR.getX() + 1.0f, ny - 5.0f, colR.getWidth() - 2.0f, 10.0f);

                juce::Colour nc = (role == 1) ? MiMOLookAndFeel::crayonSage
                                              : (role == 3 ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonCyan);
                if (isDiff) nc = nc.interpolatedWith(juce::Colours::white, flashA * 0.5f);
                g.setColour(nc.withAlpha(isPlay ? 1.0f : 0.85f));
                g.fillRoundedRectangle(noteBox, 2.5f);

                const float ptX = noteBox.getCentreX();
                const float ptY = noteBox.getCentreY();
                if (!hasPrevPt) { contourLine.startNewSubPath(ptX, ptY); hasPrevPt = true; }
                else            { contourLine.lineTo(ptX, ptY); }
            }

            if (isPlay) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(colR, 2.5f, 1.1f); }
            if (locked) { g.setColour(MiMOLookAndFeel::crayonOchre); g.fillEllipse(colR.getCentreX() - 2.0f, colR.getY() + 2.0f, 3.5f, 3.5f); }
        }
        g.setColour(juce::Colours::white.withAlpha(0.28f));
        g.strokePath(contourLine, juce::PathStrokeType(1.2f));

        drawQuickInstrumentFooter(g, panel, connected, "Verde=Accordo • Ciano=Scala • R-Click=Pausa", accent);
        drawKnobRow(g, comp, node, accent);
        return true;
    }

    return false;
}

// ============================================================================
// Mouse Interaction
// ============================================================================
bool BuddyBandUi::handleMouseDownIfHandled(MainComponent& comp,
                                           CanvasNode& node,
                                           const juce::Point<float>& worldPt,
                                           const juce::MouseEvent& e)
{
    if (!isHandledId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);

    if (getCloseBtnRect(box).contains(worldPt))
    {
        comp.deleteNode(node.id);
        return true;
    }

    // ------------------------------------------------------------------------
    // Style & Band Director 2.0
    // ------------------------------------------------------------------------
    if (isStyleDirectorId(node.id))
    {
        auto* sd = findDirectorProc(comp, node.id);
        const int sIdx = sd != nullptr ? sd->getStyleIdx() : 0;

        const auto autoTBtn = getAutoTimbreBtnRect(box);
        if (autoTBtn.contains(worldPt) && sd != nullptr)
        {
            const bool next = !sd->isAutoTimbreEnabled();
            sd->setAutoTimbreEnabled(next);
            comp.showProjectToast(next ? "Auto-Timbro ON: i timbri Casiotone seguono lo stile"
                                       : "Auto-Timbro OFF: timbri manuali mantenuti");
            comp.repaint();
            return true;
        }

        const auto bandBtn = getCreaBandBtnRect(box);
        if (bandBtn.contains(worldPt))
        {
            const int linked = countLinkedBandBuddies(comp, node.id);
            if (linked == 0 && !e.mods.isRightButtonDown())
            {
                createFullBandFromDirector(comp, node.id, 0, false);
                return true;
            }
            juce::PopupMenu menu;
            menu.addSectionHeader("Band Casiotone & Mixer");
            if (linked > 0 && linked < 5)
                menu.addItem(1, "Completa Band (aggiungi Buddy mancanti)");
            if (linked > 0)
            {
                menu.addItem(2, "Adatta Timbri allo Stile corrente");
                menu.addItem(3, "Riordina Layout Band");
                menu.addSeparator();
            }
            menu.addItem(10, "Crea Band Completa (5 strumenti)");
            menu.addItem(11, "Crea Base Ritmica (Drums + Bass + Keys)");
            menu.addItem(12, "Crea Solo Groove (Drums + Bass)");
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&comp),
                               [&comp, nodeId = node.id](int res)
            {
                auto* proc = findDirectorProc(comp, nodeId);
                if (res == 1)      createFullBandFromDirector(comp, nodeId, 0, true);
                else if (res == 2) applyAutoTimbresForDirector(comp, nodeId, proc ? proc->getStyleIdx() : 0, true);
                else if (res == 3) realignBandLayout(comp, nodeId);
                else if (res == 10) createFullBandFromDirector(comp, nodeId, 0, false);
                else if (res == 11) createFullBandFromDirector(comp, nodeId, 1, false);
                else if (res == 12) createFullBandFromDirector(comp, nodeId, 2, false);
            });
            return true;
        }

        // Pill DNA
        const juce::Rectangle<float> dnaPill(box.getRight() - 72.0f, box.getY() + 8.0f, 42.0f, 17.0f);
        if (dnaPill.contains(worldPt))
        {
            juce::PopupMenu menu;
            menu.addSectionHeader("Style DNA & Strumenti");
            juce::PopupMenu scaleMenu;
            for (int sc = 0; sc < dsp::theory::kNumScales; ++sc)
                scaleMenu.addItem(100 + sc, dsp::theory::getScaleName(sc), true, sd != nullptr && sd->getScaleIdx() == sc);
            menu.addSubMenu("Scala Musicale", scaleMenu);
            menu.addItem(1, "Cambia Seed Variazioni (+1)");
            menu.addItem(2, "Ripristina Progressione Stile");
            menu.addItem(3, "Salva Preset Stile Utente...");
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&comp),
                               [&comp, nodeId = node.id](int res)
            {
                auto* proc = findDirectorProc(comp, nodeId);
                if (proc == nullptr || res == 0) return;
                if (res >= 100 && res < 120)
                {
                    proc->setScaleIdx(res - 100);
                    comp.repaint();
                }
                else if (res == 1)
                {
                    proc->bumpSeed();
                    comp.repaint();
                }
                else if (res == 2)
                {
                    proc->setStyleIdx(proc->getStyleIdx(), false);
                    comp.repaint();
                }
                else if (res == 3)
                {
                    auto custom = dsp::styles::getStyleDescriptor(proc->getStyleIdx());
                    custom.defaultBpm = proc->getTargetBpm();
                    custom.defaultSwing = proc->getSwing();
                    custom.defaultScaleIdx = proc->getScaleIdx();
                    custom.defaultPhraseBars = proc->getPhraseBars();
                    custom.defaultTurnaround = proc->isTurnaroundEnabled();
                    for (int i = 0; i < 4; ++i)
                        custom.progressions[0][static_cast<size_t>(i)] = { proc->getProgSlotOffset(i), proc->getProgSlotType(i) };
                    custom.name = "Custom " + custom.name;
                    const int newIdx = dsp::styles::StyleRegistry::instance().addOrUpdateCustomStyle(std::move(custom));
                    proc->setStyleIdx(newIdx, false);
                    comp.showProjectToast("Stile salvato nella libreria!");
                    comp.repaint();
                }
            });
            return true;
        }

        const juce::Rectangle<float> styleDrop(box.getX() + 14.0f, box.getY() + 34.0f, 146.0f, 22.0f);
        if (styleDrop.contains(worldPt))
        {
            juce::PopupMenu menu;
            const int count = dsp::styles::getStyleCount();
            for (int i = 0; i < count; ++i)
            {
                const auto& desc = dsp::styles::getStyleDescriptor(i);
                menu.addItem(i + 1, juce::String(desc.name) + " (" + juce::String(juce::roundToInt(desc.defaultBpm)) + " BPM)",
                             true, i == sIdx);
            }
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&comp),
                               [&comp, nodeId = node.id](int res)
            {
                if (res <= 0) return;
                const int nextIdx = res - 1;
                bool autoTimbre = false;
                if (auto* proc = findDirectorProc(comp, nodeId))
                {
                    proc->setStyleIdx(nextIdx, true);
                    autoTimbre = proc->isAutoTimbreEnabled();
                }
                for (auto& n : comp.nodes)
                    if (n.id == nodeId) syncParamFromProcessor(n, "style", static_cast<float>(nextIdx));
                if (autoTimbre)
                    applyAutoTimbresForDirector(comp, nodeId, nextIdx, false);
                comp.pushUndoSnapshot();
                comp.repaint();
            });
            return true;
        }

        const juce::Rectangle<float> syncBtn(styleDrop.getRight() + 5.0f, box.getY() + 34.0f, 64.0f, 22.0f);
        if (syncBtn.contains(worldPt))
        {
            if (sd != nullptr) sd->triggerStyleTempoSync();
            comp.repaint();
            return true;
        }

        const juce::Rectangle<float> lenBtn(syncBtn.getRight() + 5.0f, box.getY() + 34.0f, 34.0f, 22.0f);
        if (lenBtn.contains(worldPt) && sd != nullptr)
        {
            const int cur = sd->getPhraseBars();
            sd->setPhraseBars(cur == 4 ? 8 : (cur == 8 ? 16 : 4));
            comp.repaint();
            return true;
        }

        const juce::Rectangle<float> turnBtn(lenBtn.getRight() + 4.0f, box.getY() + 34.0f, 42.0f, 22.0f);
        if (turnBtn.contains(worldPt) && sd != nullptr)
        {
            sd->setTurnaroundEnabled(!sd->isTurnaroundEnabled());
            comp.repaint();
            return true;
        }

        const float mw = (box.getWidth() - 156.0f) / 3.0f;
        for (int m = 0; m < 3; ++m)
        {
            const juce::Rectangle<float> mb(box.getX() + 14.0f + static_cast<float>(m) * (mw + 3.0f), box.getY() + 60.0f, mw, 18.0f);
            if (mb.contains(worldPt) && sd != nullptr)
            {
                sd->setModeIdx(m);
                comp.repaint();
                return true;
            }
        }

        const juce::Rectangle<float> scalePill(box.getX() + 14.0f + 3.0f * (mw + 3.0f) + 4.0f, box.getY() + 60.0f, 64.0f, 18.0f);
        if (scalePill.contains(worldPt) && sd != nullptr)
        {
            sd->setScaleIdx((sd->getScaleIdx() + 1) % dsp::theory::kNumScales);
            comp.repaint();
            return true;
        }

        // Slider Mano 1/2 quando in modo MANO
        if (sd != nullptr && sd->getModeIdx() == 2)
        {
            const juce::Rectangle<float> h1Bar(box.getX() + 14.0f, box.getY() + 84.0f,  box.getWidth() - 88.0f, 18.0f);
            const juce::Rectangle<float> h2Bar(box.getX() + 14.0f, box.getY() + 106.0f, box.getWidth() - 88.0f, 18.0f);
            if (h1Bar.contains(worldPt))
            {
                comp.audioEngine.setModulation(node.id, "hand1", juce::jlimit(0.0f, 1.0f, (worldPt.x - h1Bar.getX()) / h1Bar.getWidth()));
                comp.dragMode = MainComponent::DragMode::InteractModule;
                comp.draggedNodeId = node.id;
                comp.repaint();
                return true;
            }
            if (h2Bar.contains(worldPt))
            {
                comp.audioEngine.setModulation(node.id, "hand2", juce::jlimit(0.0f, 1.0f, (worldPt.x - h2Bar.getX()) / h2Bar.getWidth()));
                comp.dragMode = MainComponent::DragMode::InteractModule;
                comp.draggedNodeId = node.id;
                comp.repaint();
                return true;
            }
        }

        // 4 Blocchi accordo editabili + VARIA
        const float chordAreaW = box.getWidth() - 134.0f;
        const float cw = chordAreaW / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            const juce::Rectangle<float> cb(box.getX() + 14.0f + static_cast<float>(i) * (cw + 2.0f), box.getY() + 130.0f, cw - 1.0f, 26.0f);
            if (cb.contains(worldPt) && sd != nullptr)
            {
                if (e.mods.isRightButtonDown())
                {
                    juce::PopupMenu chMenu;
                    for (int semi = 0; semi < 12; ++semi)
                        chMenu.addItem(1 + semi, dsp::theory::getNoteName((sd->getBaseRoot() + semi) % 12)
                                       + juce::String(dsp::theory::getChordSuffix(sd->getProgSlotType(i))));
                    chMenu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&comp),
                                         [&comp, nodeId = node.id, slot = i](int res)
                    {
                        if (res <= 0) return;
                        if (auto* proc = findDirectorProc(comp, nodeId))
                            proc->setProgSlot(slot, res - 1, proc->getProgSlotType(slot));
                        comp.repaint();
                    });
                }
                else
                {
                    sd->cycleProgSlotType(i);
                    comp.repaint();
                }
                return true;
            }
        }

        const juce::Rectangle<float> variaBtn(box.getX() + 18.0f + 4.0f * (cw + 2.0f), box.getY() + 130.0f, 44.0f, 26.0f);
        if (variaBtn.contains(worldPt) && sd != nullptr)
        {
            sd->cycleProgBank();
            comp.repaint();
            return true;
        }

        return false;
    }

    // ------------------------------------------------------------------------
    // Azioni comuni in testata & footer dei 5 Buddy Strumentisti
    // ------------------------------------------------------------------------
    auto applyFollow = [&](bool toggle) -> bool
    {
        if (auto* dr = findDrummerProc(comp, node.id)) { if (toggle) dr->setFollowStyle(!dr->getFollowStyle()); return true; }
        if (auto* ba = findBassistProc(comp, node.id)) { if (toggle) ba->setFollowStyle(!ba->getFollowStyle()); return true; }
        if (auto* pi = findPianoProc(comp, node.id))   { if (toggle) pi->setFollowStyle(!pi->getFollowStyle()); return true; }
        if (auto* gu = findGuitarProc(comp, node.id))  { if (toggle) gu->setFollowStyle(!gu->getFollowStyle()); return true; }
        if (auto* me = findMelodistProc(comp, node.id)){ if (toggle) me->setFollowStyle(!me->getFollowStyle()); return true; }
        return false;
    };
    auto applyLock = [&]() -> bool
    {
        if (auto* dr = findDrummerProc(comp, node.id)) { dr->setPatternLocked(!dr->isPatternLocked()); return true; }
        if (auto* ba = findBassistProc(comp, node.id)) { ba->setPatternLocked(!ba->isPatternLocked()); return true; }
        if (auto* pi = findPianoProc(comp, node.id))   { pi->setPatternLocked(!pi->isPatternLocked()); return true; }
        if (auto* gu = findGuitarProc(comp, node.id))  { gu->setPatternLocked(!gu->isPatternLocked()); return true; }
        if (auto* me = findMelodistProc(comp, node.id)){ me->setPatternLocked(!me->isPatternLocked()); return true; }
        return false;
    };

    if (getFollowPillRect(box).contains(worldPt) && applyFollow(true))
    {
        comp.repaint();
        return true;
    }
    if (getLockPillRect(box).contains(worldPt) && applyLock())
    {
        comp.repaint();
        return true;
    }
    if (getMidiPillRect(box).contains(worldPt))
    {
        freezePatternToTimeline(comp, node);
        comp.repaint();
        return true;
    }

    const auto panel = getPlayerPanelRect(box);
    if (!hasOutgoingConnection(comp, node.id) && getQuickInstBtnRect(panel).contains(worldPt))
    {
        createPairedInstrument(comp, node);
        return true;
    }

    // ------------------------------------------------------------------------
    // Interazioni specifiche nei Display dei 5 Buddy
    // ------------------------------------------------------------------------
    if (isDrummerId(node.id))
    {
        auto* dr = findDrummerProc(comp, node.id);
        const juce::Rectangle<float> fillBtn(panel.getRight() - 62.0f, panel.getY() + 24.0f, 56.0f, 17.0f);
        if (fillBtn.contains(worldPt) && dr != nullptr)
        {
            dr->triggerFillNow();
            comp.repaint();
            return true;
        }

        const float gridX = panel.getX() + 28.0f;
        const float gridW = panel.getWidth() - 36.0f;
        const float cw = gridW / 16.0f;
        const float gridY = panel.getY() + 45.0f;
        const float rh = 16.0f;
        for (int t = 0; t < 5; ++t)
        {
            for (int s = 0; s < 16; ++s)
            {
                const juce::Rectangle<float> cell(gridX + static_cast<float>(s) * cw, gridY + static_cast<float>(t) * rh, cw, rh);
                if (cell.contains(worldPt) && dr != nullptr)
                {
                    if (e.mods.isRightButtonDown() || e.mods.isShiftDown())
                        dr->toggleStepLock(t, s);
                    else
                        dr->toggleStep(t, s);
                    comp.repaint();
                    return true;
                }
            }
        }
    }
    else if (isBassistId(node.id))
    {
        auto* ba = findBassistProc(comp, node.id);
        const float cw = (panel.getWidth() - 16.0f) / 16.0f;
        const float cellY = panel.getY() + 34.0f;
        for (int s = 0; s < 16; ++s)
        {
            const juce::Rectangle<float> colR(panel.getX() + 8.0f + static_cast<float>(s) * cw, cellY, cw, 82.0f);
            if (colR.contains(worldPt) && ba != nullptr)
            {
                if (e.mods.isRightButtonDown() || e.mods.isShiftDown())
                    ba->toggleStepLock(s);
                else
                    ba->cycleStepDegree(s);
                comp.repaint();
                return true;
            }
        }
    }
    else if (isPianoId(node.id))
    {
        auto* pi = findPianoProc(comp, node.id);
        const float kbX = panel.getX() + 8.0f;
        const float cw = (panel.getWidth() - 16.0f) / 16.0f;
        const float rY = panel.getY() + 88.0f;
        for (int s = 0; s < 16; ++s)
        {
            const juce::Rectangle<float> sr(kbX + static_cast<float>(s) * cw, rY, cw, 30.0f);
            if (sr.contains(worldPt) && pi != nullptr)
            {
                if (e.mods.isRightButtonDown() || e.mods.isShiftDown())
                    pi->toggleStepLock(s);
                else
                    pi->toggleRhythmStep(s);
                comp.repaint();
                return true;
            }
        }
    }
    else if (isGuitaristId(node.id))
    {
        auto* gu = findGuitarProc(comp, node.id);
        const float cw = (panel.getWidth() - 16.0f) / 16.0f;
        const float sY = panel.getY() + 94.0f;
        for (int s = 0; s < 16; ++s)
        {
            const juce::Rectangle<float> sr(panel.getX() + 8.0f + static_cast<float>(s) * cw, sY, cw, 26.0f);
            if (sr.contains(worldPt) && gu != nullptr)
            {
                if (e.mods.isRightButtonDown() || e.mods.isShiftDown())
                    gu->toggleStepLock(s);
                else
                    gu->cycleStrumStep(s);
                comp.repaint();
                return true;
            }
        }
    }
    else if (isMelodistId(node.id))
    {
        auto* me = findMelodistProc(comp, node.id);
        const juce::Rectangle<float> prevBtn(panel.getRight() - 88.0f, panel.getY() + 24.0f, 18.0f, 17.0f);
        const juce::Rectangle<float> newBtn (panel.getRight() - 68.0f, panel.getY() + 24.0f, 44.0f, 17.0f);
        const juce::Rectangle<float> nextBtn(panel.getRight() - 22.0f, panel.getY() + 24.0f, 16.0f, 17.0f);
        if (me != nullptr)
        {
            if (prevBtn.contains(worldPt)) { me->prevIdea(); comp.repaint(); return true; }
            if (newBtn.contains(worldPt))  { me->generateNewIdea(); comp.repaint(); return true; }
            if (nextBtn.contains(worldPt)) { me->nextIdea(); comp.repaint(); return true; }

            const float prX = panel.getX() + 8.0f;
            const float cw = (panel.getWidth() - 16.0f) / 16.0f;
            const float prY = panel.getY() + 45.0f;
            for (int s = 0; s < 16; ++s)
            {
                const juce::Rectangle<float> colR(prX + static_cast<float>(s) * cw, prY, cw, 77.0f);
                if (colR.contains(worldPt))
                {
                    if (e.mods.isRightButtonDown())
                        me->toggleStepRest(s);
                    else if (e.mods.isShiftDown())
                        me->toggleStepLock(s);
                    else
                    {
                        const bool upperHalf = (worldPt.y < colR.getCentreY());
                        me->nudgeStepNote(s, upperHalf ? 2 : -2);
                    }
                    comp.repaint();
                    return true;
                }
            }
        }
    }

    return false;
}

bool BuddyBandUi::handleMouseDragIfHandled(MainComponent& comp,
                                           CanvasNode& node,
                                           const juce::Point<float>& worldPt,
                                           const juce::MouseEvent& /*e*/)
{
    if (!isStyleDirectorId(node.id))
        return false;

    auto* sd = findDirectorProc(comp, node.id);
    if (sd == nullptr || sd->getModeIdx() != 2)
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const juce::Rectangle<float> h1Bar(box.getX() + 14.0f, box.getY() + 84.0f,  box.getWidth() - 88.0f, 18.0f);
    const juce::Rectangle<float> h2Bar(box.getX() + 14.0f, box.getY() + 106.0f, box.getWidth() - 88.0f, 18.0f);
    if (worldPt.y <= h1Bar.getBottom() + 4.0f)
    {
        comp.audioEngine.setModulation(node.id, "hand1", juce::jlimit(0.0f, 1.0f, (worldPt.x - h1Bar.getX()) / h1Bar.getWidth()));
        return true;
    }
    if (worldPt.y <= h2Bar.getBottom() + 8.0f)
    {
        comp.audioEngine.setModulation(node.id, "hand2", juce::jlimit(0.0f, 1.0f, (worldPt.x - h2Bar.getX()) / h2Bar.getWidth()));
        return true;
    }
    return false;
}

void BuddyBandUi::handleMouseUpIfHandled(MainComponent& /*comp*/, CanvasNode& /*node*/) {}

bool BuddyBandUi::handleDoubleClickIfHandled(MainComponent& comp,
                                             CanvasNode& node,
                                             const juce::Point<float>& worldPt)
{
    if (!isHandledId(node.id) || isStyleDirectorId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    if (getPlayerPanelRect(box).contains(worldPt))
    {
        if (auto* dr = findDrummerProc(comp, node.id))      dr->clearUserOverrides();
        else if (auto* ba = findBassistProc(comp, node.id)) ba->clearUserOverrides();
        else if (auto* pi = findPianoProc(comp, node.id))   pi->clearUserOverrides();
        else if (auto* gu = findGuitarProc(comp, node.id))  gu->clearUserOverrides();
        else if (auto* me = findMelodistProc(comp, node.id)) me->clearUserOverrides();
        comp.showProjectToast("Modifiche manuali sbloccate (Pin Lock azzerato)");
        comp.repaint();
        return true;
    }
    return false;
}

} // namespace mimo
