#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "TimelineModel.h"

namespace mimo
{
class MainComponent;
}

namespace mimo::data
{

/**
 * SongExporter (Fase V4.11.2)
 * Esportazione Timeline in WAV 24-bit, Stems Multitraccia e MIDI Standard (.mid):
 * - Intera Timeline (Master WAV, Stems per canale SongMixer, MIDI completo)
 * - Esportazione granulare di singola traccia o singola clip da click destro in TIMELINE
 */
class SongExporter
{
public:
    static bool writeWav24Bit(const juce::File& file,
                              const juce::AudioBuffer<float>& buf,
                              double sampleRate,
                              bool normalizeToMinus03Db,
                              juce::String& outErr);

    static bool exportMidiFile(const TimelineProject& proj,
                               double bpm,
                               int timeSigNum,
                               int timeSigDen,
                               const juce::File& file,
                               const juce::String& onlyTrackId,
                               const juce::String& onlyClipId,
                               juce::String& outErr);

    static void promptExportMasterWav(mimo::MainComponent& comp);
    static void promptExportStemsWav(mimo::MainComponent& comp);
    static void promptExportMidi(mimo::MainComponent& comp);

    static void promptExportTrackWav(mimo::MainComponent& comp, int trackIdx);
    static void promptExportTrackMidi(mimo::MainComponent& comp, int trackIdx);

    static void promptExportClipWav(mimo::MainComponent& comp, int trackIdx, int clipIdx);
    static void promptExportClipMidi(mimo::MainComponent& comp, int trackIdx, int clipIdx);

private:
    static juce::File getDefaultExportDirectory(const mimo::MainComponent& comp);
};

} // namespace mimo::data
