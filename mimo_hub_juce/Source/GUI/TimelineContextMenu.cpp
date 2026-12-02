#include "TimelineView.h"
#include "TimelineInspectorDock.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/SampleBufferCache.h"
#include "../Data/SongExporter.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
void promptRenameDialog(MainComponent& comp, const juce::String& title, const juce::String& initialName,
                        std::function<void(const juce::String&)> onConfirm)
{
    auto* aw = new juce::AlertWindow(title, "Inserisci il nuovo nome:", juce::MessageBoxIconType::NoIcon, &comp);
    aw->addTextEditor("name", initialName, "Nome:");
    aw->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    aw->addButton("Annulla", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    aw->enterModalState(true, juce::ModalCallbackFunction::create([aw, onConfirm](int res)
    {
        if (res == 1)
        {
            const juce::String nextName = aw->getTextEditorContents("name").trim();
            if (nextName.isNotEmpty() && onConfirm)
                onConfirm(nextName);
        }
        delete aw;
    }), true);
}
} // namespace

void TimelineView::pushUndoState(MainComponent& comp)
{
    auto& st = uiState();
    const auto snap = comp.timeline.toVar();
    if (!st.undoStack.empty())
    {
        if (juce::JSON::toString(st.undoStack.back(), true) == juce::JSON::toString(snap, true))
            return;
    }
    st.undoStack.push_back(snap);
    if (st.undoStack.size() > 40)
        st.undoStack.erase(st.undoStack.begin());
    st.redoStack.clear();
}

bool TimelineView::undo(MainComponent& comp)
{
    auto& st = uiState();
    if (st.undoStack.empty())
        return false;

    st.redoStack.push_back(comp.timeline.toVar());
    comp.timeline.fromVar(st.undoStack.back());
    st.undoStack.pop_back();
    comp.syncTimelineTracksWithStudio();
    comp.audioEngine.getTimelinePlaybackEngine().syncFromProject(comp.timeline);
    comp.markProjectDirty();
    comp.repaint();
    return true;
}

bool TimelineView::redo(MainComponent& comp)
{
    auto& st = uiState();
    if (st.redoStack.empty())
        return false;

    st.undoStack.push_back(comp.timeline.toVar());
    comp.timeline.fromVar(st.redoStack.back());
    st.redoStack.pop_back();
    comp.syncTimelineTracksWithStudio();
    comp.audioEngine.getTimelinePlaybackEngine().syncFromProject(comp.timeline);
    comp.markProjectDirty();
    comp.repaint();
    return true;
}

void TimelineView::promptImportAudio(MainComponent& comp, int targetTrackIdx, double targetBeat)
{
    auto& st = uiState();
    st.importAudioChooser = std::make_unique<juce::FileChooser>(
        "Importa file Audio nella Timeline", juce::File(), "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff");
    st.importAudioChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [&comp, targetTrackIdx, targetBeat](const juce::FileChooser& chooser)
        {
            const auto f = chooser.getResult();
            uiState().importAudioChooser.reset();
            if (!f.existsAsFile()) return;

            pushUndoState(comp);
            comp.syncTimelineTracksWithStudio();
            int idx = targetTrackIdx;
            if (idx < 0 || idx >= static_cast<int>(comp.timeline.tracks.size()))
            {
                for (int i = 0; i < static_cast<int>(comp.timeline.tracks.size()); ++i)
                    if (comp.timeline.tracks[static_cast<size_t>(i)].kind == mimo::data::TimelineTrack::Kind::AudioMic)
                        { idx = i; break; }
                if (idx < 0 && !comp.timeline.tracks.empty()) idx = 0;
            }
            if (idx < 0) return;

            mimo::audio::SampleBufferCache::instance().requestLoadAsync(f.getFullPathName());
            double importLenBeats = 8.0;
            {
                juce::AudioFormatManager afm;
                afm.registerBasicFormats();
                if (auto reader = std::unique_ptr<juce::AudioFormatReader>(afm.createReaderFor(f)))
                {
                    if (reader->sampleRate > 0.0 && reader->lengthInSamples > 0)
                    {
                        const double durSec = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
                        const double bpm = std::max(30.0, static_cast<double>(comp.audioEngine.getGlobalTransport().getBpm()));
                        importLenBeats = std::max(0.25, durSec * (bpm / 60.0));
                    }
                }
            }
            auto& trk = comp.timeline.tracks[static_cast<size_t>(idx)];
            mimo::data::TimelineClip clip;
            clip.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
            clip.name = f.getFileNameWithoutExtension();
            clip.type = mimo::data::TimelineClip::Type::Audio;
            clip.startBeat = std::max(0.0, targetBeat);
            clip.lengthBeats = importLenBeats;
            clip.audioFilePath = f.getFullPathName();
            clip.colour = trk.colour;
            uiState().selectSingleClip(clip.id);
            trk.clips.push_back(std::move(clip));
            comp.markProjectDirty();
            comp.repaint();
        });
}

bool TimelineView::splitClipAtBeat(MainComponent& comp, int trackIdx, int clipIdx, double splitBeat)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return false;
    auto& clips = comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips;
    if (clipIdx < 0 || clipIdx >= static_cast<int>(clips.size()))
        return false;

    auto& orig = clips[static_cast<size_t>(clipIdx)];
    if (splitBeat <= orig.startBeat + 0.125 || splitBeat >= orig.startBeat + orig.lengthBeats - 0.125)
        return false;

    pushUndoState(comp);
    const double cutRel = splitBeat - orig.startBeat;
    auto rightClip = orig;
    rightClip.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
    rightClip.startBeat = splitBeat;
    rightClip.lengthBeats = orig.lengthBeats - cutRel;
    rightClip.offsetBeats = orig.offsetBeats + cutRel;
    rightClip.fadeInBeats = std::min(rightClip.fadeInBeats, rightClip.lengthBeats * 0.4);
    orig.lengthBeats = cutRel;
    orig.fadeOutBeats = std::min(orig.fadeOutBeats, orig.lengthBeats * 0.4);

    if (orig.type == mimo::data::TimelineClip::Type::Midi)
    {
        std::vector<mimo::data::TimelineMidiNote> leftNotes, rightNotes;
        for (const auto& mn : orig.midiNotes)
        {
            if (mn.startBeat < cutRel)
            {
                auto l = mn;
                l.lengthBeats = std::min(mn.lengthBeats, cutRel - mn.startBeat);
                leftNotes.push_back(l);
            }
            if (mn.startBeat + mn.lengthBeats > cutRel + 1e-4)
            {
                auto r = mn;
                r.id = comp.timeline.allocateUid();
                const double rStart = std::max(0.0, mn.startBeat - cutRel);
                const double rEnd = (mn.startBeat + mn.lengthBeats) - cutRel;
                r.startBeat = rStart;
                r.lengthBeats = std::max(0.0625, rEnd - rStart);
                rightNotes.push_back(r);
            }
        }
        orig.midiNotes = std::move(leftNotes);
        rightClip.midiNotes = std::move(rightNotes);
    }

    clips.push_back(std::move(rightClip));
    comp.markProjectDirty();
    comp.repaint();
    return true;
}

bool TimelineView::mergeSelectedMidiClips(MainComponent& comp)
{
    auto& st = uiState();
    for (auto& trk : comp.timeline.tracks)
    {
        std::vector<int> selIndices;
        for (int i = 0; i < static_cast<int>(trk.clips.size()); ++i)
        {
            const auto& c = trk.clips[static_cast<size_t>(i)];
            if (c.type == mimo::data::TimelineClip::Type::Midi && st.isClipSelected(c.id))
                selIndices.push_back(i);
        }
        if (selIndices.size() < 2)
            continue;

        pushUndoState(comp);
        double minBeat = 1e9, maxBeat = 0.0;
        for (int idx : selIndices)
        {
            const auto& c = trk.clips[static_cast<size_t>(idx)];
            minBeat = std::min(minBeat, c.startBeat);
            maxBeat = std::max(maxBeat, c.startBeat + c.lengthBeats);
        }

        mimo::data::TimelineClip merged;
        merged.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
        merged.name = trk.name + " Unita";
        merged.type = mimo::data::TimelineClip::Type::Midi;
        merged.startBeat = minBeat;
        merged.lengthBeats = std::max(0.5, maxBeat - minBeat);
        merged.colour = trk.colour;

        for (int idx : selIndices)
        {
            const auto& c = trk.clips[static_cast<size_t>(idx)];
            for (const auto& mn : c.midiNotes)
            {
                auto copy = mn;
                copy.id = comp.timeline.allocateUid();
                copy.startBeat = (c.startBeat + mn.startBeat) - minBeat;
                merged.midiNotes.push_back(copy);
            }
        }

        std::sort(selIndices.rbegin(), selIndices.rend());
        for (int idx : selIndices)
            trk.clips.erase(trk.clips.begin() + idx);
        st.selectSingleClip(merged.id);
        trk.clips.push_back(std::move(merged));
        comp.markProjectDirty();
        comp.repaint();
        return true;
    }
    return false;
}

bool TimelineView::quantizeClip(MainComponent& comp, const juce::String& clipId, double gridStep)
{
    for (auto& trk : comp.timeline.tracks)
    {
        for (auto& c : trk.clips)
        {
            if (c.id == clipId && c.type == mimo::data::TimelineClip::Type::Midi && !c.midiNotes.empty())
            {
                pushUndoState(comp);
                for (auto& mn : c.midiNotes)
                {
                    mn.startBeat = std::max(0.0, std::round(mn.startBeat / gridStep) * gridStep);
                    mn.lengthBeats = std::max(gridStep * 0.5, std::round(mn.lengthBeats / gridStep) * gridStep);
                }
                comp.timeline.syncLinkedPatternFrom(clipId);
                comp.markProjectDirty();
                comp.repaint();
                return true;
            }
        }
    }
    return false;
}

void TimelineView::zoomToFitSong(MainComponent& comp)
{
    auto& st = uiState();
    const auto lay = buildLayout(comp, st);
    const double maxB = std::max(16.0, comp.timeline.getMaxBeatLength() + 4.0);
    st.scrollBeat = 0.0;
    st.pixelsPerBeat = juce::jlimit(8.0, 180.0, static_cast<double>(lay.gridRect.getWidth()) / maxB);
    comp.repaint();
}

void TimelineView::zoomToSelection(MainComponent& comp)
{
    auto& st = uiState();
    const auto lay = buildLayout(comp, st);
    double minB = 1e9, maxB = -1e9;
    if (st.rangeSelectActive && st.rangeEndBeat > st.rangeStartBeat + 0.25)
    {
        minB = st.rangeStartBeat;
        maxB = st.rangeEndBeat;
    }
    else
    {
        for (const auto& trk : comp.timeline.tracks)
        {
            for (const auto& c : trk.clips)
            {
                if (st.isClipSelected(c.id))
                {
                    minB = std::min(minB, c.startBeat);
                    maxB = std::max(maxB, c.startBeat + c.lengthBeats);
                }
            }
        }
    }
    if (maxB > minB + 0.1)
    {
        const double span = std::max(1.0, maxB - minB);
        const double pad = span * 0.12;
        st.scrollBeat = std::max(0.0, minB - pad);
        st.pixelsPerBeat = juce::jlimit(8.0, 180.0, static_cast<double>(lay.gridRect.getWidth()) / (span + pad * 2.0));
        comp.repaint();
    }
    else
    {
        zoomToFitSong(comp);
    }
}

void TimelineView::splitAllTracksAtBeat(MainComponent& comp, double beatPos)
{
    std::vector<std::pair<int, int>> targets;
    for (int t = 0; t < static_cast<int>(comp.timeline.tracks.size()); ++t)
    {
        const auto& clips = comp.timeline.tracks[static_cast<size_t>(t)].clips;
        for (int c = static_cast<int>(clips.size()) - 1; c >= 0; --c)
        {
            const auto& cl = clips[static_cast<size_t>(c)];
            if (beatPos > cl.startBeat + 0.08 && beatPos < cl.startBeat + cl.lengthBeats - 0.08)
                targets.push_back({ t, c });
        }
    }
    if (targets.empty()) return;
    pushUndoState(comp);
    for (const auto& [t, c] : targets)
    {
        // Note: splitClipAtBeat pushes undo; direct tail call keeps behavior consistent across all split tracks.
        splitClipAtBeat(comp, t, c, beatPos);
    }
}

void TimelineView::createEmptyMidiClipAtPlayhead(MainComponent& comp)
{
    if (comp.timeline.tracks.empty())
        comp.syncTimelineTracksWithStudio();
    if (comp.timeline.tracks.empty())
        return;

    auto& st = uiState();
    int targetIdx = 0;
    for (int i = 0; i < static_cast<int>(comp.timeline.tracks.size()); ++i)
    {
        const auto& trk = comp.timeline.tracks[static_cast<size_t>(i)];
        if (trk.id == st.selectedTrackId && trk.kind != mimo::data::TimelineTrack::Kind::GroupBus)
        {
            targetIdx = i;
            break;
        }
        if (trk.kind == mimo::data::TimelineTrack::Kind::MidiInstrument && targetIdx == 0)
            targetIdx = i;
    }

    pushUndoState(comp);
    auto& trk = comp.timeline.tracks[static_cast<size_t>(targetIdx)];
    const double rawBeat = comp.audioEngine.getGlobalTransport().getContinuousBeatPos();
    const double snap = comp.timeline.effectiveSnapGrid(st.pixelsPerBeat, false);
    const double startB = snap > 0.0 ? std::round(rawBeat / snap) * snap : rawBeat;

    mimo::data::TimelineClip c;
    c.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
    c.name = trk.name + " Pattern";
    c.type = mimo::data::TimelineClip::Type::Midi;
    c.startBeat = std::max(0.0, startB);
    c.lengthBeats = 4.0;
    c.colour = trk.colour;
    st.selectedTrackId = trk.id;
    st.selectSingleClip(c.id);
    st.detailClipId = c.id;
    trk.clips.push_back(std::move(c));
    comp.markProjectDirty();
    comp.repaint();
}

void TimelineView::deleteSelectedClipsOrRange(MainComponent& comp)
{
    auto& st = uiState();
    if (st.rangeSelectActive && st.rangeEndBeat > st.rangeStartBeat + 1e-4)
    {
        pushUndoState(comp);
        const double rStart = st.rangeStartBeat;
        const double rEnd = st.rangeEndBeat;
        const int t0 = (st.rangeTrackStart >= 0) ? st.rangeTrackStart : 0;
        const int t1 = (st.rangeTrackEnd >= t0) ? std::min(t0 + (st.rangeTrackEnd - t0), static_cast<int>(comp.timeline.tracks.size()) - 1)
                                                : static_cast<int>(comp.timeline.tracks.size()) - 1;
        for (int ti = t0; ti <= t1; ++ti)
        {
            auto& trk = comp.timeline.tracks[static_cast<size_t>(ti)];
            for (int ci = static_cast<int>(trk.clips.size()) - 1; ci >= 0; --ci)
            {
                auto& c = trk.clips[static_cast<size_t>(ci)];
                const double cEnd = c.startBeat + c.lengthBeats;
                if (cEnd <= rStart + 1e-4 || c.startBeat >= rEnd - 1e-4)
                    continue;
                if (c.startBeat >= rStart - 1e-4 && cEnd <= rEnd + 1e-4)
                {
                    if (st.detailClipId == c.id) st.detailClipId.clear();
                    trk.clips.erase(trk.clips.begin() + ci);
                }
                else if (c.startBeat < rStart - 1e-4 && cEnd > rEnd + 1e-4)
                {
                    if (splitClipAtBeat(comp, ti, ci, rEnd))
                    {
                        trk.clips[static_cast<size_t>(ci)].lengthBeats = std::max(0.125, rStart - trk.clips[static_cast<size_t>(ci)].startBeat);
                    }
                }
                else if (c.startBeat < rStart)
                {
                    c.lengthBeats = std::max(0.125, rStart - c.startBeat);
                }
                else
                {
                    const double cutFront = rEnd - c.startBeat;
                    c.startBeat = rEnd;
                    c.lengthBeats = std::max(0.125, cEnd - rEnd);
                    c.offsetBeats += cutFront;
                }
            }
            for (auto& lane : trk.automationLanes)
            {
                lane.points.erase(std::remove_if(lane.points.begin(), lane.points.end(),
                    [rStart, rEnd](const auto& p) { return p.beatPos > rStart + 1e-4 && p.beatPos < rEnd - 1e-4; }),
                    lane.points.end());
            }
        }
        st.rangeSelectActive = false;
        comp.markProjectDirty();
        comp.repaint();
        return;
    }

    if (st.selectedClipIds.empty() && st.selectedClipId.isEmpty())
        return;

    bool erasedAny = false;
    for (auto& trk : comp.timeline.tracks)
    {
        for (int ci = static_cast<int>(trk.clips.size()) - 1; ci >= 0; --ci)
        {
            if (st.isClipSelected(trk.clips[static_cast<size_t>(ci)].id))
            {
                if (!erasedAny)
                {
                    pushUndoState(comp);
                    erasedAny = true;
                }
                if (st.detailClipId == trk.clips[static_cast<size_t>(ci)].id)
                    st.detailClipId.clear();
                trk.clips.erase(trk.clips.begin() + ci);
            }
        }
    }
    if (erasedAny)
    {
        st.selectedClipId.clear();
        st.selectedClipIds.clear();
        comp.markProjectDirty();
        comp.repaint();
    }
}

void TimelineView::showAddAutomationMenu(MainComponent& comp, int trackIdx, const juce::Point<float>& screenPt)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return;
    const auto& trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    juce::PopupMenu menu;

    const mimo::CanvasNode* linkedNode = nullptr;
    for (const auto& n : comp.nodes)
        if (n.id == trk.nodeId) { linkedNode = &n; break; }

    auto addParamItem = [&](const juce::String& pKey, const juce::String& pLbl, float curNorm, const juce::String& targetNid = {})
    {
        menu.addItem(pLbl, [&comp, trackIdx, pKey, pLbl, curNorm, targetNid]
        {
            if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
            pushUndoState(comp);
            auto& t = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
            auto& lane = t.getOrCreateAutomationLane(pKey, pLbl, t.colour, targetNid);
            lane.visible = true;
            t.expandedAutomation = true;
            if (lane.points.empty())
            {
                lane.insertPoint(0.0, curNorm, 0.0f, false);
                lane.insertPoint(16.0, curNorm, 0.0f, false);
            }
            comp.markProjectDirty();
            comp.repaint();
        });
    };

    if (linkedNode != nullptr)
    {
        for (const auto& dp : linkedNode->directParams)
            addParamItem(dp.key, dp.label.isNotEmpty() ? dp.label : dp.key, dp.getNormalized());
        for (const auto& b : linkedNode->innerBlocks)
            for (const auto& p : b.params)
                addParamItem(p.key, b.label + " : " + (p.label.isNotEmpty() ? p.label : p.key), p.getNormalized());
    }
    for (const auto& instId : trk.attachedInstrumentIds)
    {
        const mimo::CanvasNode* instNode = nullptr;
        for (const auto& n : comp.nodes)
            if (n.id == instId) { instNode = &n; break; }
        if (instNode == nullptr) continue;
        const juce::String instLbl = instNode->label.isNotEmpty() ? instNode->label : instNode->id;
        for (const auto& dp : instNode->directParams)
            addParamItem(dp.key, instLbl + " : " + (dp.label.isNotEmpty() ? dp.label : dp.key), dp.getNormalized(), instNode->id);
        for (const auto& b : instNode->innerBlocks)
            for (const auto& p : b.params)
                addParamItem(p.key, instLbl + " · " + b.label + " : " + (p.label.isNotEmpty() ? p.label : p.key), p.getNormalized(), instNode->id);
    }
    if (menu.getNumItems() == 0)
    {
        addParamItem("vol", "Volume Modulo", 0.75f);
        addParamItem("cutoff", "Filtro Cutoff", 0.65f);
        addParamItem("mix", "Dry/Wet Mix", 0.50f);
    }

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineView::showClipContextMenu(MainComponent& comp, int trackIdx, int clipIdx, const juce::Point<float>& screenPt)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
    auto& trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    if (clipIdx < 0 || clipIdx >= static_cast<int>(trk.clips.size())) return;
    const auto clipCopy = trk.clips[static_cast<size_t>(clipIdx)];
    const juce::String cId = clipCopy.id;

    juce::PopupMenu menu;
    menu.addItem("Apri Editor Dettaglio (Piano Roll / Audio)", [&comp, cId]
    {
        auto& st = uiState();
        st.selectSingleClip(cId);
        st.detailClipId = cId;
        st.detailOpen = true;
        comp.repaint();
    });
    menu.addItem("Dividi al Playhead (S)", [&comp, trackIdx, clipIdx]
    {
        splitClipAtBeat(comp, trackIdx, clipIdx, comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
    });
    menu.addItem("Duplica (Ctrl+D)", [&comp, trackIdx, clipIdx]
    {
        if (trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
        auto& cs = comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips;
        if (clipIdx >= static_cast<int>(cs.size())) return;
        pushUndoState(comp);
        auto cp = cs[static_cast<size_t>(clipIdx)];
        cp.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
        cp.startBeat += cp.lengthBeats;
        cp.takeGroupId = 0;
        for (auto& mn : cp.midiNotes) mn.id = comp.timeline.allocateUid();
        uiState().selectSingleClip(cp.id);
        cs.push_back(std::move(cp));
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem(clipCopy.looped ? "Disattiva Loop Clip (L)" : "Attiva Loop Clip (L)", [&comp, trackIdx, clipIdx]
    {
        pushUndoState(comp);
        auto& c = comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips[static_cast<size_t>(clipIdx)];
        c.looped = !c.looped;
        if (c.loopCycleBeats < 0.25) c.loopCycleBeats = c.lengthBeats;
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem(clipCopy.muted ? "Riattiva Clip (0)" : "Silenzia Clip (0)", [&comp, trackIdx, clipIdx]
    {
        pushUndoState(comp);
        auto& c = comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips[static_cast<size_t>(clipIdx)];
        c.muted = !c.muted;
        comp.markProjectDirty(); comp.repaint();
    });
    if (clipCopy.type == mimo::data::TimelineClip::Type::Audio)
    {
        menu.addItem(clipCopy.reverse ? "Disattiva Reverse Audio" : "Inverti Audio (Reverse)", [&comp, trackIdx, clipIdx]
        {
            pushUndoState(comp);
            auto& c = comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips[static_cast<size_t>(clipIdx)];
            c.reverse = !c.reverse;
            comp.markProjectDirty(); comp.repaint();
        });
        juce::PopupMenu fadeMenu;
        const std::pair<const char*, mimo::data::TimelineClip::FadeCurveType> kShapes[5] = {
            { "Lineare", mimo::data::TimelineClip::FadeCurveType::Linear },
            { "Constant Power (Sin)", mimo::data::TimelineClip::FadeCurveType::ConstantPower },
            { "Logaritmica (Fast)", mimo::data::TimelineClip::FadeCurveType::FastLog },
            { "Esponenziale (Slow)", mimo::data::TimelineClip::FadeCurveType::SlowExp },
            { "Curva S (Smooth)", mimo::data::TimelineClip::FadeCurveType::SCurve }
        };
        for (const auto& ks : kShapes)
        {
            const bool isCurrent = (clipCopy.fadeInShape == ks.second && clipCopy.fadeOutShape == ks.second);
            fadeMenu.addItem(ks.first, true, isCurrent, [&comp, trackIdx, clipIdx, shape = ks.second]
            {
                if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
                auto& cs = comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips;
                if (clipIdx < 0 || clipIdx >= static_cast<int>(cs.size())) return;
                pushUndoState(comp);
                cs[static_cast<size_t>(clipIdx)].fadeInShape = shape;
                cs[static_cast<size_t>(clipIdx)].fadeOutShape = shape;
                comp.markProjectDirty(); comp.repaint();
            });
        }
        menu.addSubMenu("Forma Fade In/Out", fadeMenu);
    }
    else
    {
        menu.addItem("Crea Istanza Collegata (Linked)", [&comp, trackIdx, clipIdx]
        {
            if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
            auto& cs = comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips;
            if (clipIdx < 0 || clipIdx >= static_cast<int>(cs.size())) return;
            pushUndoState(comp);
            auto& orig = cs[static_cast<size_t>(clipIdx)];
            if (orig.sharedPatternId.isEmpty())
                orig.sharedPatternId = "pat-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
            auto linked = orig;
            linked.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
            linked.startBeat += linked.lengthBeats;
            linked.takeGroupId = 0;
            for (auto& mn : linked.midiNotes) mn.id = comp.timeline.allocateUid();
            uiState().selectSingleClip(linked.id);
            cs.push_back(std::move(linked));
            comp.markProjectDirty(); comp.repaint();
        });
        if (comp.timeline.isClipLinked(cId))
        {
            menu.addItem("Rendi Unica (Make Unique)", [&comp, cId]
            {
                pushUndoState(comp);
                comp.timeline.makeClipUnique(cId);
                comp.markProjectDirty(); comp.repaint();
            });
        }
        menu.addItem("Quantizza Note 1/16 (Q)", [&comp, cId] { quantizeClip(comp, cId, 0.25); });
        menu.addItem("Consolida / Unisci Selezionate (Ctrl+J)", [&comp] { mergeSelectedMidiClips(comp); });
    }

    juce::PopupMenu colMenu;
    const std::pair<const char*, juce::Colour> kCols[6] = {
        { "Blu Input", MiMOLookAndFeel::familyInput },
        { "Corallo Strumenti", MiMOLookAndFeel::familyInstrument },
        { "Viola Effetti", MiMOLookAndFeel::familyEffect },
        { "Ocra Tempo", MiMOLookAndFeel::familyTempo },
        { "Verde Mix", MiMOLookAndFeel::familyMix },
        { "Magenta Visual", MiMOLookAndFeel::familyVisual }
    };
    for (const auto& kc : kCols)
    {
        colMenu.addItem(kc.first, [&comp, trackIdx, clipIdx, col = kc.second]
        {
            pushUndoState(comp);
            comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips[static_cast<size_t>(clipIdx)].colour = col;
            comp.markProjectDirty(); comp.repaint();
        });
    }
    menu.addSubMenu("Cambia Colore", colMenu);
    menu.addItem("Rinomina Clip...", [&comp, trackIdx, clipIdx, oldName = clipCopy.name]
    {
        promptRenameDialog(comp, "Rinomina Clip", oldName, [&comp, trackIdx, clipIdx](const juce::String& n)
        {
            pushUndoState(comp);
            comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips[static_cast<size_t>(clipIdx)].name = n;
            comp.markProjectDirty(); comp.repaint();
        });
    });
    menu.addSeparator();
    {
        juce::PopupMenu expMenu;
        const bool isMidiClip = (clipCopy.type == mimo::data::TimelineClip::Type::Midi
                                 || clipCopy.type == mimo::data::TimelineClip::Type::Pattern)
                                && !clipCopy.midiNotes.empty();
        expMenu.addItem("Esporta Audio WAV (24-bit)...", [&comp, trackIdx, clipIdx]
        {
            mimo::data::SongExporter::promptExportClipWav(comp, trackIdx, clipIdx);
        });
        expMenu.addItem("Esporta MIDI (.mid)...", isMidiClip, false, [&comp, trackIdx, clipIdx]
        {
            mimo::data::SongExporter::promptExportClipMidi(comp, trackIdx, clipIdx);
        });
        menu.addSubMenu("Esporta solo questa clip", expMenu);
    }
    menu.addSeparator();
    menu.addItem("Elimina Clip (Canc)", [&comp, trackIdx, clipIdx, cId]
    {
        pushUndoState(comp);
        auto& cs = comp.timeline.tracks[static_cast<size_t>(trackIdx)].clips;
        cs.erase(cs.begin() + clipIdx);
        auto& st = uiState();
        if (st.detailClipId == cId) { st.detailOpen = false; st.detailClipId.clear(); }
        st.selectSingleClip({});
        comp.markProjectDirty(); comp.repaint();
    });

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineView::showTrackContextMenu(MainComponent& comp, int trackIdx, const juce::Point<float>& screenPt)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
    const auto trkCopy = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    juce::PopupMenu menu;
    if (trkCopy.disconnectedFromMixer)
    {
        menu.addItem("Ricollega al SongMixer in STUDIO (->)", [&comp, nodeId = trkCopy.nodeId]
        {
            comp.selectedNodeId = nodeId;
            comp.activeTab = ActiveTab::Studio;
            comp.repaint();
        });
        menu.addItem("Elimina traccia scollegata e dati", [&comp, trackIdx]
        {
            if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
            pushUndoState(comp);
            const juce::String tid = comp.timeline.tracks[static_cast<size_t>(trackIdx)].id;
            comp.timeline.tracks.erase(comp.timeline.tracks.begin() + trackIdx);
            if (uiState().selectedTrackId == tid) uiState().selectedTrackId.clear();
            comp.markProjectDirty(); comp.repaint();
        });
        menu.addSeparator();
    }
    menu.addItem("+ Nuova Clip MIDI al Playhead", [&comp, trackIdx]
    {
        pushUndoState(comp);
        auto& t = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
        mimo::data::TimelineClip c;
        c.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
        c.name = t.name + " MIDI";
        c.type = mimo::data::TimelineClip::Type::Midi;
        const int bpb = std::max(1, comp.audioEngine.getGlobalTransport().getTimeSigNum());
        c.startBeat = std::floor(comp.audioEngine.getGlobalTransport().getContinuousBeatPos() / bpb) * bpb;
        c.lengthBeats = static_cast<double>(bpb * 4);
        c.colour = t.colour;
        uiState().selectSingleClip(c.id);
        t.clips.push_back(std::move(c));
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem("Importa File Audio...", [&comp, trackIdx]
    {
        promptImportAudio(comp, trackIdx, comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
    });
    menu.addItem("+ Aggiungi Corsia Automazione...", [&comp, trackIdx, screenPt]
    {
        showAddAutomationMenu(comp, trackIdx, screenPt);
    });
    menu.addItem("Registra SOLO questa traccia (Solo-REC)", [&comp, trackIdx]
    {
        if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
        pushUndoState(comp);
        const juce::String targetId = comp.timeline.tracks[static_cast<size_t>(trackIdx)].id;
        for (auto& ot : comp.timeline.tracks)
            ot.recordArmed = (ot.id == targetId);
        comp.showProjectToast("REC esclusivo: " + comp.timeline.tracks[static_cast<size_t>(trackIdx)].name);
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem("Mostra Modulo in STUDIO (->)", [&comp, nodeId = trkCopy.nodeId]
    {
        comp.selectedNodeId = nodeId;
        comp.activeTab = ActiveTab::Studio;
        comp.repaint();
    });
    const juce::String swapTargetId = !trkCopy.attachedInstrumentIds.empty()
        ? trkCopy.attachedInstrumentIds.front()
        : ((trkCopy.kind == mimo::data::TimelineTrack::Kind::MidiInstrument) ? trkCopy.nodeId : juce::String{});
    if (swapTargetId.isNotEmpty())
    {
        menu.addItem("Cambia Strumento / Suono...", [&comp, swapTargetId, screenPt]
        {
            TimelineInspectorDock::showInstrumentSwapMenu(comp, swapTargetId, screenPt);
        });
    }
    juce::PopupMenu hMenu;
    hMenu.addItem("Compatta (54 px)", [&comp, trackIdx] { comp.timeline.tracks[static_cast<size_t>(trackIdx)].laneHeightPx = 54.0f; comp.repaint(); });
    hMenu.addItem("Normale (72 px)",  [&comp, trackIdx] { comp.timeline.tracks[static_cast<size_t>(trackIdx)].laneHeightPx = 72.0f; comp.repaint(); });
    hMenu.addItem("Ampia (110 px)",   [&comp, trackIdx] { comp.timeline.tracks[static_cast<size_t>(trackIdx)].laneHeightPx = 110.0f; comp.repaint(); });
    menu.addSubMenu("Altezza Traccia", hMenu);
    menu.addItem("Reset Volume (0 dB) & Pan (C)", [&comp, trackIdx]
    {
        pushUndoState(comp);
        auto& t = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
        t.volume = 1.0f; t.pan = 0.0f;
        comp.pushTrackMixToSongMixer(t);
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addSeparator();
    {
        juce::PopupMenu expMenu;
        bool hasMidi = false;
        for (const auto& c : trkCopy.clips)
            if (!c.muted && (c.type == mimo::data::TimelineClip::Type::Midi || c.type == mimo::data::TimelineClip::Type::Pattern) && !c.midiNotes.empty())
                { hasMidi = true; break; }
        expMenu.addItem("Esporta Audio WAV (24-bit)...", [&comp, trackIdx]
        {
            mimo::data::SongExporter::promptExportTrackWav(comp, trackIdx);
        });
        expMenu.addItem("Esporta MIDI (.mid)...", hasMidi, false, [&comp, trackIdx]
        {
            mimo::data::SongExporter::promptExportTrackMidi(comp, trackIdx);
        });
        menu.addSubMenu("Esporta solo questa traccia", expMenu);
    }

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineView::showSectionContextMenu(MainComponent& comp, int secIdx, const juce::Point<float>& screenPt)
{
    if (secIdx < 0 || secIdx >= static_cast<int>(comp.timeline.sections.size())) return;
    const auto secCopy = comp.timeline.sections[static_cast<size_t>(secIdx)];
    juce::PopupMenu menu;
    menu.addItem("Imposta Loop A-B su Sezione", [&comp, secCopy]
    {
        auto& tr = comp.audioEngine.getGlobalTransport();
        const int bpb = std::max(1, tr.getTimeSigNum());
        const int sBar = std::max(1, static_cast<int>(std::round(secCopy.startBeat / bpb)) + 1);
        const int eBar = std::max(sBar + 1, sBar + static_cast<int>(std::round(secCopy.lengthBeats / bpb)));
        tr.setLoopRangeBars(sBar, eBar);
        if (!tr.getSnapshot().loopEnabled) tr.toggleLoop();
        tr.seekToBeat(secCopy.startBeat);
        comp.repaint();
    });
    menu.addItem("Rinomina Sezione...", [&comp, secIdx, oldName = secCopy.name]
    {
        promptRenameDialog(comp, "Rinomina Sezione", oldName, [&comp, secIdx](const juce::String& n)
        {
            pushUndoState(comp);
            comp.timeline.sections[static_cast<size_t>(secIdx)].name = n;
            comp.markProjectDirty(); comp.repaint();
        });
    });
    menu.addItem("Durata: 4 Battute (16 beat)", [&comp, secIdx] { pushUndoState(comp); comp.timeline.sections[static_cast<size_t>(secIdx)].lengthBeats = 16.0; comp.markProjectDirty(); comp.repaint(); });
    menu.addItem("Durata: 8 Battute (32 beat)", [&comp, secIdx] { pushUndoState(comp); comp.timeline.sections[static_cast<size_t>(secIdx)].lengthBeats = 32.0; comp.markProjectDirty(); comp.repaint(); });
    menu.addItem("Elimina Sezione", [&comp, secIdx]
    {
        if (comp.timeline.sections.size() <= 1) return;
        pushUndoState(comp);
        comp.timeline.sections.erase(comp.timeline.sections.begin() + secIdx);
        comp.markProjectDirty(); comp.repaint();
    });

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineView::showAutomationPointMenu(MainComponent& comp, int trackIdx, int laneIdx, int ptIdx, const juce::Point<float>& screenPt)
{
    auto& lane = comp.timeline.tracks[static_cast<size_t>(trackIdx)].automationLanes[static_cast<size_t>(laneIdx)];
    if (ptIdx < 0 || ptIdx >= static_cast<int>(lane.points.size())) return;
    const bool isHold = lane.points[static_cast<size_t>(ptIdx)].stepHold;
    juce::PopupMenu menu;
    menu.addItem(isHold ? "Usa Curva Continua" : "Salto Netto (Step Hold)", [&comp, trackIdx, laneIdx, ptIdx]
    {
        pushUndoState(comp);
        auto& pt = comp.timeline.tracks[static_cast<size_t>(trackIdx)].automationLanes[static_cast<size_t>(laneIdx)].points[static_cast<size_t>(ptIdx)];
        pt.stepHold = !pt.stepHold;
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem("Reset Tensione Segmento", [&comp, trackIdx, laneIdx, ptIdx]
    {
        pushUndoState(comp);
        comp.timeline.tracks[static_cast<size_t>(trackIdx)].automationLanes[static_cast<size_t>(laneIdx)].points[static_cast<size_t>(ptIdx)].tension = 0.0f;
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem("Elimina Punto", [&comp, trackIdx, laneIdx, ptIdx]
    {
        pushUndoState(comp);
        comp.timeline.tracks[static_cast<size_t>(trackIdx)].automationLanes[static_cast<size_t>(laneIdx)].removePointAt(static_cast<size_t>(ptIdx));
        comp.markProjectDirty(); comp.repaint();
    });

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineView::showEmptyGridContextMenu(MainComponent& comp, int trackIdx, double beatAt, const juce::Point<float>& screenPt)
{
    juce::PopupMenu menu;
    menu.addItem("+ Nuova Clip MIDI qui", [&comp, trackIdx, beatAt]
    {
        if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
        pushUndoState(comp);
        auto& trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
        mimo::data::TimelineClip c;
        c.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
        c.name = trk.name + " MIDI";
        c.type = mimo::data::TimelineClip::Type::Midi;
        c.startBeat = std::max(0.0, beatAt);
        c.lengthBeats = 8.0;
        c.colour = trk.colour;
        uiState().selectSingleClip(c.id);
        trk.clips.push_back(std::move(c));
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem("+ Importa File Audio qui...", [&comp, trackIdx, beatAt]
    {
        promptImportAudio(comp, trackIdx, beatAt);
    });
    menu.addItem("+ Nuova Sezione Arrangiamento", [&comp]
    {
        pushUndoState(comp);
        comp.timeline.addSection({}, 16.0);
        comp.markProjectDirty(); comp.repaint();
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

bool TimelineView::handleFilesDropped(MainComponent& comp, const juce::StringArray& files, const juce::Point<float>& pt)
{
    juce::String audioPath;
    for (const auto& f : files)
    {
        const juce::String ext = juce::File(f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".aif" || ext == ".aiff")
        {
            audioPath = f;
            break;
        }
    }
    if (audioPath.isEmpty())
        return false;

    pushUndoState(comp);
    auto& st = uiState();
    const auto lay = buildLayout(comp, st);
    int targetTrkIdx = -1;
    for (const auto& row : lay.rows)
        if (row.laneRect.contains(pt) || row.headerRect.contains(pt))
            { targetTrkIdx = row.trackIdx; break; }
    if (targetTrkIdx < 0 && !comp.timeline.tracks.empty())
        targetTrkIdx = 0;
    if (targetTrkIdx < 0)
        return false;

    mimo::audio::SampleBufferCache::instance().requestLoadAsync(audioPath);
    double importLenBeats = 8.0;
    {
        juce::AudioFormatManager afm;
        afm.registerBasicFormats();
        if (auto reader = std::unique_ptr<juce::AudioFormatReader>(afm.createReaderFor(juce::File(audioPath))))
        {
            if (reader->sampleRate > 0.0 && reader->lengthInSamples > 0)
            {
                const double durSec = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
                const double bpm = std::max(30.0, static_cast<double>(comp.audioEngine.getGlobalTransport().getBpm()));
                importLenBeats = std::max(0.25, durSec * (bpm / 60.0));
            }
        }
    }
    auto& trk = comp.timeline.tracks[static_cast<size_t>(targetTrkIdx)];
    mimo::data::TimelineClip clip;
    clip.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
    clip.name = juce::File(audioPath).getFileNameWithoutExtension();
    clip.type = mimo::data::TimelineClip::Type::Audio;
    clip.startBeat = std::max(0.0, std::floor(lay.xToBeat(pt.x)));
    clip.lengthBeats = importLenBeats;
    clip.audioFilePath = audioPath;
    clip.colour = trk.colour;
    st.selectSingleClip(clip.id);
    trk.clips.push_back(std::move(clip));
    comp.markProjectDirty();
    comp.repaint();
    return true;
}

} // namespace mimo
