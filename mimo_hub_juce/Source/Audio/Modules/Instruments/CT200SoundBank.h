#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <vector>

namespace mimo::dsp::ct200
{

/** Famiglie timbriche per mappatura SF2 e sintesi procedurale di fallback */
enum class SynthFamily
{
    AcousticPiano,
    ElectricPiano,
    ChromaticPerc,
    Organ,
    GuitarPluck,
    Bass,
    StringsOrch,
    EnsembleChoir,
    Brass,
    ReedPipe,
    SynthLead,
    SynthPad,
    Indian,
    Ethnic,
    GmTone,
    DrumKit,
    DanceSynth
};

struct CategoryInfo
{
    int id = 1;                 // 1..16 (CT-S200) + 17 (Dance Music Voices)
    const char* name = "";
    int rangeStart = 1;
    int rangeEnd = 14;
    int count = 14;
    bool isDrumKit = false;
    juce::uint32 colourArgb = 0xFFC95A42u;
};

struct ToneEntry
{
    int toneNumber = 1;         // 1..400 (principali) + 401..412 (Dance D01..D12)
    int categoryId = 1;         // 1..17
    const char* name = "";
    int gmBank = 0;             // 0 = Melodic, 128 = Percussion/Drum Set
    int gmProgram = 0;          // 0..127 (GM1 Program Change)
    SynthFamily family = SynthFamily::AcousticPiano;
    bool isDrumKit = false;
    float defaultCutoffHz = 4200.0f;
    float defaultDecaySec = 1.15f;
    float defaultMorph = 0.25f;
    float defaultResonance = 1.0f;
};

constexpr int kTotalMainTones = 400;
constexpr int kDanceVoicesCount = 12;
constexpr int kTotalTones = kTotalMainTones + kDanceVoicesCount; // 412

inline const std::array<CategoryInfo, 17>& getCategories() noexcept
{
    static const std::array<CategoryInfo, 17> kCats = {{
        { 1,  "PIANO",            1,   14,  14,  false, 0xFFC95A42u },
        { 2,  "ELECTRIC PIANO",   15,  28,  14,  false, 0xFFD97254u },
        { 3,  "CHROMATIC PERC.",  29,  42,  14,  false, 0xFFE39B4Du },
        { 4,  "ORGAN",            43,  64,  22,  false, 0xFFD66B3Du },
        { 5,  "GUITAR",           65,  78,  14,  false, 0xFFCC854Au },
        { 6,  "BASS",             79,  88,  10,  false, 0xFF8E63A6u },
        { 7,  "STR/ORCHESTRA",    89,  100, 12,  false, 0xFF5D89B3u },
        { 8,  "ENSEMBLE",         101, 120, 20,  false, 0xFF5A9BA8u },
        { 9,  "BRASS",            121, 140, 20,  false, 0xFFD68D3Cu },
        { 10, "REED/PIPE",        141, 165, 25,  false, 0xFF6BA37Au },
        { 11, "SYNTH-LEAD",       166, 202, 37,  false, 0xFF4CA8C2u },
        { 12, "SYNTH-PAD",        203, 242, 40,  false, 0xFF7B76C4u },
        { 13, "INDIAN",           243, 253, 11,  false, 0xFFC77B58u },
        { 14, "ETHNIC",           254, 266, 13,  false, 0xFFB08452u },
        { 15, "GM TONES",         267, 394, 128, false, 0xFF6B7D96u },
        { 16, "DRUM SET",         395, 400, 6,   true,  0xFFB8433Eu },
        { 17, "DANCE VOICES",     401, 412, 12,  false, 0xFFBF5294u }
    }};
    return kCats;
}

inline const CategoryInfo& getCategoryInfo(int categoryId) noexcept
{
    const auto& cats = getCategories();
    const int idx = juce::jlimit(0, static_cast<int>(cats.size()) - 1, categoryId - 1);
    return cats[static_cast<size_t>(idx)];
}

inline juce::String formatToneCode(int toneNumber)
{
    const int clamped = juce::jlimit(1, kTotalTones, toneNumber);
    if (clamped > kTotalMainTones)
        return "D" + juce::String(clamped - kTotalMainTones).paddedLeft('0', 2);
    return juce::String(clamped).paddedLeft('0', 3);
}

namespace detail
{
    inline SynthFamily gmProgramToFamily(int prog) noexcept
    {
        if (prog < 4)   return SynthFamily::AcousticPiano;
        if (prog < 8)   return SynthFamily::ElectricPiano;
        if (prog < 16)  return SynthFamily::ChromaticPerc;
        if (prog < 24)  return SynthFamily::Organ;
        if (prog < 32)  return SynthFamily::GuitarPluck;
        if (prog < 40)  return SynthFamily::Bass;
        if (prog < 48)  return SynthFamily::StringsOrch;
        if (prog < 56)  return SynthFamily::EnsembleChoir;
        if (prog < 64)  return SynthFamily::Brass;
        if (prog < 80)  return SynthFamily::ReedPipe;
        if (prog < 88)  return SynthFamily::SynthLead;
        if (prog < 104) return SynthFamily::SynthPad;
        if (prog < 112) return SynthFamily::Ethnic;
        if (prog < 120) return SynthFamily::ChromaticPerc;
        return SynthFamily::DanceSynth;
    }

    inline bool nameHas(const char* name, const char* sub) noexcept
    {
        if (name == nullptr || sub == nullptr) return false;
        for (size_t i = 0; name[i] != '\0'; ++i)
        {
            size_t j = 0;
            while (sub[j] != '\0' && name[i + j] != '\0')
            {
                const char c1 = (name[i + j] >= 'A' && name[i + j] <= 'Z') ? static_cast<char>(name[i + j] + 32) : name[i + j];
                const char c2 = (sub[j] >= 'A' && sub[j] <= 'Z') ? static_cast<char>(sub[j] + 32) : sub[j];
                if (c1 != c2) break;
                ++j;
            }
            if (sub[j] == '\0') return true;
        }
        return false;
    }

    inline void applyDefaultsForFamily(ToneEntry& t) noexcept
    {
        switch (t.family)
        {
            case SynthFamily::AcousticPiano:  t.defaultCutoffHz = 4100.0f;  t.defaultDecaySec = 1.70f; t.defaultMorph = 0.18f; t.defaultResonance = 0.85f; break;
            case SynthFamily::ElectricPiano:  t.defaultCutoffHz = 4200.0f;  t.defaultDecaySec = 1.45f; t.defaultMorph = 0.30f; t.defaultResonance = 1.15f; break;
            case SynthFamily::ChromaticPerc:  t.defaultCutoffHz = 7600.0f;  t.defaultDecaySec = 1.10f; t.defaultMorph = 0.36f; t.defaultResonance = 1.20f; break;
            case SynthFamily::Organ:          t.defaultCutoffHz = 5000.0f;  t.defaultDecaySec = 1.80f; t.defaultMorph = 0.45f; t.defaultResonance = 1.10f; break;
            case SynthFamily::GuitarPluck:    t.defaultCutoffHz = 5200.0f;  t.defaultDecaySec = 1.30f; t.defaultMorph = 0.44f; t.defaultResonance = 1.10f; break;
            case SynthFamily::Bass:           t.defaultCutoffHz = 1200.0f;  t.defaultDecaySec = 0.65f; t.defaultMorph = 0.60f; t.defaultResonance = 1.80f; break;
            case SynthFamily::StringsOrch:    t.defaultCutoffHz = 4200.0f;  t.defaultDecaySec = 1.90f; t.defaultMorph = 0.50f; t.defaultResonance = 1.00f; break;
            case SynthFamily::EnsembleChoir:  t.defaultCutoffHz = 3600.0f;  t.defaultDecaySec = 2.10f; t.defaultMorph = 0.42f; t.defaultResonance = 1.30f; break;
            case SynthFamily::Brass:          t.defaultCutoffHz = 4400.0f;  t.defaultDecaySec = 0.90f; t.defaultMorph = 0.65f; t.defaultResonance = 1.55f; break;
            case SynthFamily::ReedPipe:       t.defaultCutoffHz = 3900.0f;  t.defaultDecaySec = 0.95f; t.defaultMorph = 0.46f; t.defaultResonance = 1.35f; break;
            case SynthFamily::SynthLead:      t.defaultCutoffHz = 7200.0f;  t.defaultDecaySec = 0.85f; t.defaultMorph = 0.78f; t.defaultResonance = 1.90f; break;
            case SynthFamily::SynthPad:       t.defaultCutoffHz = 3200.0f;  t.defaultDecaySec = 2.60f; t.defaultMorph = 0.45f; t.defaultResonance = 1.35f; break;
            case SynthFamily::Indian:         t.defaultCutoffHz = 5600.0f;  t.defaultDecaySec = 1.50f; t.defaultMorph = 0.62f; t.defaultResonance = 1.80f; break;
            case SynthFamily::Ethnic:         t.defaultCutoffHz = 5200.0f;  t.defaultDecaySec = 1.10f; t.defaultMorph = 0.52f; t.defaultResonance = 1.45f; break;
            case SynthFamily::GmTone:         t.defaultCutoffHz = 4600.0f;  t.defaultDecaySec = 1.15f; t.defaultMorph = 0.45f; t.defaultResonance = 1.20f; break;
            case SynthFamily::DrumKit:        t.defaultCutoffHz = 9500.0f;  t.defaultDecaySec = 1.00f; t.defaultMorph = 0.50f; t.defaultResonance = 1.00f; break;
            case SynthFamily::DanceSynth:     t.defaultCutoffHz = 7200.0f;  t.defaultDecaySec = 0.75f; t.defaultMorph = 0.80f; t.defaultResonance = 2.40f; break;
        }

        // Affinamento per singolo timbro affinché manopole Cutoff/Decay rispecchino lo strumento reale
        if (nameHas(t.name, "Harpsi"))         { t.defaultCutoffHz = 7200.0f; t.defaultDecaySec = 0.88f; }
        else if (nameHas(t.name, "Honky"))     { t.defaultCutoffHz = 5400.0f; t.defaultDecaySec = 1.35f; }
        else if (nameHas(t.name, "Bright"))    { t.defaultCutoffHz = 6600.0f; t.defaultDecaySec = 1.35f; }
        else if (nameHas(t.name, "Clavi"))     { t.defaultCutoffHz = 3600.0f; t.defaultDecaySec = 0.44f; t.defaultResonance = 2.30f; }
        else if (nameHas(t.name, "Marimba"))   { t.defaultCutoffHz = 2800.0f; t.defaultDecaySec = 0.44f; }
        else if (nameHas(t.name, "Xylophone")) { t.defaultCutoffHz = 6600.0f; t.defaultDecaySec = 0.24f; }
        else if (nameHas(t.name, "Tubular"))   { t.defaultCutoffHz = 9000.0f; t.defaultDecaySec = 2.65f; }
        else if (nameHas(t.name, "Glock"))     { t.defaultCutoffHz = 11200.0f; t.defaultDecaySec = 1.20f; }
        else if (nameHas(t.name, "Music Box")) { t.defaultCutoffHz = 8600.0f; t.defaultDecaySec = 0.62f; }
        else if (nameHas(t.name, "Accordion")) { t.defaultCutoffHz = 4500.0f; t.defaultDecaySec = 1.20f; }
        else if (nameHas(t.name, "Harmonica")) { t.defaultCutoffHz = 4200.0f; t.defaultDecaySec = 1.05f; }
        else if (nameHas(t.name, "Nylon"))     { t.defaultCutoffHz = 2900.0f; t.defaultDecaySec = 1.15f; }
        else if (nameHas(t.name, "Muted Guitar")) { t.defaultCutoffHz = 2100.0f; t.defaultDecaySec = 0.26f; }
        else if (nameHas(t.name, "Muted"))     { t.defaultCutoffHz = 3600.0f; t.defaultDecaySec = 0.85f; }
        else if (nameHas(t.name, "Acoustic Bass")) { t.defaultCutoffHz = 620.0f; t.defaultDecaySec = 0.65f; }
        else if (nameHas(t.name, "Slap"))      { t.defaultCutoffHz = 3200.0f; t.defaultDecaySec = 0.55f; }
        else if (nameHas(t.name, "Acid"))      { t.defaultCutoffHz = 1100.0f; t.defaultDecaySec = 0.48f; t.defaultResonance = 4.60f; }
        else if (nameHas(t.name, "Timpani"))   { t.defaultCutoffHz = 1200.0f; t.defaultDecaySec = 0.92f; }
        else if (nameHas(t.name, "Pizz"))      { t.defaultCutoffHz = 2800.0f; t.defaultDecaySec = 0.24f; }
        else if (nameHas(t.name, "Tuba"))      { t.defaultCutoffHz = 1100.0f; t.defaultDecaySec = 0.85f; }
        else if (nameHas(t.name, "Clarinet"))  { t.defaultCutoffHz = 2350.0f; t.defaultDecaySec = 0.85f; }
        else if (nameHas(t.name, "Tabla"))     { t.defaultCutoffHz = 3200.0f; t.defaultDecaySec = 0.48f; }
        else if (nameHas(t.name, "Kalimba"))   { t.defaultCutoffHz = 4600.0f; t.defaultDecaySec = 0.52f; }
        else if (nameHas(t.name, "Banjo") || nameHas(t.name, "Shamisen")) { t.defaultCutoffHz = 5400.0f; t.defaultDecaySec = 0.40f; }
        else if (nameHas(t.name, "Wobble"))    { t.defaultCutoffHz = 2200.0f; t.defaultDecaySec = 0.95f; t.defaultResonance = 4.20f; }
        else if (nameHas(t.name, "Sub Drop") || nameHas(t.name, "808")) { t.defaultCutoffHz = 850.0f; t.defaultDecaySec = 1.05f; }
        else if (nameHas(t.name, "Stab") || nameHas(t.name, "House Organ")) { t.defaultCutoffHz = 4800.0f; t.defaultDecaySec = 0.34f; }
    }

    inline std::vector<ToneEntry> buildSoundBankTable()
    {
        std::vector<ToneEntry> list;
        list.reserve(kTotalTones);

        auto add = [&](int num, int catId, const char* name, int bank, int gmProg, SynthFamily fam, bool drum = false)
        {
            ToneEntry t;
            t.toneNumber = num;
            t.categoryId = catId;
            t.name = name;
            t.gmBank = drum ? 128 : bank;
            t.gmProgram = gmProg;
            t.family = fam;
            t.isDrumKit = drum;
            applyDefaultsForFamily(t);
            list.push_back(t);
        };

        // 1. PIANO [1..14]
        static const char* kPianoNames[14] = {
            "Stereo Grand Piano", "Grand Piano", "Bright Piano", "Modern Piano",
            "Dance Piano", "Honky-Tonk Piano", "Octave Piano", "Strings Piano",
            "LA Piano", "Rock Piano", "Mellow Piano", "Harpsichord 1", "Harpsichord 2", "Harpsichord & Strings"
        };
        static constexpr int kPianoGm[14] = { 0, 0, 1, 1, 1, 3, 2, 0, 1, 2, 0, 6, 6, 6 };
        for (int i = 0; i < 14; ++i)
            add(1 + i, 1, kPianoNames[i], i > 7 ? 1 : 0, kPianoGm[i], SynthFamily::AcousticPiano);

        // 2. ELECTRIC PIANO [15..28]
        static const char* kEpNames[14] = {
            "Elec. Piano 1", "Elec. Piano 2", "FM E.Piano", "60's E.Piano (Wurlitzer)",
            "Chorus E.Piano", "Soft E.Piano", "Clavi 1", "Clavi 2",
            "Tremolo E.Piano", "Synth E.Piano", "Phaser E.Piano", "Dyno E.Piano",
            "Wah Clavi", "E.Piano & Strings"
        };
        static constexpr int kEpGm[14] = { 4, 5, 5, 4, 4, 4, 7, 7, 4, 5, 4, 5, 7, 4 };
        for (int i = 0; i < 14; ++i)
            add(15 + i, 2, kEpNames[i], 0, kEpGm[i], SynthFamily::ElectricPiano);

        // 3. CHROMATIC PERC. [29..42]
        static const char* kChromNames[14] = {
            "Celesta", "Glockenspiel", "Music Box", "Vibraphone",
            "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
            "Soft Vibraphone", "Soft Marimba", "Church Bells", "Steel Chime",
            "Toy Xylophone", "Glass Mallet"
        };
        static constexpr int kChromGm[14] = { 8, 9, 10, 11, 12, 13, 14, 15, 11, 12, 14, 9, 13, 10 };
        for (int i = 0; i < 14; ++i)
            add(29 + i, 3, kChromNames[i], 0, kChromGm[i], SynthFamily::ChromaticPerc);

        // 4. ORGAN [43..64]
        static const char* kOrganNames[22] = {
            "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ",
            "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
            "Rotary Drawbar", "Jazz Organ 1", "Jazz Organ 2", "70's Rock Organ",
            "Elec. Organ 1", "Elec. Organ 2", "Click Organ", "Chapel Organ",
            "Pipe Organ Full", "Theater Organ", "Musette Accordion", "Bandoneon",
            "Blues Harmonica", "Tremolo Organ"
        };
        static constexpr int kOrganGm[22] = { 16, 17, 18, 19, 20, 21, 22, 23, 16, 17, 16, 18, 16, 17, 17, 19, 19, 19, 21, 23, 22, 16 };
        for (int i = 0; i < 22; ++i)
            add(43 + i, 4, kOrganNames[i], 0, kOrganGm[i], SynthFamily::Organ);

        // 5. GUITAR [65..78]
        static const char* kGtrNames[14] = {
            "Nylon Guitar", "Steel Guitar", "Jazz Guitar", "Clean Guitar",
            "Muted Guitar", "Overdrive Guitar", "Distortion Guitar", "Feedback Guitar",
            "Dist. Guitar & Bass", "12-String Guitar", "Chorus Guitar", "Crunch Guitar",
            "Acoustic Guitar 2", "Harmonic Guitar"
        };
        static constexpr int kGtrGm[14] = { 24, 25, 26, 27, 28, 29, 30, 31, 30, 25, 27, 29, 24, 31 };
        for (int i = 0; i < 14; ++i)
            add(65 + i, 5, kGtrNames[i], 0, kGtrGm[i], SynthFamily::GuitarPluck);

        // 6. BASS [79..88]
        static const char* kBassNames[10] = {
            "Acoustic Bass", "Fingered Bass", "Picked Bass", "Fretless Bass",
            "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
            "Reso Synth Bass", "Acid Bass"
        };
        static constexpr int kBassGm[10] = { 32, 33, 34, 35, 36, 37, 38, 39, 38, 39 };
        for (int i = 0; i < 10; ++i)
            add(79 + i, 6, kBassNames[i], 0, kBassGm[i], SynthFamily::Bass);

        // 7. STR/ORCHESTRA [89..100]
        static const char* kStrNames[12] = {
            "Violin", "Viola", "Cello", "Contrabass",
            "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp", "Timpani",
            "Slow Violin", "Chamber Strings", "Marcato Strings", "Orchestral Section"
        };
        static constexpr int kStrGm[12] = { 40, 41, 42, 43, 44, 45, 46, 47, 40, 48, 49, 48 };
        for (int i = 0; i < 12; ++i)
            add(89 + i, 7, kStrNames[i], 0, kStrGm[i], SynthFamily::StringsOrch);

        // 8. ENSEMBLE [101..120]
        static const char* kEnsNames[20] = {
            "String Ensemble 1", "String Ensemble 2", "Synth Strings 1", "Synth Strings 2",
            "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
            "Slow Strings", "Warm Strings", "Octave Strings", "Strings & Brass",
            "Choir Strings", "Bright Synth Strings", "80's Synth Strings", "Stereo Choir",
            "Vocal Ensemble", "Pop Voice", "Brass Hit", "Techno Hit"
        };
        static constexpr int kEnsGm[20] = { 48, 49, 50, 51, 52, 53, 54, 55, 49, 49, 48, 48, 52, 50, 51, 52, 53, 54, 55, 55 };
        for (int i = 0; i < 20; ++i)
            add(101 + i, 8, kEnsNames[i], 0, kEnsGm[i], SynthFamily::EnsembleChoir);

        // 9. BRASS [121..140]
        static const char* kBrassNames[20] = {
            "Trumpet", "Trombone", "Tuba", "Muted Trumpet",
            "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
            "Solo Trumpet", "Warm Trombone", "Mellow Brass", "Hard Brass",
            "Brass & Strings", "80's Synth Brass", "Warm Synth Brass", "Pop Brass",
            "Octave Brass", "Flugelhorn", "Jazz Trumpet", "Fanfare Brass"
        };
        static constexpr int kBrassGm[20] = { 56, 57, 58, 59, 60, 61, 62, 63, 56, 57, 60, 61, 61, 62, 63, 61, 61, 56, 56, 61 };
        for (int i = 0; i < 20; ++i)
            add(121 + i, 9, kBrassNames[i], 0, kBrassGm[i], SynthFamily::Brass);

        // 10. REED/PIPE [141..165]
        static const char* kReedNames[25] = {
            "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax",
            "Oboe", "Bassoon", "Clarinet", "Piccolo",
            "Flute", "Pan Flute", "Shakuhachi", "English Horn",
            "Recorder", "Blown Bottle", "Whistle", "Ocarina",
            "Breathy Tenor Sax", "Hard Alto Sax", "Sax Section", "Woodwind Section",
            "Jazz Flute", "Wooden Flute", "Andean Pan Flute", "Bass Clarinet", "Irish Whistle"
        };
        static constexpr int kReedGm[25] = { 64, 65, 66, 67, 68, 70, 71, 72, 73, 75, 77, 69, 74, 76, 78, 79, 66, 65, 65, 73, 73, 73, 75, 71, 78 };
        for (int i = 0; i < 25; ++i)
            add(141 + i, 10, kReedNames[i], 0, kReedGm[i], SynthFamily::ReedPipe);

        // 11. SYNTH-LEAD [166..202]
        static const char* kLeadNames[37] = {
            "Square Lead", "Sawtooth Lead", "Calliope Lead", "Chiff Lead",
            "Charang Lead", "Voice Lead", "Fifths Lead", "Bass & Lead",
            "Dance Square Lead", "Dance Saw Lead", "Venture Lead", "Poly Saw Lead",
            "Trance Lead", "Slow Square Lead", "Fuzz Lead", "Reso Saw Lead",
            "Sine Lead", "Pulse Lead", "Detuned Lead", "Analog Lead 1",
            "Analog Lead 2", "Funky Lead", "Glide Lead", "Mini Lead",
            "8-Bit Square", "8-Bit Pulse", "Sub Fifth Lead", "Unison Lead",
            "Whistle Lead", "Soft Synth Lead", "Octave Lead", "PWM Lead",
            "Laser Lead", "House Lead", "EDM Bright Lead", "Acid Lead", "Retro Lead"
        };
        for (int i = 0; i < 37; ++i)
            add(166 + i, 11, kLeadNames[i], 0, 80 + (i % 8), SynthFamily::SynthLead);

        // 12. SYNTH-PAD [203..242]
        static const char* kPadNames[40] = {
            "Fantasy Pad", "Warm Pad", "Polysynth Pad", "Choir Pad",
            "Bowed Pad", "Metallic Pad", "Halo Pad", "Sweep Pad",
            "Ethnic Pad", "Chorus Pad", "Rain FX Pad", "Soundtrack Pad",
            "Crystal Pad", "Atmosphere Pad", "Brightness Pad", "Goblins Pad",
            "Echoes Pad", "Sci-Fi Pad", "Soft Warm Pad", "Deep Analog Pad",
            "Shimmer Pad", "Space Choir Pad", "Glass Pad", "Dark Drone Pad",
            "Motion Pad", "Bright Swell Pad", "Airy Pad", "Sine Bell Pad",
            "Dreamy Pad", "Velvet Pad", "Slow Sweep Pad", "Resonant Pad",
            "Digital Pad", "Cinematic Pad", "Heavenly Pad", "Octave Pad",
            "Submerged Pad", "Analog Strings Pad", "Cosmic Pad", "Lo-Fi Pad"
        };
        for (int i = 0; i < 40; ++i)
            add(203 + i, 12, kPadNames[i], 0, 88 + (i % 16), SynthFamily::SynthPad);

        // 13. INDIAN [243..253]
        static const char* kIndianNames[11] = {
            "Sitar", "Tanpura", "Harmonium", "Santoor",
            "Sarangi", "Bansuri", "Shehnai", "Tabla",
            "Sitar 2", "Tanpura Drone", "Harmonium Reed"
        };
        static constexpr int kIndianGm[11] = { 104, 104, 20, 15, 110, 75, 111, 116, 104, 104, 20 };
        for (int i = 0; i < 11; ++i)
            add(243 + i, 13, kIndianNames[i], 0, kIndianGm[i], SynthFamily::Indian);

        // 14. ETHNIC [254..266]
        static const char* kEthnicNames[13] = {
            "Banjo", "Shamisen", "Koto", "Kalimba",
            "Bagpipe", "Fiddle", "Shanai", "Erhu",
            "Oud", "Steel Drums", "Bouzouki", "Mandolin", "Pan Harp"
        };
        static constexpr int kEthnicGm[13] = { 105, 106, 107, 108, 109, 110, 111, 110, 105, 114, 24, 25, 46 };
        for (int i = 0; i < 13; ++i)
            add(254 + i, 14, kEthnicNames[i], 0, kEthnicGm[i], SynthFamily::Ethnic);

        // 15. GM TONES [267..394] (Full GM1 000-127)
        static const char* kGmNames[128] = {
            "GM Acoustic Grand Piano", "GM Bright Acoustic Piano", "GM Electric Grand Piano", "GM Honky-Tonk Piano",
            "GM Electric Piano 1", "GM Electric Piano 2", "GM Harpsichord", "GM Clavi",
            "GM Celesta", "GM Glockenspiel", "GM Music Box", "GM Vibraphone",
            "GM Marimba", "GM Xylophone", "GM Tubular Bells", "GM Dulcimer",
            "GM Drawbar Organ", "GM Percussive Organ", "GM Rock Organ", "GM Church Organ",
            "GM Reed Organ", "GM Accordion", "GM Harmonica", "GM Tango Accordion",
            "GM Nylon Guitar", "GM Steel Guitar", "GM Jazz Guitar", "GM Clean Guitar",
            "GM Muted Guitar", "GM Overdriven Guitar", "GM Distortion Guitar", "GM Guitar Harmonics",
            "GM Acoustic Bass", "GM Finger Bass", "GM Picked Bass", "GM Fretless Bass",
            "GM Slap Bass 1", "GM Slap Bass 2", "GM Synth Bass 1", "GM Synth Bass 2",
            "GM Violin", "GM Viola", "GM Cello", "GM Contrabass",
            "GM Tremolo Strings", "GM Pizzicato Strings", "GM Orchestral Harp", "GM Timpani",
            "GM String Ensemble 1", "GM String Ensemble 2", "GM Synth Strings 1", "GM Synth Strings 2",
            "GM Choir Aahs", "GM Voice Oohs", "GM Synth Voice", "GM Orchestra Hit",
            "GM Trumpet", "GM Trombone", "GM Tuba", "GM Muted Trumpet",
            "GM French Horn", "GM Brass Section", "GM Synth Brass 1", "GM Synth Brass 2",
            "GM Soprano Sax", "GM Alto Sax", "GM Tenor Sax", "GM Baritone Sax",
            "GM Oboe", "GM English Horn", "GM Bassoon", "GM Clarinet",
            "GM Piccolo", "GM Flute", "GM Recorder", "GM Pan Flute",
            "GM Blown Bottle", "GM Shakuhachi", "GM Whistle", "GM Ocarina",
            "GM Square Lead", "GM Sawtooth Lead", "GM Calliope Lead", "GM Chiff Lead",
            "GM Charang Lead", "GM Voice Lead", "GM Fifths Lead", "GM Bass & Lead",
            "GM New Age Pad", "GM Warm Pad", "GM Polysynth Pad", "GM Choir Pad",
            "GM Bowed Pad", "GM Metallic Pad", "GM Halo Pad", "GM Sweep Pad",
            "GM FX Rain", "GM FX Soundtrack", "GM FX Crystal", "GM FX Atmosphere",
            "GM FX Brightness", "GM FX Goblins", "GM FX Echoes", "GM FX Sci-Fi",
            "GM Sitar", "GM Banjo", "GM Shamisen", "GM Koto",
            "GM Kalimba", "GM Bagpipe", "GM Fiddle", "GM Shanai",
            "GM Tinkle Bell", "GM Agogo", "GM Steel Drums", "GM Woodblock",
            "GM Taiko Drum", "GM Melodic Tom", "GM Synth Drum", "GM Reverse Cymbal",
            "GM Guitar Fret Noise", "GM Breath Noise", "GM Seashore", "GM Bird Tweet",
            "GM Telephone Ring", "GM Helicopter", "GM Applause", "GM Gunshot"
        };
        for (int p = 0; p < 128; ++p)
            add(267 + p, 15, kGmNames[p], 0, p, gmProgramToFamily(p));

        // 16. DRUM SET [395..400]
        static const char* kDrumNames[6] = {
            "Standard Set 1", "Standard Set 2", "Room Set",
            "Power Set", "Electronic Set", "Dance/SFX Set"
        };
        static constexpr int kDrumGm[6] = { 0, 1, 8, 16, 24, 25 };
        for (int i = 0; i < 6; ++i)
            add(395 + i, 16, kDrumNames[i], 128, kDrumGm[i], SynthFamily::DrumKit, true);

        // 17. EXTRA DANCE MUSIC VOICES [401..412]
        static const char* kDanceNames[12] = {
            "D01 EDM Synth Lead", "D02 EDM Pluck Synth", "D03 EDM Wobble Bass", "D04 EDM Sub Drop",
            "D05 House Organ", "D06 House Chord Stab", "D07 Hip-Hop Brass Hit", "D08 Hip-Hop 808 Bass",
            "D09 Rave Saw Lead", "D10 Trance Supersaw", "D11 Trap Bell Pluck", "D12 Dance FX Riser"
        };
        static constexpr int kDanceGm[12] = { 81, 80, 39, 38, 17, 62, 55, 38, 81, 90, 98, 103 };
        for (int i = 0; i < 12; ++i)
            add(401 + i, 17, kDanceNames[i], 0, kDanceGm[i], SynthFamily::DanceSynth);

        return list;
    }
} // namespace detail

inline const std::vector<ToneEntry>& getAllTones() noexcept
{
    static const std::vector<ToneEntry> kTones = detail::buildSoundBankTable();
    return kTones;
}

inline const ToneEntry& findTone(int toneNumber) noexcept
{
    const auto& all = getAllTones();
    const int idx = juce::jlimit(0, static_cast<int>(all.size()) - 1, toneNumber - 1);
    return all[static_cast<size_t>(idx)];
}

inline int findToneByMidiProgram(int bank, int gmProgram) noexcept
{
    const bool wantDrum = (bank >= 120);
    const int prog = juce::jlimit(0, 127, gmProgram);
    if (wantDrum)
    {
        for (int t = 395; t <= 400; ++t)
            if (findTone(t).gmProgram == prog)
                return t;
        return 395;
    }
    return 267 + prog; // GM1 000..127 -> CT-S200 267..394
}

} // namespace mimo::dsp::ct200
