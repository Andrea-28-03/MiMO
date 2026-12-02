#include "TimelineInspectorDock.h"
#include "TimelineView.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
const CanvasNode* findCanvasNodeConst(const std::vector<CanvasNode>& nodes, const juce::String& id) noexcept
{
    for (const auto& n : nodes)
        if (n.id == id)
            return &n;
    return nullptr;
}

CanvasNode* findCanvasNodeMut(std::vector<CanvasNode>& nodes, const juce::String& id) noexcept
{
    for (auto& n : nodes)
        if (n.id == id)
            return &n;
    return nullptr;
}

std::vector<const KnobParam*> collectEditableParams(const CanvasNode& node)
{
    std::vector<const KnobParam*> out;
    for (const auto& dp : node.directParams)
    {
        if (dp.key == "program" || dp.key == "bank")
            continue;
        out.push_back(&dp);
        if (out.size() >= 7) return out;
    }
    if (out.empty())
    {
        for (const auto& blk : node.innerBlocks)
        {
            for (const auto& p : blk.params)
            {
                out.push_back(&p);
                if (out.size() >= 7) return out;
            }
        }
    }
    return out;
}

struct InspectorGeom
{
    int trackIdx = -1;
    int clipIdx = -1;
    juce::Rectangle<float> closeBtn;
    juce::Rectangle<float> bodyViewport;
    juce::Rectangle<float> btnRec, btnSoloRec, btnMute, btnSolo, btnStudio;
    juce::Rectangle<float> btnAddInst, btnAddFx;
    juce::Rectangle<float> btnTonePrev, btnToneNext;
    juce::String toneNodeId;
    int currentToneNum = 1;

    struct ParamBar
    {
        juce::String nodeId;
        juce::String paramKey;
        juce::String label;
        juce::String valueText;
        float normVal = 0.5f;
        juce::Colour colour { 0xFF38BDF8 };
        juce::Rectangle<float> rect;
    };
    struct InstRow
    {
        juce::String nodeId;
        juce::String label;
        juce::Rectangle<float> nameRect;
        juce::Rectangle<float> swapRect;
        juce::Rectangle<float> jumpRect;
    };
    std::vector<InstRow> instRows;
    struct FxRow
    {
        juce::String nodeId;
        juce::Rectangle<float> nameRect;
        juce::Rectangle<float> bypassRect;
        juce::Rectangle<float> removeRect;
    };
    std::vector<FxRow> fxRows;
    std::vector<ParamBar> paramBars;
    juce::Rectangle<float> volBar, panBar, vuBar;
    juce::Rectangle<float> clipMuteBtn, clipLoopBtn, clipRevBtn, clipEditBtn;
    float totalContentH = 0.0f;

    static InspectorGeom build(const std::vector<CanvasNode>& nodes,
                               const std::vector<mimo::data::TimelineTrack>& tracks,
                               const TimelineLayout& lay, const TimelineUiState& st,
                               const juce::String& expNodeId, float curScrollY)
    {
        InspectorGeom g;
        const auto& r = lay.inspectorRect;
        if (r.isEmpty() || tracks.empty())
            return g;

        for (int i = 0; i < static_cast<int>(tracks.size()); ++i)
        {
            if (tracks[static_cast<size_t>(i)].id == st.selectedTrackId)
                { g.trackIdx = i; break; }
        }
        if (g.trackIdx < 0)
            g.trackIdx = 0;

        const auto& trk = tracks[static_cast<size_t>(g.trackIdx)];
        if (st.selectedClipId.isNotEmpty())
        {
            for (int ci = 0; ci < static_cast<int>(trk.clips.size()); ++ci)
                if (trk.clips[static_cast<size_t>(ci)].id == st.selectedClipId)
                    { g.clipIdx = ci; break; }
        }

        const float pad = 10.0f;
        const float innerW = r.getWidth() - pad * 2.0f;
        g.closeBtn = { r.getRight() - 26.0f, r.getY() + 7.0f, 18.0f, 18.0f };
        g.bodyViewport = { r.getX(), r.getY() + 28.0f, r.getWidth(), std::max(60.0f, r.getBottom() - (r.getY() + 28.0f)) };

        float y = g.bodyViewport.getY() + 2.0f - curScrollY;
        const float contentStartY = y;

        y += 34.0f; // track name + inputSources header space
        const float bw = (innerW - 12.0f) / 4.0f;
        g.btnRec     = { r.getX() + pad, y, bw, 22.0f };
        g.btnSoloRec = { g.btnRec.getRight() + 4.0f, y, bw, 22.0f };
        g.btnMute    = { g.btnSoloRec.getRight() + 4.0f, y, bw, 22.0f };
        g.btnSolo    = { g.btnMute.getRight() + 4.0f, y, bw, 22.0f };
        y += 27.0f;
        g.btnStudio = { r.getX() + pad, y, innerW, 22.0f };
        y += 29.0f;

        auto appendNodeParams = [&](const juce::String& nid, juce::Colour col)
        {
            const auto* sn = findCanvasNodeConst(nodes, nid);
            if (sn == nullptr) return;
            if (CanvasGraphHelper::supportsCt200ToneSelector(*sn))
            {
                g.toneNodeId = sn->id;
                g.currentToneNum = sn->toneNumber;
                g.btnTonePrev = { r.getX() + pad + 4.0f, y, 26.0f, 19.0f };
                g.btnToneNext = { r.getRight() - pad - 30.0f, y, 26.0f, 19.0f };
                y += 23.0f;
            }
            const auto params = collectEditableParams(*sn);
            for (const auto* prm : params)
            {
                ParamBar pb;
                pb.nodeId = sn->id;
                pb.paramKey = prm->key;
                pb.label = prm->label.isNotEmpty() ? prm->label : prm->key;
                pb.valueText = prm->getFormattedValue();
                pb.normVal = prm->getNormalized();
                pb.colour = col;
                pb.rect = { r.getX() + pad + 4.0f, y, innerW - 8.0f, 19.0f };
                g.paramBars.push_back(std::move(pb));
                y += 22.0f;
            }
            y += 3.0f;
        };

        // Sezione Strumento
        const bool canAttachToHw = (trk.kind == mimo::data::TimelineTrack::Kind::Hardware && trk.attachedInstrumentIds.empty());
        if (canAttachToHw)
            g.btnAddInst = { r.getRight() - pad - 68.0f, y - 2.0f, 68.0f, 17.0f };
        y += 18.0f;

        if (!trk.attachedInstrumentIds.empty())
        {
            const size_t maxInst = std::min<size_t>(2, trk.attachedInstrumentIds.size());
            for (size_t ii = 0; ii < maxInst; ++ii)
            {
                InstRow ir;
                ir.nodeId = trk.attachedInstrumentIds[ii];
                ir.label = (ii < trk.attachedInstrumentLabels.size()) ? trk.attachedInstrumentLabels[ii] : ir.nodeId;
                ir.jumpRect = { r.getRight() - pad - 24.0f, y, 24.0f, 20.0f };
                ir.swapRect = { ir.jumpRect.getX() - 56.0f, y, 53.0f, 20.0f };
                ir.nameRect = { r.getX() + pad, y, std::max(40.0f, ir.swapRect.getX() - (r.getX() + pad) - 4.0f), 20.0f };
                g.instRows.push_back(ir);
                y += 23.0f;
                if (expNodeId == ir.nodeId)
                    appendNodeParams(ir.nodeId, MiMOLookAndFeel::familyInstrument);
            }
        }
        else if (trk.kind == mimo::data::TimelineTrack::Kind::MidiInstrument && trk.nodeId.isNotEmpty())
        {
            InstRow ir;
            ir.nodeId = trk.nodeId;
            ir.label = trk.name.contains("·") ? trk.name.fromFirstOccurrenceOf("·", false, false).trim() : trk.name;
            ir.jumpRect = { r.getRight() - pad - 24.0f, y, 24.0f, 20.0f };
            ir.swapRect = { ir.jumpRect.getX() - 56.0f, y, 53.0f, 20.0f };
            ir.nameRect = { r.getX() + pad, y, std::max(40.0f, ir.swapRect.getX() - (r.getX() + pad) - 4.0f), 20.0f };
            g.instRows.push_back(ir);
            y += 23.0f;
            if (expNodeId == ir.nodeId)
                appendNodeParams(ir.nodeId, MiMOLookAndFeel::familyInstrument);
        }
        else
        {
            y += 18.0f;
        }
        y += 6.0f;

        // Sezione Catena FX + [+ FX]
        g.btnAddFx = { r.getRight() - pad - 44.0f, y - 2.0f, 44.0f, 17.0f };
        y += 18.0f;
        const size_t maxFx = std::min<size_t>(5, trk.fxNodeIds.size());
        for (size_t fi = 0; fi < maxFx; ++fi)
        {
            FxRow fr;
            fr.nodeId = trk.fxNodeIds[fi];
            fr.removeRect = { r.getRight() - pad - 20.0f, y, 20.0f, 20.0f };
            fr.bypassRect = { fr.removeRect.getX() - 36.0f, y, 33.0f, 20.0f };
            fr.nameRect   = { r.getX() + pad, y, std::max(40.0f, fr.bypassRect.getX() - (r.getX() + pad) - 4.0f), 20.0f };
            g.fxRows.push_back(fr);
            y += 23.0f;
            if (expNodeId == fr.nodeId)
                appendNodeParams(fr.nodeId, MiMOLookAndFeel::familyEffect);
        }
        if (maxFx == 0) y += 18.0f;
        y += 8.0f;

        // Channel Strip (Vol + Pan + VU)
        y += 18.0f;
        g.vuBar  = { r.getRight() - pad - 12.0f, y, 12.0f, 44.0f };
        const float sw = std::max(50.0f, g.vuBar.getX() - (r.getX() + pad) - 8.0f);
        g.volBar = { r.getX() + pad, y, sw, 20.0f };
        g.panBar = { r.getX() + pad, y + 24.0f, sw, 19.0f };
        y += 54.0f;

        // Clip selezionata
        if (g.clipIdx >= 0)
        {
            y += 36.0f;
            const float cw = (innerW - 8.0f) / 3.0f;
            g.clipMuteBtn = { r.getX() + pad, y, cw, 20.0f };
            g.clipLoopBtn = { g.clipMuteBtn.getRight() + 4.0f, y, cw, 20.0f };
            g.clipRevBtn  = { g.clipLoopBtn.getRight() + 4.0f, y, cw, 20.0f };
            y += 24.0f;
            g.clipEditBtn = { r.getX() + pad, y, innerW, 22.0f };
            y += 28.0f;
        }
        g.totalContentH = std::max(0.0f, y - contentStartY + 12.0f);
        return g;
    }
};

juce::String formatDbStr(float gain)
{
    if (gain <= 0.002f) return "-inf dB";
    const float db = 20.0f * std::log10(gain);
    return (db >= 0.0f ? "+" : "") + juce::String(db, 1) + " dB";
}
} // namespace

bool TimelineInspectorDock::setNodeParamNormalized(MainComponent& comp, const juce::String& nodeId,
                                                   const juce::String& paramKey, float norm, bool recordAuto)
{
    auto* node = findCanvasNodeMut(comp.nodes, nodeId);
    if (node == nullptr)
        return false;

    const float clamped = juce::jlimit(0.0f, 1.0f, norm);
    bool updated = false;
    for (auto& dp : node->directParams)
    {
        if (dp.key == paramKey)
        {
            dp.setFromNormalized(clamped);
            updated = true;
            break;
        }
    }
    if (!updated)
    {
        for (auto& blk : node->innerBlocks)
        {
            for (auto& p : blk.params)
            {
                if (p.key == paramKey)
                {
                    p.setFromNormalized(clamped);
                    updated = true;
                    break;
                }
            }
            if (updated) break;
        }
    }
    if (updated)
    {
        comp.audioEngine.setModulation(nodeId, paramKey, clamped);
        if (recordAuto)
            comp.recordAutomationForNodeParam(nodeId, paramKey, clamped, node->label);
    }
    return updated;
}

void TimelineInspectorDock::paint(juce::Graphics& g, const MainComponent& comp,
                                  const TimelineLayout& lay, const TimelineUiState& st)
{
    const auto& r = lay.inspectorRect;
    if (r.isEmpty()) return;

    ui::drawStudioPanel(g, r, 10.0f, MiMOLookAndFeel::crayonCyan, 0.04f);
    const auto geom = InspectorGeom::build(comp.nodes, comp.timeline.tracks, lay, st, expandedNodeId, scrollY);

    auto drawBtn = [&](const juce::Rectangle<float>& br, const juce::String& txt, bool on, juce::Colour col)
    {
        if (br.isEmpty()) return;
        const bool hov = br.contains(st.lastMousePos);
        g.setColour(on ? col.withAlpha(0.32f) : (hov ? MiMOLookAndFeel::paperCard.brighter(0.09f) : MiMOLookAndFeel::paperBg.withAlpha(0.82f)));
        g.fillRoundedRectangle(br, 5.0f);
        g.setColour(on ? col : MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(br, 5.0f, on ? 1.25f : 0.95f);
        g.setColour(on ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::fountainInk.withAlpha(0.86f));
        g.setFont(juce::Font(9.8f, on ? juce::Font::bold : juce::Font::plain));
        g.drawText(txt, br.toNearestInt(), juce::Justification::centred, true);
    };

    const float pad = 10.0f;
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("INSPECTOR TRACCIA", static_cast<int>(r.getX() + pad), static_cast<int>(r.getY() + 8.0f),
               static_cast<int>(r.getWidth() - 42.0f), 16, juce::Justification::centredLeft);
    drawBtn(geom.closeBtn, "X", false, MiMOLookAndFeel::crayonCherry);

    if (geom.trackIdx < 0)
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.5f, juce::Font::plain));
        g.drawText("Nessuna traccia collegata\nal SongMixer", r.reduced(12.0f).toNearestInt(), juce::Justification::centred, true);
        return;
    }

    juce::Graphics::ScopedSaveState gs(g);
    g.reduceClipRegion(geom.bodyViewport.toNearestInt());

    const auto& trk = comp.timeline.tracks[static_cast<size_t>(geom.trackIdx)];
    float y = geom.btnRec.getY() - 34.0f;

    g.setColour(trk.colour);
    g.fillRoundedRectangle(r.getX() + pad, y + 2.0f, 4.0f, 18.0f, 2.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.2f, juce::Font::bold));
    g.drawText(trk.name, static_cast<int>(r.getX() + pad + 9.0f), static_cast<int>(y),
               static_cast<int>(r.getWidth() - pad * 2.0f - 10.0f), 19, juce::Justification::centredLeft, true);

    if (!trk.inputSources.empty())
    {
        juce::String sTxt = "In: ";
        for (size_t i = 0; i < trk.inputSources.size(); ++i) sTxt += (i > 0 ? ", " : "") + trk.inputSources[i];
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText(sTxt, static_cast<int>(r.getX() + pad + 9.0f), static_cast<int>(y + 18.0f),
                   static_cast<int>(r.getWidth() - pad * 2.0f - 10.0f), 14, juce::Justification::centredLeft, true);
    }

    drawBtn(geom.btnRec,     "REC",   trk.recordArmed, MiMOLookAndFeel::crayonCherry);
    drawBtn(geom.btnSoloRec, "1-REC", false,           MiMOLookAndFeel::crayonCherry);
    drawBtn(geom.btnMute,    "MUTE",  trk.mute,        MiMOLookAndFeel::crayonOchre);
    drawBtn(geom.btnSolo,    "SOLO",  trk.solo,        MiMOLookAndFeel::crayonSage);
    drawBtn(geom.btnStudio,  "Apri Modulo in STUDIO ->", false, MiMOLookAndFeel::crayonCyan);

    auto drawParamBar = [&](const InspectorGeom::ParamBar& pb)
    {
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(pb.rect, 4.5f);
        const float fw = pb.rect.getWidth() * juce::jlimit(0.0f, 1.0f, pb.normVal);
        g.setColour(pb.colour.withAlpha(0.28f));
        g.fillRoundedRectangle(pb.rect.withWidth(fw), 4.5f);
        g.setColour(pb.colour);
        g.fillRect(pb.rect.getX() + 1.0f, pb.rect.getBottom() - 2.0f, std::max(0.0f, fw - 2.0f), 2.0f);
        g.setColour(MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(pb.rect, 4.5f, 0.85f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(pb.label + ": " + pb.valueText, pb.rect.reduced(5.0f, 0.0f).toNearestInt(),
                   juce::Justification::centredLeft, true);
    };

    auto drawToneBar = [&]()
    {
        if (geom.toneNodeId.isEmpty()) return;
        drawBtn(geom.btnTonePrev, "<", false, MiMOLookAndFeel::crayonOchre);
        drawBtn(geom.btnToneNext, ">", false, MiMOLookAndFeel::crayonOchre);
        const juce::Rectangle<float> mid(geom.btnTonePrev.getRight() + 4.0f, geom.btnTonePrev.getY(),
                                         std::max(30.0f, geom.btnToneNext.getX() - geom.btnTonePrev.getRight() - 8.0f), 19.0f);
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(mid, 4.5f);
        g.setColour(MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(mid, 4.5f, 0.85f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("Tone #" + juce::String(geom.currentToneNum), mid.toNearestInt(), juce::Justification::centred, true);
    };

    // Sezione Strumento
    const float instHeaderY = geom.btnStudio.getBottom() + 7.0f;
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
    g.setFont(juce::Font(9.8f, juce::Font::bold));
    g.drawText("STRUMENTO (CLICK = MODIFICA)", static_cast<int>(r.getX() + pad), static_cast<int>(instHeaderY),
               static_cast<int>(r.getWidth() - pad * 2.0f - (geom.btnAddInst.isEmpty() ? 0.0f : 72.0f)), 15, juce::Justification::centredLeft, true);
    drawBtn(geom.btnAddInst, "+ Strumento", false, MiMOLookAndFeel::familyInstrument);

    if (geom.instRows.empty())
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.8f, juce::Font::plain));
        g.drawText("Nessuno strumento associato", static_cast<int>(r.getX() + pad), static_cast<int>(instHeaderY + 18.0f),
                   static_cast<int>(r.getWidth() - pad * 2.0f), 16, juce::Justification::centredLeft);
    }
    else
    {
        for (const auto& ir : geom.instRows)
        {
            const bool isExp = (expandedNodeId == ir.nodeId);
            drawBtn(ir.nameRect, (isExp ? "v " : "> ") + ir.label, isExp, MiMOLookAndFeel::familyInstrument);
            drawBtn(ir.swapRect, "Cambia", false, MiMOLookAndFeel::crayonOchre);
            drawBtn(ir.jumpRect, "->", false, MiMOLookAndFeel::crayonCyan);
            if (isExp)
            {
                drawToneBar();
                for (const auto& pb : geom.paramBars)
                    if (pb.nodeId == ir.nodeId)
                        drawParamBar(pb);
            }
        }
    }

    // Sezione Catena FX
    const float fxHeaderY = geom.btnAddFx.getY() + 2.0f;
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
    g.setFont(juce::Font(9.8f, juce::Font::bold));
    g.drawText("CATENA EFFETTI", static_cast<int>(r.getX() + pad), static_cast<int>(fxHeaderY),
               static_cast<int>(r.getWidth() - pad * 2.0f - 48.0f), 15, juce::Justification::centredLeft);
    drawBtn(geom.btnAddFx, "+ FX", false, MiMOLookAndFeel::familyEffect);

    if (geom.fxRows.empty())
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.8f, juce::Font::plain));
        g.drawText("Nessun effetto — usa + FX o trascina da destra", static_cast<int>(r.getX() + pad), static_cast<int>(fxHeaderY + 18.0f),
                   static_cast<int>(r.getWidth() - pad * 2.0f), 16, juce::Justification::centredLeft, true);
    }
    else
    {
        for (size_t fi = 0; fi < geom.fxRows.size(); ++fi)
        {
            const auto& fr = geom.fxRows[fi];
            const juce::String fxLbl = (fi < trk.fxNodeLabels.size()) ? trk.fxNodeLabels[fi] : fr.nodeId;
            bool bypassed = false;
            if (const auto* sn = findCanvasNodeConst(comp.nodes, fr.nodeId))
                bypassed = sn->isBypassed;
            const bool isExp = (expandedNodeId == fr.nodeId);
            drawBtn(fr.nameRect,   (isExp ? "v " : "> ") + fxLbl, isExp || !bypassed, MiMOLookAndFeel::familyEffect);
            drawBtn(fr.bypassRect, bypassed ? "BYP" : "ON", !bypassed, MiMOLookAndFeel::crayonSage);
            drawBtn(fr.removeRect, "x", false, MiMOLookAndFeel::crayonCherry);
            if (isExp)
            {
                for (const auto& pb : geom.paramBars)
                    if (pb.nodeId == fr.nodeId)
                        drawParamBar(pb);
            }
        }
    }

    // Channel Strip
    const float stripHeaderY = geom.volBar.getY() - 18.0f;
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
    g.setFont(juce::Font(9.8f, juce::Font::bold));
    g.drawText("CHANNEL STRIP", static_cast<int>(r.getX() + pad), static_cast<int>(stripHeaderY),
               static_cast<int>(r.getWidth() - pad * 2.0f), 15, juce::Justification::centredLeft);

    const float volFillW = geom.volBar.getWidth() * juce::jlimit(0.0f, 1.0f, trk.volume / 1.5f);
    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(geom.volBar, 4.5f);
    g.setColour(trk.colour.withAlpha(0.32f));
    g.fillRoundedRectangle(geom.volBar.withWidth(volFillW), 4.5f);
    g.setColour(trk.colour);
    g.fillRect(geom.volBar.getX() + 1.0f, geom.volBar.getBottom() - 2.0f, std::max(0.0f, volFillW - 2.0f), 2.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawRoundedRectangle(geom.volBar, 4.5f, 0.9f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("Vol: " + formatDbStr(trk.volume), geom.volBar.toNearestInt(), juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(geom.panBar, 4.5f);
    const float pcx = geom.panBar.getCentreX();
    const float pkx = geom.panBar.getX() + (trk.pan * 0.5f + 0.5f) * geom.panBar.getWidth();
    g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.36f));
    g.fillRect(std::min(pcx, pkx), geom.panBar.getY() + 2.0f, std::max(2.0f, std::abs(pkx - pcx)), geom.panBar.getHeight() - 4.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawRoundedRectangle(geom.panBar, 4.5f, 0.9f);
    const juce::String panTxt = std::abs(trk.pan) < 0.03f ? "Pan: C"
        : ("Pan: " + juce::String(juce::roundToInt(std::abs(trk.pan) * 50.0f)) + (trk.pan < 0.0f ? "L" : "R"));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.8f, juce::Font::bold));
    g.drawText(panTxt, geom.panBar.toNearestInt(), juce::Justification::centred);

    float livePeak = 0.0f;
    if (const auto* sn = findCanvasNodeConst(comp.nodes, trk.nodeId))
        livePeak = (sn->isBypassed || trk.mute) ? 0.0f : juce::jlimit(0.0f, 1.0f, sn->peakLevel);
    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(geom.vuBar, 4.0f);
    if (livePeak > 0.01f)
    {
        const float fh = geom.vuBar.getHeight() * livePeak;
        g.setColour(livePeak > 0.88f ? MiMOLookAndFeel::alarmRed : MiMOLookAndFeel::crayonSage);
        g.fillRoundedRectangle(geom.vuBar.getX(), geom.vuBar.getBottom() - fh, geom.vuBar.getWidth(), fh, 3.0f);
    }

    // Clip Selezionata
    if (geom.clipIdx >= 0 && !geom.clipEditBtn.isEmpty())
    {
        const auto& clip = trk.clips[static_cast<size_t>(geom.clipIdx)];
        const float cy = geom.clipMuteBtn.getY() - 34.0f;
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
        g.setFont(juce::Font(9.8f, juce::Font::bold));
        g.drawText("CLIP SELEZIONATA", static_cast<int>(r.getX() + pad), static_cast<int>(cy),
                   static_cast<int>(r.getWidth() - pad * 2.0f), 14, juce::Justification::centredLeft);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.2f, juce::Font::bold));
        g.drawText(clip.name + " (" + juce::String(clip.lengthBeats, 1) + "b)",
                   static_cast<int>(r.getX() + pad), static_cast<int>(cy + 15.0f),
                   static_cast<int>(r.getWidth() - pad * 2.0f), 15, juce::Justification::centredLeft, true);

        drawBtn(geom.clipMuteBtn, "Mute", clip.muted, MiMOLookAndFeel::crayonOchre);
        drawBtn(geom.clipLoopBtn, "Loop", clip.looped, MiMOLookAndFeel::crayonSage);
        drawBtn(geom.clipRevBtn,  "Rev",  clip.reverse, MiMOLookAndFeel::crayonCherry);
        drawBtn(geom.clipEditBtn, "Apri Editor Dettaglio (E)", false, MiMOLookAndFeel::crayonCyan);
    }

    ui::drawScrollbarThumb(g, { r.getRight() - 4.5f, geom.bodyViewport.getY() + 2.0f, 3.5f, geom.bodyViewport.getHeight() - 4.0f },
                           scrollY, geom.totalContentH, geom.bodyViewport.getHeight());
}

bool TimelineInspectorDock::handleMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                            const juce::Point<float>& pt, const juce::MouseEvent&)
{
    if (!st.inspectorOpen || !lay.inspectorRect.contains(pt))
        return false;

    const auto geom = InspectorGeom::build(comp.nodes, comp.timeline.tracks, lay, st, expandedNodeId, scrollY);
    if (geom.closeBtn.contains(pt)) { st.inspectorOpen = false; comp.repaint(); return true; }
    if (geom.trackIdx < 0) return true;

    auto& trk = comp.timeline.tracks[static_cast<size_t>(geom.trackIdx)];
    if (geom.btnRec.contains(pt)) { TimelineView::pushUndoState(comp); trk.recordArmed = !trk.recordArmed; comp.markProjectDirty(); comp.repaint(); return true; }
    if (geom.btnSoloRec.contains(pt))
    {
        TimelineView::pushUndoState(comp);
        const juce::String tid = trk.id;
        for (auto& ot : comp.timeline.tracks) ot.recordArmed = (ot.id == tid);
        comp.showProjectToast("REC esclusivo: " + trk.name);
        comp.markProjectDirty(); comp.repaint(); return true;
    }
    if (geom.btnMute.contains(pt)) { TimelineView::pushUndoState(comp); trk.mute = !trk.mute; comp.pushTrackMixToSongMixer(trk); comp.markProjectDirty(); comp.repaint(); return true; }
    if (geom.btnSolo.contains(pt)) { TimelineView::pushUndoState(comp); trk.solo = !trk.solo; comp.pushTrackMixToSongMixer(trk); comp.markProjectDirty(); comp.repaint(); return true; }
    if (geom.btnStudio.contains(pt)) { comp.selectedNodeId = trk.nodeId; comp.activeTab = ActiveTab::Studio; comp.repaint(); return true; }

    if (!geom.btnAddInst.isEmpty() && geom.btnAddInst.contains(pt))
    {
        showAttachInstrumentMenu(comp, trk.nodeId, comp.localPointToGlobal(pt));
        return true;
    }
    if (!geom.btnAddFx.isEmpty() && geom.btnAddFx.contains(pt))
    {
        showAddEffectMenu(comp, trk.id, comp.localPointToGlobal(pt));
        return true;
    }

    if (geom.toneNodeId.isNotEmpty())
    {
        if (geom.btnTonePrev.contains(pt))
        {
            comp.applyCt200ToneToNode(geom.toneNodeId, std::max(1, geom.currentToneNum - 1), false, true);
            comp.repaint();
            return true;
        }
        if (geom.btnToneNext.contains(pt))
        {
            comp.applyCt200ToneToNode(geom.toneNodeId, geom.currentToneNum + 1, false, true);
            comp.repaint();
            return true;
        }
    }

    for (const auto& pb : geom.paramBars)
    {
        if (pb.rect.contains(pt))
        {
            comp.pushUndoSnapshot();
            const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - pb.rect.getX()) / std::max(1.0f, pb.rect.getWidth()));
            setNodeParamNormalized(comp, pb.nodeId, pb.paramKey, rel, true);
            activeDragTrackIdx = geom.trackIdx;
            activeDragControl = 3;
            activeDragParamNodeId = pb.nodeId;
            activeDragParamKey = pb.paramKey;
            comp.markProjectDirty();
            comp.repaint();
            return true;
        }
    }

    for (const auto& ir : geom.instRows)
    {
        if (ir.swapRect.contains(pt)) { showInstrumentSwapMenu(comp, ir.nodeId, comp.localPointToGlobal(pt)); return true; }
        if (ir.jumpRect.contains(pt)) { comp.selectedNodeId = ir.nodeId; comp.activeTab = ActiveTab::Studio; comp.repaint(); return true; }
        if (ir.nameRect.contains(pt))
        {
            expandedNodeId = (expandedNodeId == ir.nodeId) ? juce::String() : ir.nodeId;
            comp.repaint();
            return true;
        }
    }

    for (const auto& fr : geom.fxRows)
    {
        if (fr.removeRect.contains(pt)) { comp.removeEffectFromTimelineTrack(fr.nodeId); return true; }
        if (fr.bypassRect.contains(pt))
        {
            if (auto* sn = findCanvasNodeMut(comp.nodes, fr.nodeId))
                sn->isBypassed = !sn->isBypassed;
            comp.syncAudioRoutes();
            comp.markProjectDirty();
            comp.repaint();
            return true;
        }
        if (fr.nameRect.contains(pt))
        {
            expandedNodeId = (expandedNodeId == fr.nodeId) ? juce::String() : fr.nodeId;
            comp.repaint();
            return true;
        }
    }

    if (geom.volBar.contains(pt))
    {
        TimelineView::pushUndoState(comp);
        const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - geom.volBar.getX()) / std::max(1.0f, geom.volBar.getWidth()));
        trk.volume = rel * 1.5f;
        comp.pushTrackMixToSongMixer(trk);
        activeDragTrackIdx = geom.trackIdx;
        activeDragControl = 1;
        comp.markProjectDirty(); comp.repaint(); return true;
    }
    if (geom.panBar.contains(pt))
    {
        TimelineView::pushUndoState(comp);
        const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - geom.panBar.getX()) / std::max(1.0f, geom.panBar.getWidth()));
        trk.pan = rel * 2.0f - 1.0f;
        if (std::abs(trk.pan) < 0.05f) trk.pan = 0.0f;
        comp.pushTrackMixToSongMixer(trk);
        activeDragTrackIdx = geom.trackIdx;
        activeDragControl = 2;
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    if (geom.clipIdx >= 0)
    {
        auto& clip = trk.clips[static_cast<size_t>(geom.clipIdx)];
        if (geom.clipMuteBtn.contains(pt)) { TimelineView::pushUndoState(comp); clip.muted = !clip.muted; comp.markProjectDirty(); comp.repaint(); return true; }
        if (geom.clipLoopBtn.contains(pt)) { TimelineView::pushUndoState(comp); clip.looped = !clip.looped; if (clip.loopCycleBeats < 0.25) clip.loopCycleBeats = clip.lengthBeats; comp.markProjectDirty(); comp.repaint(); return true; }
        if (geom.clipRevBtn.contains(pt) && clip.type == mimo::data::TimelineClip::Type::Audio) { TimelineView::pushUndoState(comp); clip.reverse = !clip.reverse; comp.markProjectDirty(); comp.repaint(); return true; }
        if (geom.clipEditBtn.contains(pt)) { st.detailClipId = clip.id; st.bottomTab = TimelineBottomTab::Detail; st.detailOpen = true; comp.repaint(); return true; }
    }
    return true;
}

bool TimelineInspectorDock::handleMouseDrag(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st, const juce::Point<float>& pt)
{
    if (activeDragControl == 0)
        return false;

    const auto geom = InspectorGeom::build(comp.nodes, comp.timeline.tracks, lay, st, expandedNodeId, scrollY);
    if (activeDragControl == 3 && activeDragParamNodeId.isNotEmpty() && activeDragParamKey.isNotEmpty())
    {
        for (const auto& pb : geom.paramBars)
        {
            if (pb.nodeId == activeDragParamNodeId && pb.paramKey == activeDragParamKey)
            {
                const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - pb.rect.getX()) / std::max(1.0f, pb.rect.getWidth()));
                setNodeParamNormalized(comp, pb.nodeId, pb.paramKey, rel, true);
                comp.markProjectDirty();
                comp.repaint();
                return true;
            }
        }
        return true;
    }

    if (activeDragTrackIdx < 0 || activeDragTrackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return false;

    auto& trk = comp.timeline.tracks[static_cast<size_t>(activeDragTrackIdx)];
    if (activeDragControl == 1 && !geom.volBar.isEmpty())
    {
        const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - geom.volBar.getX()) / std::max(1.0f, geom.volBar.getWidth()));
        trk.volume = rel * 1.5f;
        comp.pushTrackMixToSongMixer(trk);
        comp.markProjectDirty(); comp.repaint();
    }
    else if (activeDragControl == 2 && !geom.panBar.isEmpty())
    {
        const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - geom.panBar.getX()) / std::max(1.0f, geom.panBar.getWidth()));
        trk.pan = rel * 2.0f - 1.0f;
        if (std::abs(trk.pan) < 0.05f) trk.pan = 0.0f;
        comp.pushTrackMixToSongMixer(trk);
        comp.markProjectDirty(); comp.repaint();
    }
    return true;
}

bool TimelineInspectorDock::handleMouseUp(MainComponent&)
{
    if (activeDragControl == 0)
        return false;
    activeDragControl = 0;
    activeDragTrackIdx = -1;
    activeDragParamNodeId.clear();
    activeDragParamKey.clear();
    return true;
}

bool TimelineInspectorDock::handleMouseMove(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st, const juce::Point<float>& pt)
{
    if (!st.inspectorOpen || !lay.inspectorRect.contains(pt))
        return false;
    comp.setMouseCursor(juce::MouseCursor::NormalCursor);
    return true;
}

bool TimelineInspectorDock::handleMouseWheel(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                             const juce::Point<float>& pt, const juce::MouseWheelDetails& wheel)
{
    if (!st.inspectorOpen || !lay.inspectorRect.contains(pt))
        return false;
    const auto geom = InspectorGeom::build(comp.nodes, comp.timeline.tracks, lay, st, expandedNodeId, scrollY);
    const float maxScroll = std::max(0.0f, geom.totalContentH - geom.bodyViewport.getHeight());
    scrollY = juce::jlimit(0.0f, maxScroll, scrollY - wheel.deltaY * 36.0f);
    comp.repaint();
    return true;
}

void TimelineInspectorDock::showInstrumentSwapMenu(MainComponent& comp, const juce::String& instNodeId, const juce::Point<float>& screenPt)
{
    const auto* instNode = findCanvasNodeConst(comp.nodes, instNodeId);
    if (instNode == nullptr)
        return;

    juce::PopupMenu menu;
    if (CanvasGraphHelper::supportsCt200ToneSelector(*instNode))
    {
        const int curTone = instNode->toneNumber;
        menu.addItem("Preset / Suono Precedente (-)", [&comp, instNodeId, curTone]
        {
            comp.applyCt200ToneToNode(instNodeId, std::max(1, curTone - 1), false, false);
        });
        menu.addItem("Preset / Suono Successivo (+)", [&comp, instNodeId, curTone]
        {
            comp.applyCt200ToneToNode(instNodeId, curTone + 1, false, false);
        });
        menu.addSeparator();
    }

    std::vector<juce::String> cats;
    for (const auto& it : comp.instrumentCatalog)
    {
        const juce::String cat = it.category.isNotEmpty() ? it.category : "Altri Strumenti";
        if (std::find(cats.begin(), cats.end(), cat) == cats.end())
            cats.push_back(cat);
    }
    for (const auto& cat : cats)
    {
        juce::PopupMenu sub;
        for (const auto& it : comp.instrumentCatalog)
        {
            const juce::String ic = it.category.isNotEmpty() ? it.category : "Altri Strumenti";
            if (ic != cat) continue;
            const bool isCurrent = (it.name == instNode->label && it.engine == instNode->instrumentEngine);
            sub.addItem(it.name, true, isCurrent, [&comp, instNodeId, it]
            {
                comp.swapInstrumentOnCanvasNode(instNodeId, it);
            });
        }
        if (sub.getNumItems() > 0)
            menu.addSubMenu(cat, sub);
    }

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineInspectorDock::showAddEffectMenu(MainComponent& comp, const juce::String& trackId, const juce::Point<float>& screenPt)
{
    juce::PopupMenu menu;
    std::vector<juce::String> cats;
    for (const auto& it : comp.effectCatalog)
    {
        const juce::String cat = it.category.isNotEmpty() ? it.category : "Altri Effetti";
        if (std::find(cats.begin(), cats.end(), cat) == cats.end())
            cats.push_back(cat);
    }
    for (const auto& cat : cats)
    {
        juce::PopupMenu sub;
        for (const auto& it : comp.effectCatalog)
        {
            const juce::String ec = it.category.isNotEmpty() ? it.category : "Altri Effetti";
            if (ec != cat) continue;
            sub.addItem(it.name, [&comp, trackId, it]
            {
                comp.addEffectToTimelineTrack(trackId, it);
            });
        }
        if (sub.getNumItems() > 0)
            menu.addSubMenu(cat, sub);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineInspectorDock::showAttachInstrumentMenu(MainComponent& comp, const juce::String& hwNodeId, const juce::Point<float>& screenPt)
{
    juce::PopupMenu menu;
    std::vector<juce::String> cats;
    for (const auto& it : comp.instrumentCatalog)
    {
        const juce::String cat = it.category.isNotEmpty() ? it.category : "Altri Strumenti";
        if (std::find(cats.begin(), cats.end(), cat) == cats.end())
            cats.push_back(cat);
    }
    for (const auto& cat : cats)
    {
        juce::PopupMenu sub;
        for (const auto& it : comp.instrumentCatalog)
        {
            const juce::String ic = it.category.isNotEmpty() ? it.category : "Altri Strumenti";
            if (ic != cat) continue;
            sub.addItem(it.name, [&comp, hwNodeId, it]
            {
                comp.assignInstrumentToHardware(hwNodeId, it);
                comp.syncTimelineTracksWithStudio();
                comp.timeline.bumpRevision();
                comp.markProjectDirty();
                comp.repaint();
            });
        }
        if (sub.getNumItems() > 0)
            menu.addSubMenu(cat, sub);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineInspectorDock::onNodeIdSwapped(const juce::String& oldId, const juce::String& newId)
{
    if (oldId.isEmpty() || newId.isEmpty() || oldId == newId)
        return;
    if (expandedNodeId == oldId)
        expandedNodeId = newId;
    if (activeDragParamNodeId == oldId)
        activeDragParamNodeId = newId;
}

} // namespace mimo
