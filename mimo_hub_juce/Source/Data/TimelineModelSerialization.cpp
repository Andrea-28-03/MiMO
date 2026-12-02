#include "TimelineModel.h"
#include <algorithm>
#include <cmath>

namespace mimo::data
{

namespace
{
juce::String clipTypeToString(TimelineClip::Type t)
{
    switch (t)
    {
        case TimelineClip::Type::Audio:      return "audio";
        case TimelineClip::Type::Midi:       return "midi";
        case TimelineClip::Type::Pattern:    return "pattern";
        case TimelineClip::Type::Automation: return "automation";
    }
    return "midi";
}

TimelineClip::Type stringToClipType(const juce::String& s)
{
    if (s == "audio")      return TimelineClip::Type::Audio;
    if (s == "pattern")    return TimelineClip::Type::Pattern;
    if (s == "automation") return TimelineClip::Type::Automation;
    return TimelineClip::Type::Midi;
}

juce::String trackKindToString(TimelineTrack::Kind k)
{
    switch (k)
    {
        case TimelineTrack::Kind::MidiInstrument: return "midi";
        case TimelineTrack::Kind::AudioMic:       return "audio";
        case TimelineTrack::Kind::GroupBus:       return "group";
        case TimelineTrack::Kind::Master:         return "master";
        case TimelineTrack::Kind::Hardware:       return "hardware";
    }
    return "midi";
}

TimelineTrack::Kind stringToTrackKind(const juce::String& s)
{
    if (s == "audio")    return TimelineTrack::Kind::AudioMic;
    if (s == "group")    return TimelineTrack::Kind::GroupBus;
    if (s == "master")   return TimelineTrack::Kind::Master;
    if (s == "hardware") return TimelineTrack::Kind::Hardware;
    return TimelineTrack::Kind::MidiInstrument;
}
} // namespace

// ============================================================================
// JSON Serialization (.mimosong v5)
// ============================================================================
juce::var TimelineProject::toVar() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("version", version);
    root->setProperty("ghostHandsEnabled", ghostHandsEnabled);
    root->setProperty("proMode", proMode);
    root->setProperty("punchInOutEnabled", punchInOutEnabled);
    root->setProperty("punchInBeat", punchInBeat);
    root->setProperty("punchOutBeat", punchOutBeat);
    root->setProperty("showAllAutomation", showAllAutomation);
    root->setProperty("snapBeats", snapBeats);
    root->setProperty("snapEnabled", snapEnabled);
    if (snapMagnetic) root->setProperty("snapMagnetic", true);
    if (recMode != 0) root->setProperty("recMode", recMode);
    root->setProperty("autoCrossfade", autoCrossfade);
    if (rippleEdit) root->setProperty("rippleEdit", true);
    root->setProperty("showSectionsTrack", showSectionsTrack);
    if (showChordsTrack) root->setProperty("showChordsTrack", true);
    if (showTempoTrack) root->setProperty("showTempoTrack", true);
    if (showMarkersTrack) root->setProperty("showMarkersTrack", true);
    root->setProperty("nextUid", static_cast<juce::int64>(nextUid));
    root->setProperty("nextTakeGroupId", nextTakeGroupId);

    juce::Array<juce::var> secArr;
    for (const auto& s : sections)
    {
        auto* so = new juce::DynamicObject();
        so->setProperty("id", s.id);
        so->setProperty("name", s.name);
        so->setProperty("startBeat", s.startBeat);
        so->setProperty("lengthBeats", s.lengthBeats);
        so->setProperty("chordRoot", s.chordRoot);
        so->setProperty("chordType", s.chordType);
        so->setProperty("colour", s.colour.toString());
        so->setProperty("sceneSlot", s.sceneSlot);
        secArr.add(juce::var(so));
    }
    root->setProperty("sections", secArr);

    juce::Array<juce::var> trkArr;
    for (const auto& t : tracks)
    {
        auto* to = new juce::DynamicObject();
        to->setProperty("id", t.id);
        to->setProperty("nodeId", t.nodeId);
        to->setProperty("name", t.name);
        to->setProperty("colour", t.colour.toString());
        to->setProperty("kind", trackKindToString(t.kind));
        to->setProperty("recordArmed", t.recordArmed);
        to->setProperty("solo", t.solo);
        to->setProperty("mute", t.mute);
        to->setProperty("lockEdit", t.lockEdit);
        to->setProperty("expandedAutomation", t.expandedAutomation);
        to->setProperty("expandedTakes", t.expandedTakes);
        to->setProperty("volume", t.volume);
        to->setProperty("pan", t.pan);
        to->setProperty("laneHeightPx", t.laneHeightPx);
        to->setProperty("folderDepth", t.folderDepth);
        to->setProperty("parentGroupId", t.parentGroupId);
        to->setProperty("folderCollapsed", t.folderCollapsed);
        if (t.mixerNodeId.isNotEmpty())
            to->setProperty("mixerNodeId", t.mixerNodeId);
        if (t.mixerChannelIndex >= 0)
            to->setProperty("mixerChannelIndex", t.mixerChannelIndex);
        if (t.disconnectedFromMixer)
            to->setProperty("disconnectedFromMixer", true);

        juce::Array<juce::var> clipArr;
        for (const auto& c : t.clips)
        {
            auto* co = new juce::DynamicObject();
            co->setProperty("id", c.id);
            co->setProperty("name", c.name);
            co->setProperty("type", clipTypeToString(c.type));
            co->setProperty("startBeat", c.startBeat);
            co->setProperty("lengthBeats", c.lengthBeats);
            co->setProperty("offsetBeats", c.offsetBeats);
            co->setProperty("muted", c.muted);
            co->setProperty("looped", c.looped);
            co->setProperty("reverse", c.reverse);
            co->setProperty("loopCycleBeats", c.loopCycleBeats);
            co->setProperty("pitchSemitones", c.pitchSemitones);
            co->setProperty("fadeInBeats", c.fadeInBeats);
            co->setProperty("fadeOutBeats", c.fadeOutBeats);
            co->setProperty("fadeInShape", static_cast<int>(c.fadeInShape));
            co->setProperty("fadeOutShape", static_cast<int>(c.fadeOutShape));
            co->setProperty("gain", c.gain);
            co->setProperty("audioFilePath", c.audioFilePath);
            co->setProperty("patternVariant", c.patternVariant);
            if (c.sharedPatternId.isNotEmpty())
                co->setProperty("sharedPatternId", c.sharedPatternId);
            co->setProperty("takeGroupId", c.takeGroupId);
            co->setProperty("takeIndex", c.takeIndex);
            co->setProperty("isActiveCompTake", c.isActiveCompTake);
            co->setProperty("colour", c.colour.toString());

            juce::Array<juce::var> noteArr;
            for (const auto& mn : c.midiNotes)
            {
                auto* no = new juce::DynamicObject();
                no->setProperty("id", static_cast<juce::int64>(mn.id));
                no->setProperty("pitch", mn.pitch);
                no->setProperty("vel", mn.velocity);
                no->setProperty("start", mn.startBeat);
                no->setProperty("len", mn.lengthBeats);
                no->setProperty("ch", mn.channel);
                no->setProperty("muted", mn.muted);
                noteArr.add(juce::var(no));
            }
            co->setProperty("midiNotes", noteArr);
            clipArr.add(juce::var(co));
        }
        to->setProperty("clips", clipArr);

        juce::Array<juce::var> autoArr;
        for (const auto& al : t.automationLanes)
        {
            auto* ao = new juce::DynamicObject();
            ao->setProperty("id", al.id);
            ao->setProperty("paramKey", al.paramKey);
            ao->setProperty("label", al.label);
            if (al.targetNodeId.isNotEmpty())
                ao->setProperty("targetNodeId", al.targetNodeId);
            if (al.sourceLabel.isNotEmpty())
                ao->setProperty("sourceLabel", al.sourceLabel);
            ao->setProperty("colour", al.colour.toString());
            ao->setProperty("rangeMin", al.rangeMin);
            ao->setProperty("rangeMax", al.rangeMax);
            ao->setProperty("visible", al.visible);
            ao->setProperty("bypassed", al.bypassed);

            juce::Array<juce::var> ptArr;
            for (const auto& pt : al.points)
            {
                auto* po = new juce::DynamicObject();
                po->setProperty("b", pt.beatPos);
                po->setProperty("v", pt.value);
                if (std::abs(pt.tension) > 0.001f)
                    po->setProperty("t", pt.tension);
                if (pt.stepHold)
                    po->setProperty("h", true);
                ptArr.add(juce::var(po));
            }
            ao->setProperty("points", ptArr);
            autoArr.add(juce::var(ao));
        }
        to->setProperty("automationLanes", autoArr);

        trkArr.add(juce::var(to));
    }
    root->setProperty("tracks", trkArr);

    if (!savedGestures.empty())
    {
        juce::Array<juce::var> gestArr;
        for (const auto& sg : savedGestures)
        {
            auto* go = new juce::DynamicObject();
            go->setProperty("id", sg.id);
            go->setProperty("name", sg.name);
            go->setProperty("len", sg.lengthBeats);
            go->setProperty("colour", sg.colour.toString());
            juce::Array<juce::var> gp;
            for (const auto& pt : sg.points)
            {
                auto* po = new juce::DynamicObject();
                po->setProperty("b", pt.beatPos);
                po->setProperty("v", pt.value);
                if (std::abs(pt.tension) > 0.001f) po->setProperty("t", pt.tension);
                if (pt.stepHold) po->setProperty("h", true);
                gp.add(juce::var(po));
            }
            go->setProperty("points", gp);
            gestArr.add(juce::var(go));
        }
        root->setProperty("savedGestures", gestArr);
    }

    return juce::var(root);
}

void TimelineProject::fromVar(const juce::var& v)
{
    clearAndInitDefaults();
    auto* root = v.getDynamicObject();
    if (root == nullptr)
        return;

    version = root->hasProperty("version") ? static_cast<int>(root->getProperty("version")) : 1;
    ghostHandsEnabled = root->hasProperty("ghostHandsEnabled") ? static_cast<bool>(root->getProperty("ghostHandsEnabled")) : false;
    proMode = root->hasProperty("proMode") ? static_cast<bool>(root->getProperty("proMode")) : false;
    punchInOutEnabled = root->hasProperty("punchInOutEnabled") ? static_cast<bool>(root->getProperty("punchInOutEnabled")) : false;
    punchInBeat = root->hasProperty("punchInBeat") ? static_cast<double>(root->getProperty("punchInBeat")) : 0.0;
    punchOutBeat = root->hasProperty("punchOutBeat") ? static_cast<double>(root->getProperty("punchOutBeat")) : 16.0;
    showAllAutomation = root->hasProperty("showAllAutomation") ? static_cast<bool>(root->getProperty("showAllAutomation")) : false;
    snapBeats = root->hasProperty("snapBeats") ? static_cast<double>(root->getProperty("snapBeats")) : 0.0;
    snapEnabled = !root->hasProperty("snapEnabled") || static_cast<bool>(root->getProperty("snapEnabled"));
    snapMagnetic = static_cast<bool>(root->getProperty("snapMagnetic"));
    recMode = root->hasProperty("recMode") ? static_cast<int>(root->getProperty("recMode")) : 0;
    autoCrossfade = !root->hasProperty("autoCrossfade") || static_cast<bool>(root->getProperty("autoCrossfade"));
    rippleEdit = static_cast<bool>(root->getProperty("rippleEdit"));
    showSectionsTrack = !root->hasProperty("showSectionsTrack") || static_cast<bool>(root->getProperty("showSectionsTrack"));
    showChordsTrack = static_cast<bool>(root->getProperty("showChordsTrack"));
    showTempoTrack = static_cast<bool>(root->getProperty("showTempoTrack"));
    showMarkersTrack = static_cast<bool>(root->getProperty("showMarkersTrack"));
    nextUid = root->hasProperty("nextUid") ? static_cast<uint64_t>(static_cast<juce::int64>(root->getProperty("nextUid"))) : 1;
    nextTakeGroupId = root->hasProperty("nextTakeGroupId") ? static_cast<int>(root->getProperty("nextTakeGroupId")) : 1;

    if (auto* secArr = root->getProperty("sections").getArray())
    {
        if (!secArr->isEmpty())
            sections.clear();
        for (const auto& sv : *secArr)
        {
            if (auto* so = sv.getDynamicObject())
            {
                TimelineSection s;
                s.id = so->getProperty("id").toString();
                s.name = so->getProperty("name").toString();
                s.startBeat = static_cast<double>(so->getProperty("startBeat"));
                s.lengthBeats = std::max(1.0, static_cast<double>(so->getProperty("lengthBeats")));
                s.chordRoot = static_cast<int>(so->getProperty("chordRoot"));
                s.chordType = static_cast<int>(so->getProperty("chordType"));
                s.colour = juce::Colour::fromString(so->getProperty("colour").toString());
                s.sceneSlot = so->hasProperty("sceneSlot") ? static_cast<int>(so->getProperty("sceneSlot")) : -1;
                sections.push_back(std::move(s));
            }
        }
    }

    if (auto* trkArr = root->getProperty("tracks").getArray())
    {
        for (const auto& tv : *trkArr)
        {
            if (auto* to = tv.getDynamicObject())
            {
                TimelineTrack t;
                t.id = to->getProperty("id").toString();
                t.nodeId = to->getProperty("nodeId").toString();
                t.name = to->getProperty("name").toString();
                t.colour = juce::Colour::fromString(to->getProperty("colour").toString());
                t.kind = stringToTrackKind(to->getProperty("kind").toString());
                t.recordArmed = static_cast<bool>(to->getProperty("recordArmed"));
                t.solo = static_cast<bool>(to->getProperty("solo"));
                t.mute = static_cast<bool>(to->getProperty("mute"));
                t.lockEdit = static_cast<bool>(to->getProperty("lockEdit"));
                t.expandedAutomation = static_cast<bool>(to->getProperty("expandedAutomation"));
                t.expandedTakes = static_cast<bool>(to->getProperty("expandedTakes"));
                t.volume = to->hasProperty("volume") ? static_cast<float>(to->getProperty("volume")) : 1.0f;
                t.pan = to->hasProperty("pan") ? static_cast<float>(to->getProperty("pan")) : 0.0f;
                t.laneHeightPx = to->hasProperty("laneHeightPx") ? static_cast<float>(to->getProperty("laneHeightPx")) : 68.0f;
                t.folderDepth = static_cast<int>(to->getProperty("folderDepth"));
                t.parentGroupId = to->getProperty("parentGroupId").toString();
                t.folderCollapsed = static_cast<bool>(to->getProperty("folderCollapsed"));
                t.mixerNodeId = to->getProperty("mixerNodeId").toString();
                t.mixerChannelIndex = to->hasProperty("mixerChannelIndex") ? static_cast<int>(to->getProperty("mixerChannelIndex")) : -1;
                t.disconnectedFromMixer = static_cast<bool>(to->getProperty("disconnectedFromMixer"));

                if (auto* clipArr = to->getProperty("clips").getArray())
                {
                    for (const auto& cv : *clipArr)
                    {
                        if (auto* co = cv.getDynamicObject())
                        {
                            TimelineClip c;
                            c.id = co->getProperty("id").toString();
                            c.name = co->getProperty("name").toString();
                            c.type = stringToClipType(co->getProperty("type").toString());
                            c.startBeat = static_cast<double>(co->getProperty("startBeat"));
                            c.lengthBeats = std::max(0.25, static_cast<double>(co->getProperty("lengthBeats")));
                            c.offsetBeats = static_cast<double>(co->getProperty("offsetBeats"));
                            c.muted = static_cast<bool>(co->getProperty("muted"));
                            c.looped = static_cast<bool>(co->getProperty("looped"));
                            c.reverse = static_cast<bool>(co->getProperty("reverse"));
                            c.loopCycleBeats = co->hasProperty("loopCycleBeats") ? std::max(0.25, static_cast<double>(co->getProperty("loopCycleBeats"))) : c.lengthBeats;
                            c.pitchSemitones = co->hasProperty("pitchSemitones") ? juce::jlimit(-24.0f, 24.0f, static_cast<float>(co->getProperty("pitchSemitones"))) : 0.0f;
                            c.fadeInBeats = static_cast<double>(co->getProperty("fadeInBeats"));
                            c.fadeOutBeats = static_cast<double>(co->getProperty("fadeOutBeats"));
                            c.fadeInShape = co->hasProperty("fadeInShape")
                                ? static_cast<TimelineClip::FadeCurveType>(juce::jlimit(0, 4, static_cast<int>(co->getProperty("fadeInShape"))))
                                : TimelineClip::FadeCurveType::ConstantPower;
                            c.fadeOutShape = co->hasProperty("fadeOutShape")
                                ? static_cast<TimelineClip::FadeCurveType>(juce::jlimit(0, 4, static_cast<int>(co->getProperty("fadeOutShape"))))
                                : TimelineClip::FadeCurveType::ConstantPower;
                            c.gain = co->hasProperty("gain") ? static_cast<float>(co->getProperty("gain")) : 1.0f;
                            c.audioFilePath = co->getProperty("audioFilePath").toString();
                            c.patternVariant = static_cast<int>(co->getProperty("patternVariant"));
                            c.sharedPatternId = co->getProperty("sharedPatternId").toString();
                            c.takeGroupId = static_cast<int>(co->getProperty("takeGroupId"));
                            c.takeIndex = static_cast<int>(co->getProperty("takeIndex"));
                            c.isActiveCompTake = !co->hasProperty("isActiveCompTake") || static_cast<bool>(co->getProperty("isActiveCompTake"));
                            c.colour = juce::Colour::fromString(co->getProperty("colour").toString());

                            if (auto* noteArr = co->getProperty("midiNotes").getArray())
                            {
                                for (const auto& nv : *noteArr)
                                {
                                    if (auto* no = nv.getDynamicObject())
                                    {
                                        TimelineMidiNote mn;
                                        mn.id = no->hasProperty("id") ? static_cast<uint64_t>(static_cast<juce::int64>(no->getProperty("id"))) : allocateUid();
                                        mn.pitch = static_cast<int>(no->getProperty("pitch"));
                                        mn.velocity = static_cast<float>(no->getProperty("vel"));
                                        mn.startBeat = static_cast<double>(no->getProperty("start"));
                                        mn.lengthBeats = std::max(0.03125, static_cast<double>(no->getProperty("len")));
                                        mn.channel = no->hasProperty("ch") ? static_cast<int>(no->getProperty("ch")) : 1;
                                        mn.muted = static_cast<bool>(no->getProperty("muted"));
                                        c.midiNotes.push_back(mn);
                                    }
                                }
                            }
                            t.clips.push_back(std::move(c));
                        }
                    }
                }

                if (auto* autoArr = to->getProperty("automationLanes").getArray())
                {
                    for (const auto& av : *autoArr)
                    {
                        if (auto* ao = av.getDynamicObject())
                        {
                            AutomationSubLane al;
                            al.id = ao->getProperty("id").toString();
                            al.paramKey = ao->getProperty("paramKey").toString();
                            al.label = ao->getProperty("label").toString();
                            al.targetNodeId = ao->getProperty("targetNodeId").toString();
                            al.sourceLabel = ao->getProperty("sourceLabel").toString();
                            al.colour = juce::Colour::fromString(ao->getProperty("colour").toString());
                            al.rangeMin = ao->hasProperty("rangeMin") ? static_cast<float>(ao->getProperty("rangeMin")) : 0.0f;
                            al.rangeMax = ao->hasProperty("rangeMax") ? static_cast<float>(ao->getProperty("rangeMax")) : 1.0f;
                            al.visible = static_cast<bool>(ao->getProperty("visible"));
                            al.bypassed = static_cast<bool>(ao->getProperty("bypassed"));

                            if (auto* ptArr = ao->getProperty("points").getArray())
                            {
                                for (const auto& pv : *ptArr)
                                {
                                    if (auto* po = pv.getDynamicObject())
                                    {
                                        TimelineAutomationPoint pt;
                                        pt.beatPos = static_cast<double>(po->getProperty("b"));
                                        pt.value = static_cast<float>(po->getProperty("v"));
                                        pt.tension = po->hasProperty("t") ? static_cast<float>(po->getProperty("t")) : 0.0f;
                                        pt.stepHold = static_cast<bool>(po->getProperty("h"));
                                        al.points.push_back(pt);
                                    }
                                }
                            }
                            t.automationLanes.push_back(std::move(al));
                        }
                    }
                }

                tracks.push_back(std::move(t));
            }
        }
    }

    if (auto* gestArr = root->getProperty("savedGestures").getArray())
    {
        for (const auto& gv : *gestArr)
        {
            if (auto* go = gv.getDynamicObject())
            {
                SavedGestureClip sg;
                sg.id = go->getProperty("id").toString();
                sg.name = go->getProperty("name").toString();
                sg.lengthBeats = std::max(0.5, static_cast<double>(go->getProperty("len")));
                sg.colour = go->hasProperty("colour") ? juce::Colour::fromString(go->getProperty("colour").toString()) : juce::Colour(0xFF00ACC1);
                if (auto* gp = go->getProperty("points").getArray())
                {
                    for (const auto& pv : *gp)
                    {
                        if (auto* po = pv.getDynamicObject())
                        {
                            TimelineAutomationPoint pt;
                            pt.beatPos = static_cast<double>(po->getProperty("b"));
                            pt.value = static_cast<float>(po->getProperty("v"));
                            pt.tension = po->hasProperty("t") ? static_cast<float>(po->getProperty("t")) : 0.0f;
                            pt.stepHold = static_cast<bool>(po->getProperty("h"));
                            sg.points.push_back(pt);
                        }
                    }
                }
                savedGestures.push_back(std::move(sg));
            }
        }
    }
}

void TimelineProject::importLegacySongMapAndAutomation(const juce::var& songMapVar, const juce::var& automationVar)
{
    if (auto* smObj = songMapVar.getDynamicObject())
    {
        if (auto* secArr = smObj->getProperty("sections").getArray())
        {
            sections.clear();
            double cursor = 0.0;
            for (const auto& sv : *secArr)
            {
                if (auto* so = sv.getDynamicObject())
                {
                    TimelineSection s;
                    s.id = so->getProperty("id").toString();
                    s.name = so->getProperty("name").toString();
                    const int bars = std::max(1, static_cast<int>(so->getProperty("bars")));
                    s.startBeat = cursor;
                    s.lengthBeats = static_cast<double>(bars) * 4.0;
                    cursor += s.lengthBeats;
                    s.colour = juce::Colour::fromString(so->getProperty("colour").toString());
                    s.sceneSlot = so->hasProperty("sceneSlot") ? static_cast<int>(so->getProperty("sceneSlot")) : -1;
                    sections.push_back(std::move(s));
                }
            }
        }
    }

    if (auto* autoObj = automationVar.getDynamicObject())
    {
        if (auto* laneArr = autoObj->getProperty("lanes").getArray())
        {
            for (const auto& lv : *laneArr)
            {
                if (auto* lo = lv.getDynamicObject())
                {
                    const juce::String nodeId = lo->getProperty("nodeId").toString();
                    const juce::String pKey = lo->getProperty("paramKey").toString();
                    const juce::String lbl = lo->getProperty("label").toString();
                    const juce::Colour col = juce::Colour::fromString(lo->getProperty("colour").toString());
                    const bool bypassed = static_cast<bool>(lo->getProperty("bypassed"));
                    auto& trk = ensureTrackForNode(nodeId, nodeId, col, TimelineTrack::Kind::MidiInstrument);
                    auto& lane = trk.getOrCreateAutomationLane(pKey, lbl, col);
                    lane.bypassed = bypassed;
                    lane.points.clear();
                    if (auto* ptArr = lo->getProperty("points").getArray())
                    {
                        for (const auto& pv : *ptArr)
                        {
                            if (auto* po = pv.getDynamicObject())
                            {
                                TimelineAutomationPoint pt;
                                pt.beatPos = static_cast<double>(po->getProperty("beatPos"));
                                pt.value = static_cast<float>(po->getProperty("value"));
                                lane.points.push_back(pt);
                            }
                        }
                    }
                }
            }
        }
    }
    bumpRevision();
}

} // namespace mimo::data
