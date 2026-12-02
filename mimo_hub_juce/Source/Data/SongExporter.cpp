#include "SongExporter.h"
#include "SongProjectManager.h"
#include "../GUI/MainComponent.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <cmath>
#include <memory>

namespace mimo::data
{

namespace
{
std::unique_ptr<juce::FileChooser>& activeExportChooser()
{
    static std::unique_ptr<juce::FileChooser> fc;
    return fc;
}

juce::String sanitizeFileName(const juce::String& raw)
{
    juce::String s = juce::File::createLegalFileName(raw.trim());
    if (s.isEmpty())
        s = "MiMO_Export";
    return s;
}

double computeTimelineEndBeat(const TimelineProject& proj, const juce::String& onlyTrackId)
{
    double maxBeat = 0.0;
    for (const auto& t : proj.tracks)
    {
        if (onlyTrackId.isNotEmpty() && t.id != onlyTrackId)
            continue;
        for (const auto& c : t.clips)
        {
            if (!c.muted)
                maxBeat = std::max(maxBeat, c.startBeat + c.lengthBeats);
        }
    }
    return maxBeat;
}

bool trackHasMidi(const TimelineTrack& t)
{
    for (const auto& c : t.clips)
        if (!c.muted && (c.type == TimelineClip::Type::Midi || c.type == TimelineClip::Type::Pattern) && !c.midiNotes.empty())
            return true;
    return false;
}
} // namespace

juce::File SongExporter::getDefaultExportDirectory(const mimo::MainComponent& comp)
{
    if (comp.currentProjectFile.existsAsFile())
        return comp.currentProjectFile.getParentDirectory();
    return SongProjectManager::getDefaultSongsDirectory();
}

bool SongExporter::writeWav24Bit(const juce::File& file,
                                 const juce::AudioBuffer<float>& buf,
                                 double sampleRate,
                                 bool normalizeToMinus03Db,
                                 juce::String& outErr)
{
    if (buf.getNumSamples() <= 0 || buf.getNumChannels() <= 0)
    {
        outErr = "Buffer audio vuoto";
        return false;
    }

    juce::AudioBuffer<float> workBuf;
    workBuf.makeCopyOf(buf);

    if (normalizeToMinus03Db)
    {
        float maxPeak = 0.0f;
        for (int ch = 0; ch < workBuf.getNumChannels(); ++ch)
            maxPeak = std::max(maxPeak, workBuf.getMagnitude(ch, 0, workBuf.getNumSamples()));
        if (maxPeak > 0.0001f)
        {
            const float target = 0.966f; // -0.3 dBFS
            workBuf.applyGain(target / maxPeak);
        }
    }

    if (file.existsAsFile())
        file.deleteFile();

    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
    if (stream == nullptr || !stream->openedOk())
    {
        outErr = "Impossibile aprire il file WAV in scrittura";
        return false;
    }

    std::unique_ptr<juce::AudioFormatWriter> writer(
        wavFormat.createWriterFor(stream.get(), sampleRate > 0.0 ? sampleRate : 48000.0,
                                  static_cast<unsigned int>(workBuf.getNumChannels()), 24, {}, 0));
    if (writer == nullptr)
    {
        outErr = "Codec WAV non disponibile";
        return false;
    }
    stream.release(); // writer now owns stream

    if (!writer->writeFromAudioSampleBuffer(workBuf, 0, workBuf.getNumSamples()))
    {
        outErr = "Errore scrittura campioni WAV";
        return false;
    }
    writer->flush();
    return true;
}

bool SongExporter::exportMidiFile(const TimelineProject& proj,
                                  double bpm,
                                  int timeSigNum,
                                  int timeSigDen,
                                  const juce::File& file,
                                  const juce::String& onlyTrackId,
                                  const juce::String& onlyClipId,
                                  juce::String& outErr)
{
    constexpr short kPpq = 480;
    juce::MidiFile midiFile;
    midiFile.setTicksPerQuarterNote(kPpq);

    // Track 0: Tempo & Time Signature Meta Track
    juce::MidiMessageSequence metaSeq;
    const int microsPerQuarter = static_cast<int>(std::round(60000000.0 / std::max(30.0, bpm)));
    metaSeq.addEvent(juce::MidiMessage::tempoMetaEvent(microsPerQuarter), 0.0);
    metaSeq.addEvent(juce::MidiMessage::timeSignatureMetaEvent(std::max(1, timeSigNum), std::max(1, timeSigDen)), 0.0);
    midiFile.addTrack(metaSeq);

    int exportedNotes = 0;
    for (const auto& t : proj.tracks)
    {
        if (onlyTrackId.isNotEmpty() && t.id != onlyTrackId)
            continue;
        if (t.mute && onlyTrackId.isEmpty())
            continue;

        juce::MidiMessageSequence seq;
        seq.addEvent(juce::MidiMessage::textMetaEvent(0x03, t.name.isNotEmpty() ? t.name : "MiMO Track"), 0.0);

        for (const auto& c : t.clips)
        {
            if (onlyClipId.isNotEmpty() && c.id != onlyClipId)
                continue;
            if (c.muted)
                continue;
            if (c.type != TimelineClip::Type::Midi && c.type != TimelineClip::Type::Pattern)
                continue;

            const double cycleLen = (c.looped && c.loopCycleBeats >= 0.25) ? c.loopCycleBeats : c.lengthBeats;
            const int maxCycles = c.looped ? juce::jlimit(1, 256, static_cast<int>(std::ceil(c.lengthBeats / cycleLen))) : 1;

            for (int cyc = 0; cyc < maxCycles; ++cyc)
            {
                const double cycBase = c.startBeat + static_cast<double>(cyc) * cycleLen;
                if (cycBase >= c.startBeat + c.lengthBeats)
                    break;
                for (const auto& mn : c.midiNotes)
                {
                    if (mn.muted) continue;
                    if (c.looped && mn.startBeat >= cycleLen) continue;
                    const double relStart = mn.startBeat - c.offsetBeats;
                    const double len = std::max(0.03125, mn.lengthBeats);
                    if (relStart + len <= 0.0) continue;
                    const double absOn = cycBase + std::max(0.0, relStart);
                    const double absOff = std::min(c.startBeat + c.lengthBeats, std::min(cycBase + cycleLen, cycBase + relStart + len));
                    if (absOn >= absOff) continue;

                    const int ch = juce::jlimit(1, 16, mn.channel);
                    const int vel = juce::jlimit(1, 127, juce::roundToInt(mn.velocity * 127.0f));
                    seq.addEvent(juce::MidiMessage::noteOn(ch, juce::jlimit(0, 127, mn.pitch), static_cast<juce::uint8>(vel)),
                                 absOn * static_cast<double>(kPpq));
                    seq.addEvent(juce::MidiMessage::noteOff(ch, juce::jlimit(0, 127, mn.pitch)),
                                 absOff * static_cast<double>(kPpq));
                    ++exportedNotes;
                }
            }
        }
        seq.updateMatchedPairs();
        if (seq.getNumEvents() > 1)
            midiFile.addTrack(seq);
    }

    if (exportedNotes == 0)
    {
        outErr = "Nessuna nota MIDI presente nella selezione";
        return false;
    }

    if (file.existsAsFile())
        file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
    if (stream == nullptr || !stream->openedOk())
    {
        outErr = "Impossibile scrivere il file .mid";
        return false;
    }
    if (!midiFile.writeTo(*stream, 1))
    {
        outErr = "Errore salvataggio MIDI File";
        return false;
    }
    stream->flush();
    return true;
}

void SongExporter::promptExportMasterWav(mimo::MainComponent& comp)
{
    const double endBeat = computeTimelineEndBeat(comp.timeline, {});
    if (endBeat <= 0.01)
    {
        comp.showProjectToast("Timeline vuota: aggiungi o registra almeno una clip prima di esportare");
        return;
    }

    const juce::File suggested = getDefaultExportDirectory(comp).getChildFile(sanitizeFileName(comp.currentProjectName) + "_Master.wav");
    activeExportChooser() = std::make_unique<juce::FileChooser>("Esporta Master WAV (24-bit) dalla Timeline", suggested, "*.wav");
    activeExportChooser()->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                         | juce::FileBrowserComponent::warnAboutOverwriting,
                                       [&comp, endBeat](const juce::FileChooser& fc)
    {
        const auto outFile = fc.getResult();
        activeExportChooser().reset();
        if (outFile == juce::File()) return;

        juce::AudioBuffer<float> buf;
        const double sr = std::max(8000.0, comp.audioEngine.getCurrentSampleRate());
        if (!comp.audioEngine.renderOfflineTimelineToBuffer(comp.timeline, buf, sr, 0.0, endBeat, 2.0, {}))
        {
            comp.showProjectToast("Errore durante il bounce audio");
            return;
        }
        juce::String err;
        if (writeWav24Bit(outFile, buf, sr, true, err))
            comp.showProjectToast("Esportato WAV Master: " + outFile.getFileName());
        else
            comp.showProjectToast("Errore export WAV: " + err);
    });
}

void SongExporter::promptExportStemsWav(mimo::MainComponent& comp)
{
    std::vector<mimo::data::TimelineTrack> exportable;
    for (const auto& t : comp.timeline.tracks)
    {
        if (t.mute) continue;
        bool hasClip = false;
        for (const auto& c : t.clips)
            if (!c.muted) { hasClip = true; break; }
        if (hasClip)
            exportable.push_back(t);
    }
    if (exportable.empty())
    {
        comp.showProjectToast("Nessuna traccia attiva con clip da esportare in Stems");
        return;
    }

    const juce::File defDir = getDefaultExportDirectory(comp);
    activeExportChooser() = std::make_unique<juce::FileChooser>("Scegli cartella per esportare gli Stems WAV", defDir);
    activeExportChooser()->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                       [&comp, exportable](const juce::FileChooser& fc)
    {
        const auto dir = fc.getResult();
        activeExportChooser().reset();
        if (!dir.isDirectory()) return;

        const double endBeat = computeTimelineEndBeat(comp.timeline, {});
        const double sr = std::max(8000.0, comp.audioEngine.getCurrentSampleRate());
        const juce::String base = sanitizeFileName(comp.currentProjectName);
        int okCount = 0;

        for (size_t i = 0; i < exportable.size(); ++i)
        {
            const auto& trk = exportable[i];
            juce::AudioBuffer<float> buf;
            if (!comp.audioEngine.renderOfflineTimelineToBuffer(comp.timeline, buf, sr, 0.0, endBeat, 2.0, trk.id))
                continue;
            const juce::String num = juce::String(static_cast<int>(i + 1)).paddedLeft('0', 2);
            const juce::File f = dir.getChildFile(base + "_" + num + "_" + sanitizeFileName(trk.name) + ".wav");
            juce::String err;
            if (writeWav24Bit(f, buf, sr, false, err))
                ++okCount;
        }
        comp.showProjectToast("Esportati " + juce::String(okCount) + " Stems WAV in " + dir.getFileName());
    });
}

void SongExporter::promptExportMidi(mimo::MainComponent& comp)
{
    bool anyMidi = false;
    for (const auto& t : comp.timeline.tracks)
        if (!t.mute && trackHasMidi(t)) { anyMidi = true; break; }
    if (!anyMidi)
    {
        comp.showProjectToast("Nessuna clip MIDI nella Timeline");
        return;
    }

    const juce::File suggested = getDefaultExportDirectory(comp).getChildFile(sanitizeFileName(comp.currentProjectName) + ".mid");
    activeExportChooser() = std::make_unique<juce::FileChooser>("Esporta Canzone MIDI (.mid)", suggested, "*.mid");
    activeExportChooser()->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                         | juce::FileBrowserComponent::warnAboutOverwriting,
                                       [&comp](const juce::FileChooser& fc)
    {
        const auto outFile = fc.getResult();
        activeExportChooser().reset();
        if (outFile == juce::File()) return;
        const auto& tr = comp.audioEngine.getGlobalTransport();
        juce::String err;
        if (exportMidiFile(comp.timeline, tr.getBpm(), tr.getTimeSigNum(), tr.getTimeSigDen(), outFile, {}, {}, err))
            comp.showProjectToast("Esportato MIDI: " + outFile.getFileName());
        else
            comp.showProjectToast("Errore export MIDI: " + err);
    });
}

void SongExporter::promptExportTrackWav(mimo::MainComponent& comp, int trackIdx)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return;
    const auto trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    const double endBeat = computeTimelineEndBeat(comp.timeline, trk.id);
    if (endBeat <= 0.01)
    {
        comp.showProjectToast("La traccia '" + trk.name + "' non ha clip");
        return;
    }

    const juce::File suggested = getDefaultExportDirectory(comp).getChildFile(
        sanitizeFileName(comp.currentProjectName) + "_" + sanitizeFileName(trk.name) + ".wav");
    activeExportChooser() = std::make_unique<juce::FileChooser>("Esporta WAV solo traccia: " + trk.name, suggested, "*.wav");
    activeExportChooser()->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                         | juce::FileBrowserComponent::warnAboutOverwriting,
                                       [&comp, trk, endBeat](const juce::FileChooser& fc)
    {
        const auto outFile = fc.getResult();
        activeExportChooser().reset();
        if (outFile == juce::File()) return;
        juce::AudioBuffer<float> buf;
        const double sr = std::max(8000.0, comp.audioEngine.getCurrentSampleRate());
        if (!comp.audioEngine.renderOfflineTimelineToBuffer(comp.timeline, buf, sr, 0.0, endBeat, 2.0, trk.id))
        {
            comp.showProjectToast("Errore bounce traccia");
            return;
        }
        juce::String err;
        if (writeWav24Bit(outFile, buf, sr, false, err))
            comp.showProjectToast("Esportata traccia WAV: " + outFile.getFileName());
        else
            comp.showProjectToast("Errore export traccia: " + err);
    });
}

void SongExporter::promptExportTrackMidi(mimo::MainComponent& comp, int trackIdx)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return;
    const auto trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    if (!trackHasMidi(trk))
    {
        comp.showProjectToast("La traccia '" + trk.name + "' non contiene note MIDI");
        return;
    }

    const juce::File suggested = getDefaultExportDirectory(comp).getChildFile(
        sanitizeFileName(comp.currentProjectName) + "_" + sanitizeFileName(trk.name) + ".mid");
    activeExportChooser() = std::make_unique<juce::FileChooser>("Esporta MIDI solo traccia: " + trk.name, suggested, "*.mid");
    activeExportChooser()->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                         | juce::FileBrowserComponent::warnAboutOverwriting,
                                       [&comp, trk](const juce::FileChooser& fc)
    {
        const auto outFile = fc.getResult();
        activeExportChooser().reset();
        if (outFile == juce::File()) return;
        const auto& tr = comp.audioEngine.getGlobalTransport();
        juce::String err;
        if (exportMidiFile(comp.timeline, tr.getBpm(), tr.getTimeSigNum(), tr.getTimeSigDen(), outFile, trk.id, {}, err))
            comp.showProjectToast("Esportato MIDI traccia: " + outFile.getFileName());
        else
            comp.showProjectToast("Errore export MIDI: " + err);
    });
}

void SongExporter::promptExportClipWav(mimo::MainComponent& comp, int trackIdx, int clipIdx)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return;
    const auto& trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    if (clipIdx < 0 || clipIdx >= static_cast<int>(trk.clips.size()))
        return;
    const auto clip = trk.clips[static_cast<size_t>(clipIdx)];

    TimelineProject oneClipProj = comp.timeline;
    oneClipProj.tracks.clear();
    TimelineTrack singleTrk = trk;
    singleTrk.mute = false;
    singleTrk.solo = false;
    singleTrk.clips.clear();
    TimelineClip cCopy = clip;
    cCopy.muted = false;
    singleTrk.clips.push_back(cCopy);
    oneClipProj.tracks.push_back(singleTrk);

    const juce::File suggested = getDefaultExportDirectory(comp).getChildFile(sanitizeFileName(clip.name) + ".wav");
    activeExportChooser() = std::make_unique<juce::FileChooser>("Esporta WAV solo clip: " + clip.name, suggested, "*.wav");
    activeExportChooser()->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                         | juce::FileBrowserComponent::warnAboutOverwriting,
                                       [&comp, oneClipProj, trkId = singleTrk.id, clip](const juce::FileChooser& fc)
    {
        const auto outFile = fc.getResult();
        activeExportChooser().reset();
        if (outFile == juce::File()) return;
        juce::AudioBuffer<float> buf;
        const double sr = std::max(8000.0, comp.audioEngine.getCurrentSampleRate());
        const double sBeat = std::max(0.0, clip.startBeat);
        const double eBeat = sBeat + std::max(0.25, clip.lengthBeats);
        if (!comp.audioEngine.renderOfflineTimelineToBuffer(oneClipProj, buf, sr, sBeat, eBeat, 1.5, trkId))
        {
            comp.showProjectToast("Errore bounce clip");
            return;
        }
        juce::String err;
        if (writeWav24Bit(outFile, buf, sr, false, err))
            comp.showProjectToast("Esportata clip WAV: " + outFile.getFileName());
        else
            comp.showProjectToast("Errore export clip: " + err);
    });
}

void SongExporter::promptExportClipMidi(mimo::MainComponent& comp, int trackIdx, int clipIdx)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return;
    const auto& trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    if (clipIdx < 0 || clipIdx >= static_cast<int>(trk.clips.size()))
        return;
    const auto clip = trk.clips[static_cast<size_t>(clipIdx)];
    if ((clip.type != TimelineClip::Type::Midi && clip.type != TimelineClip::Type::Pattern) || clip.midiNotes.empty())
    {
        comp.showProjectToast("La clip selezionata non contiene note MIDI");
        return;
    }

    const juce::File suggested = getDefaultExportDirectory(comp).getChildFile(sanitizeFileName(clip.name) + ".mid");
    activeExportChooser() = std::make_unique<juce::FileChooser>("Esporta MIDI solo clip: " + clip.name, suggested, "*.mid");
    activeExportChooser()->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                         | juce::FileBrowserComponent::warnAboutOverwriting,
                                       [&comp, trkId = trk.id, clipId = clip.id](const juce::FileChooser& fc)
    {
        const auto outFile = fc.getResult();
        activeExportChooser().reset();
        if (outFile == juce::File()) return;
        const auto& tr = comp.audioEngine.getGlobalTransport();
        juce::String err;
        if (exportMidiFile(comp.timeline, tr.getBpm(), tr.getTimeSigNum(), tr.getTimeSigDen(), outFile, trkId, clipId, err))
            comp.showProjectToast("Esportato MIDI clip: " + outFile.getFileName());
        else
            comp.showProjectToast("Errore export MIDI: " + err);
    });
}

} // namespace mimo::data
