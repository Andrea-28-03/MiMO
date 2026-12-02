#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <vector>
#include <unordered_map>

namespace mimo::data
{

struct ChordStep
{
    int barOffset = 0; // 0-based bar inside section
    int root = 0;      // 0=C .. 11=B
    int type = 0;      // 0:Maj, 1:Min, 2:7, 3:Maj7, 4:Min7, 5:Sus4, 6:Dim, 7:Aug
};

struct TrackSectionState
{
    bool active = true;
    int patternVariant = 0; // 0..3 => A..D
};

struct SongSection
{
    juce::String id;
    juce::String name = "Sezione";
    int bars = 4;
    juce::Colour colour { 0xFFD99B26 };
    int sceneSlot = -1; // -1 = mantieni scena, 0..4 = Scena S1..S5
    std::vector<ChordStep> chords;
    std::unordered_map<juce::String, TrackSectionState> trackStates;
};

/**
 * SongMapManager (Fase V4.9.1)
 * Gestisce la Mappa della Canzone con sezioni illimitate, progressioni armoniche multi-battuta,
 * matrice di presenza tracce e varianti pattern A-D con cambio quantizzato al beat 1.
 */
class SongMapManager
{
public:
    std::vector<SongSection> sections;
    bool enabled = false;
    bool loopSong = true;
    int currentSectionIdx = 0;
    int currentBarInSection = 0;
    int queuedSectionIdx = -1;
    int selectedSectionIdx = 0;
    int lastProcessedGlobalBar = -1;

    SongMapManager();

    void initDefaultSections();
    void addSection(const juce::String& customName = {});
    void duplicateSection(int idx);
    void removeSection(int idx);
    void moveSection(int idx, int delta);
    void generateChordProgression(int sectionIdx, int styleIdx);
    void queueSection(int idx);
    void jumpImmediately(int idx);

    int getTotalBars() const noexcept;
    ChordStep getChordForBar(int secIdx, int barInSec) const noexcept;
    void setChordForBar(int secIdx, int barOffset, int root, int type);

    TrackSectionState getTrackState(int secIdx, const juce::String& nodeId) const;
    void setTrackActive(int secIdx, const juce::String& nodeId, bool active);
    void setTrackVariant(int secIdx, const juce::String& nodeId, int variant);

    // Avanza di 1 battuta quando Song Map è attiva e restituisce true se sezione/battuta è avanzata
    bool advanceOneBar(bool& outSectionChanged);

    juce::var toVar() const;
    void fromVar(const juce::var& v);

    static juce::String formatChordName(int root, int type);
    static const char* getStyleName(int styleIdx) noexcept;
};

} // namespace mimo::data
