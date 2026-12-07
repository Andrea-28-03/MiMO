#pragma once

#include <array>
#include <deque>
#include <string>
#include <cstdint>
#include <algorithm>

namespace mimo::dsp::styles
{

struct ChordStepDef
{
    int semitoneOffset = 0; // offset from root (0..11)
    int chordType = 0;      // 0:Maj, 1:Min, 2:7, 3:Maj7, 4:Min7, 5:Sus4, 6:Dim, 7:Aug
};

struct StyleDrumLayerDef
{
    uint16_t kickMask = 0;
    uint16_t snareMask = 0;
    uint16_t clapMask = 0;
    uint16_t hatMask = 0;
    uint16_t hatRollMask = 0; // 1 = 2x/3x ratchet
    uint16_t percMask = 0;
};

// ============================================================================
// Context Bus Snapshot trasmissibile via sync:style (100% POD / real-time safe)
// ============================================================================
struct StyleContextSnapshot
{
    int styleIdx = 0;
    int keyRoot = 0;        // 0..11 (C..B)
    int scaleIdx = 1;       // 0..7 (MusicTheoryEngine::getScaleDef)
    int chordRoot = 0;      // 0..11
    int chordType = 4;      // 0..7
    int nextChordRoot = 8;  // 0..11
    int nextChordType = 3;  // 0..7
    int barInPhrase = 0;    // 0..phraseBars-1
    int phraseBars = 4;     // 4, 8, 16
    int sectionType = 1;    // 0:Intro, 1:Verse, 2:PreChorus, 3:Chorus, 4:Bridge, 5:Solo, 6:Break, 7:Outro
    int timeSigNum = 4;     // 3, 4, 6
    float bpm = 122.0f;
    float swing = 0.08f;    // 0.0..0.45
    float energy = 0.55f;   // 0.0..1.0
    float variation = 0.40f;// 0.0..1.0
    uint32_t seed = 1;
    uint32_t revision = 1;
};

// ============================================================================
// Descrittore Estensibile di Stile ("DNA" di partenza, mai hardcoded sui player!)
// Tutti i parametri restano liberamente combinabili dall'utente o estendibili
// ============================================================================
struct StyleDescriptor
{
    std::string name;
    float defaultBpm = 120.0f;
    float defaultSwing = 0.0f;
    int defaultSteps = 16;
    int defaultScaleIdx = 0;
    int defaultPhraseBars = 4;
    bool defaultTurnaround = true;

    std::array<std::array<ChordStepDef, 4>, 2> progressions {}; // [0]=Main, [1]=Chorus/Alt
    std::array<StyleDrumLayerDef, 4> drumLevels {};             // 0=Minimal, 1=Groove, 2=Full, 3=Peak

    // Drummer defaults
    int defaultFillMode = 1;     // 0=Off, 1=Bar4, 2=Bar8, 3=AutoSection
    int defaultPercPulses = 5;   // Euclidean perc hits over 16 steps

    // Bassist defaults
    int defaultBassStyle = 0;    // 0..6
    float defaultKickLock = 0.70f;
    int defaultBassApproach = 1; // 0..3

    // Piano defaults
    int defaultPianoComping = 1; // 0..6
    int defaultPianoVoicing = 1; // 0..5
    float defaultPianoStrum = 0.25f;

    // Guitarist defaults
    int defaultGuitarTech = 0;   // 0..5
    int defaultGuitarVoicing = 0;// 0..4
    float defaultGuitarStrum = 0.45f;
    float defaultGuitarPalmMute = 0.15f;

    // Melodist defaults
    int defaultMelodyContour = 0;// 0..4
    float defaultMelodyDensity = 0.48f;
    float defaultMelodySpace = 0.35f;
    float defaultMelodyTension = 0.28f;
};

static constexpr int kBuiltInStyles = 10;

class StyleRegistry
{
public:
    static StyleRegistry& instance()
    {
        static StyleRegistry reg;
        return reg;
    }

    int getCount() const noexcept { return static_cast<int>(styles.size()); }

    const StyleDescriptor& get(int idx) const noexcept
    {
        if (styles.empty())
            return fallback();
        const int safe = (idx < 0) ? 0 : (idx >= static_cast<int>(styles.size()) ? static_cast<int>(styles.size()) - 1 : idx);
        return styles[static_cast<size_t>(safe)];
    }

    int addOrUpdateCustomStyle(StyleDescriptor desc)
    {
        for (size_t i = static_cast<size_t>(kBuiltInStyles); i < styles.size(); ++i)
        {
            if (styles[i].name == desc.name)
            {
                styles[i] = std::move(desc);
                return static_cast<int>(i);
            }
        }
        styles.push_back(std::move(desc));
        return static_cast<int>(styles.size()) - 1;
    }

private:
    static const StyleDescriptor& fallback() noexcept
    {
        static const StyleDescriptor empty { "Custom" };
        return empty;
    }

    StyleRegistry()
    {

        // 0: House (4/4 offbeat stab, root-octave bass, i-VI-III-VII)
        styles.push_back({
            "House", 124.0f, 0.08f, 16, 3 /*Dorian*/, 4, true,
            {{ {{ { 0, 4 }, { 8, 3 }, { 3, 3 }, { 10, 0 } }},
               {{ { 2, 4 }, { 4, 4 }, { 5, 3 }, { 7, 2 } }} }},
            {{
                { 0x1111, 0x0000, 0x0000, 0x4444, 0x0000, 0x0000 },
                { 0x1111, 0x1010, 0x1010, 0x5555, 0x0000, 0x2080 },
                { 0x5111, 0x1090, 0x1010, 0xFFFF, 0x0000, 0x2482 },
                { 0x5911, 0x5292, 0x1010, 0xFFFF, 0x8080, 0xA492 }
            }},
            1, 5,   // Drummer: Bar4 fill, E(5,16) perc
            2, 0.65f, 1, // Bass: Octave Bounce, 65% kick lock, diatonic approach
            2, 2, 0.15f, // Piano: House Stab, 9th, crisp
            1, 3, 0.25f, 0.35f, // Guitar: Funk Skank, FunkHigh, light mute
            3, 0.42f, 0.45f, 0.30f // Melody: Wave, balanced space
        });

        // 1: Techno (driving 4/4, Euclidean perc, rolling ostinato bass)
        styles.push_back({
            "Techno", 132.0f, 0.0f, 16, 4 /*Phrygian*/, 4, false,
            {{ {{ { 0, 1 }, { 1, 0 }, { 0, 1 }, { 10, 1 } }},
               {{ { 0, 5 }, { 3, 1 }, { 1, 0 }, { 7, 5 } }} }},
            {{
                { 0x1111, 0x0000, 0x0000, 0x4444, 0x0000, 0x0000 },
                { 0x1111, 0x0000, 0x1010, 0xEEEE, 0x0000, 0x2104 },
                { 0x1119, 0x1010, 0x1010, 0xFFFF, 0x2000, 0x4924 },
                { 0x9519, 0xD212, 0x1010, 0xFFFF, 0xA020, 0xDB6D }
            }},
            1, 7,
            0, 0.50f, 0, // Root Pulse driving 16ths
            2, 5, 0.10f, // Stab, Open 5th/spread
            5, 2, 0.15f, 0.75f, // Mute Pulse, Power5
            0, 0.55f, 0.25f, 0.20f
        });

        // 2: Hip-Hop (BoomBap 90 BPM, heavy swing 28%, i-iv-VI-V7)
        styles.push_back({
            "Hip-Hop", 90.0f, 0.28f, 16, 1 /*MinNat*/, 4, true,
            {{ {{ { 0, 4 }, { 5, 4 }, { 8, 3 }, { 7, 2 } }},
               {{ { 2, 4 }, { 7, 2 }, { 0, 4 }, { 5, 4 } }} }},
            {{
                { 0x0401, 0x1010, 0x0000, 0x5555, 0x0000, 0x0000 },
                { 0x2409, 0x1010, 0x1000, 0x5555, 0x0000, 0x0040 },
                { 0x2689, 0x3010, 0x1000, 0xDDDD, 0x0000, 0x0840 },
                { 0x6689, 0xB250, 0x1010, 0xFFFF, 0x4000, 0x2848 }
            }},
            1, 3,
            1, 0.88f, 2, // Root-Fifth, strong Kick-Lock, chromatic approach
            3, 2, 0.48f, // Lazy Lo-Fi comping, 9th, warm strum
            4, 0, 0.55f, 0.25f, // Fingerpick Arp
            4, 0.44f, 0.52f, 0.35f // Call & Response with breathing space
        });

        // 3: Trap (Half-time 140 BPM, hi-hat rolls, sliding 808)
        styles.push_back({
            "Trap", 140.0f, 0.05f, 16, 2 /*HarmMin*/, 4, false,
            {{ {{ { 0, 1 }, { 8, 0 }, { 5, 1 }, { 7, 2 } }},
               {{ { 0, 1 }, { 1, 0 }, { 8, 0 }, { 7, 2 } }} }},
            {{
                { 0x0101, 0x0100, 0x0100, 0x5555, 0x0000, 0x0000 },
                { 0x2109, 0x0100, 0x0100, 0xFFFF, 0x0800, 0x0200 },
                { 0x6909, 0x0100, 0x0100, 0xFFFF, 0x4820, 0x2200 },
                { 0xE949, 0x4100, 0x0100, 0xFFFF, 0xCA44, 0x8A20 }
            }},
            2, 4,   // Bar8 fill
            5, 0.95f, 3, // 808 Glide, 95% Kick-Lock, OctaveSlide
            4, 0, 0.20f, // Dark arpeggio triads
            4, 2, 0.35f, 0.45f,
            4, 0.38f, 0.55f, 0.32f
        });

        // 4: Lo-Fi (Chill 78 BPM, ii7-V7-Imaj7-vi7, lazy swing)
        styles.push_back({
            "Lo-Fi", 78.0f, 0.22f, 16, 0 /*Major*/, 4, true,
            {{ {{ { 2, 4 }, { 7, 2 }, { 0, 3 }, { 9, 4 } }},
               {{ { 5, 3 }, { 4, 4 }, { 2, 4 }, { 0, 3 } }} }},
            {{
                { 0x0401, 0x1010, 0x0000, 0x1111, 0x0000, 0x0000 },
                { 0x2401, 0x1010, 0x0000, 0x5555, 0x0000, 0x0080 },
                { 0x2481, 0x1210, 0x1000, 0x5D55, 0x0000, 0x0880 },
                { 0x6489, 0x1290, 0x1010, 0xDDDD, 0x0000, 0x2888 }
            }},
            2, 3,
            1, 0.72f, 1,
            3, 2, 0.68f, // Lazy Lo-Fi, lush 9th chords, human slow strum
            4, 0, 0.65f, 0.10f,
            0, 0.40f, 0.55f, 0.38f
        });

        // 5: Afro / Latin (Tresillo / Clave 116 BPM, montuno comping)
        styles.push_back({
            "Afro", 116.0f, 0.14f, 16, 3 /*Dorian*/, 4, true,
            {{ {{ { 0, 4 }, { 5, 2 }, { 10, 0 }, { 3, 3 } }},
               {{ { 0, 4 }, { 5, 2 }, { 0, 4 }, { 7, 2 } }} }},
            {{
                { 0x0841, 0x0408, 0x0000, 0x5555, 0x0000, 0x1111 },
                { 0x4849, 0x2408, 0x1000, 0xD5D5, 0x0000, 0x524A },
                { 0x4949, 0x2488, 0x1010, 0xFFFF, 0x0000, 0x56DA },
                { 0xC949, 0x6498, 0x1010, 0xFFFF, 0x2200, 0xD6FE }
            }},
            1, 9,   // Rich Euclidean congas E(9,16)
            3, 0.68f, 1, // Syncopated Funk/Afro bounce
            5, 1, 0.22f, // Afro Montuno comping
            1, 3, 0.30f, 0.30f,
            3, 0.54f, 0.30f, 0.25f
        });

        // 6: Pop (Driving 118 BPM, I-V-vi-IV)
        styles.push_back({
            "Pop", 118.0f, 0.02f, 16, 0 /*Major*/, 4, true,
            {{ {{ { 0, 0 }, { 7, 0 }, { 9, 1 }, { 5, 0 } }},
               {{ { 5, 0 }, { 0, 0 }, { 7, 0 }, { 9, 1 } }} }},
            {{
                { 0x0101, 0x1010, 0x0000, 0x5555, 0x0000, 0x0000 },
                { 0x0901, 0x1010, 0x1010, 0x5555, 0x0000, 0x0200 },
                { 0x2909, 0x1010, 0x1010, 0xFFFF, 0x0000, 0x2220 },
                { 0x6949, 0x5212, 0x1010, 0xFFFF, 0x8000, 0xA2A0 }
            }},
            1, 4,
            0, 0.80f, 1, // Root Pulse, strong kick align
            1, 0, 0.30f, // Pop Block Triads
            0, 0, 0.48f, 0.15f, // Acoustic Strum Open
            0, 0.56f, 0.30f, 0.18f // Arch singable hook
        });

        // 7: Funk ("The One", tight 16ths, Dominants & Clavinet/Funk guitar stabs)
        styles.push_back({
            "Funk", 110.0f, 0.12f, 16, 5 /*Mixolydian*/, 4, true,
            {{ {{ { 0, 2 }, { 5, 2 }, { 0, 2 }, { 7, 2 } }},
               {{ { 5, 2 }, { 7, 2 }, { 0, 2 }, { 10, 2 } }} }},
            {{
                { 0x0401, 0x1010, 0x0000, 0x5555, 0x0000, 0x0000 },
                { 0x2441, 0x1210, 0x0000, 0xD5D5, 0x0000, 0x0840 },
                { 0x2649, 0x5290, 0x1000, 0xFFFF, 0x0000, 0x4A48 },
                { 0x6E49, 0xD694, 0x1010, 0xFFFF, 0x4040, 0xCAE8 }
            }},
            1, 6,
            3, 0.90f, 2, // Syncopated Funk + Chromatic approach
            2, 3, 0.12f, // Tight stab / shell voicings
            1, 3, 0.18f, 0.40f, // Funk High Skank
            4, 0.52f, 0.42f, 0.45f
        });

        // 8: Jazz / Neo-Soul (Swing 32%, ii7-V7-Imaj7-VI7, Walking Bass, Shell Comping)
        styles.push_back({
            "Jazz", 98.0f, 0.32f, 16, 3 /*Dorian*/, 4, true,
            {{ {{ { 2, 4 }, { 7, 2 }, { 0, 3 }, { 9, 2 } }},
               {{ { 5, 3 }, { 11, 6 }, { 4, 4 }, { 9, 2 } }} }},
            {{
                { 0x0101, 0x0000, 0x0000, 0x5555, 0x0000, 0x0000 },
                { 0x0101, 0x0820, 0x0000, 0xD755, 0x0000, 0x0080 },
                { 0x1105, 0x28A4, 0x0000, 0xF7D7, 0x0000, 0x0884 },
                { 0x5115, 0x6AA4, 0x0000, 0xFFFF, 0x2000, 0x4A88 }
            }},
            1, 4,
            4, 0.35f, 2, // Walking Jazz + Chromatic approach
            6, 3, 0.35f, // Jazz conversational comp + Shell voicings
            4, 1, 0.32f, 0.20f, // Fingerpick / Barre
            3, 0.58f, 0.35f, 0.65f
        });

        // 9: Ambient / Cinematic (Sparse atmospheric, Open spread, Long Pedal)
        styles.push_back({
            "Ambient", 72.0f, 0.0f, 16, 0 /*Major*/, 8, false,
            {{ {{ { 0, 3 }, { 7, 5 }, { 9, 4 }, { 5, 3 } }},
               {{ { 5, 3 }, { 0, 3 }, { 2, 4 }, { 7, 5 } }} }},
            {{
                { 0x0001, 0x0000, 0x0000, 0x0101, 0x0000, 0x0000 },
                { 0x0101, 0x0000, 0x0000, 0x1111, 0x0000, 0x0204 },
                { 0x0101, 0x1000, 0x0000, 0x5555, 0x0000, 0x1244 },
                { 0x2109, 0x1010, 0x0000, 0x5555, 0x0000, 0x5448 }
            }},
            2, 3,
            6, 0.40f, 0, // Pedal bass
            0, 5, 0.85f, // Pad sostenuto + Open wide voicing + slow harp strum
            4, 0, 0.82f, 0.0f, // Fingerpick slow open
            0, 0.26f, 0.72f, 0.25f // Sparse soaring arc with huge breathing space
        });
    }

    std::deque<StyleDescriptor> styles;
};

inline int getStyleCount() noexcept
{
    return StyleRegistry::instance().getCount();
}

inline const StyleDescriptor& getStyleDescriptor(int idx) noexcept
{
    return StyleRegistry::instance().get(idx);
}

} // namespace mimo::dsp::styles
