#pragma once

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mimo::dsp::theory
{

static constexpr int kNumScales = 8;
static constexpr int kNumChordTypes = 8;

enum class PianoVoicingMode
{
    Triad = 0,
    Seventh,
    Ninth,
    Shell,
    Drop2,
    Open
};

enum class GuitarVoicingMode
{
    AcousticOpen = 0,
    Barre,
    Power5,
    FunkHigh,
    Arpeggio
};

enum class BassApproachMode
{
    Off = 0,
    Diatonic,
    Chromatic,
    OctaveSlide
};

struct ScaleDef
{
    const char* name;
    int length;
    std::array<int, 7> intervals;
};

inline const ScaleDef& getScaleDef(int scaleIdx) noexcept
{
    static constexpr std::array<ScaleDef, kNumScales> kScales {{
        { "Maggiore",    7, {{ 0, 2, 4, 5, 7, 9, 11 }} }, // 0
        { "Minore Nat.", 7, {{ 0, 2, 3, 5, 7, 8, 10 }} }, // 1
        { "Minore Arm.", 7, {{ 0, 2, 3, 5, 7, 8, 11 }} }, // 2
        { "Dorica",      7, {{ 0, 2, 3, 5, 7, 9, 10 }} }, // 3
        { "Frigia",      7, {{ 0, 1, 3, 5, 7, 8, 10 }} }, // 4
        { "Misolidia",   7, {{ 0, 2, 4, 5, 7, 9, 10 }} }, // 5
        { "Pent. Min.",  5, {{ 0, 3, 5, 7, 10, 0, 0 }} }, // 6
        { "Blues",       6, {{ 0, 3, 5, 6, 7, 10, 0 }} }  // 7
    }};
    const int safe = (scaleIdx < 0) ? 0 : (scaleIdx >= kNumScales ? kNumScales - 1 : scaleIdx);
    return kScales[static_cast<size_t>(safe)];
}

inline const char* getNoteName(int pitchClass) noexcept
{
    static constexpr const char* kNotes[12] = {
        "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"
    };
    return kNotes[((pitchClass % 12) + 12) % 12];
}

inline const char* getChordSuffix(int chordType) noexcept
{
    static constexpr const char* kSuffix[kNumChordTypes] = {
        "Maj", "Min", "7", "Maj7", "Min7", "Sus4", "Dim", "Aug"
    };
    const int safe = (chordType < 0) ? 0 : (chordType >= kNumChordTypes ? kNumChordTypes - 1 : chordType);
    return kSuffix[safe];
}

inline const char* getScaleName(int scaleIdx) noexcept
{
    return getScaleDef(scaleIdx).name;
}

inline int clampMidi(int m, int lo = 24, int hi = 108) noexcept
{
    return (m < lo) ? lo : (m > hi ? hi : m);
}

inline int quantizeToScale(int midiNote, int keyRoot, int scaleIdx) noexcept
{
    const auto& sd = getScaleDef(scaleIdx);
    const int rootPc = ((keyRoot % 12) + 12) % 12;
    const int oct = midiNote / 12;
    const int pc = ((midiNote % 12) + 12) % 12;
    const int rel = (pc - rootPc + 12) % 12;

    int bestInterval = sd.intervals[0];
    int bestDist = 99;
    for (int i = 0; i < sd.length; ++i)
    {
        const int iv = sd.intervals[static_cast<size_t>(i)];
        int d = std::abs(rel - iv);
        if (d > 6) d = 12 - d;
        if (d < bestDist)
        {
            bestDist = d;
            bestInterval = iv;
        }
    }

    int candidate = oct * 12 + rootPc + bestInterval;
    if (candidate - midiNote > 6) candidate -= 12;
    if (midiNote - candidate > 6) candidate += 12;
    return clampMidi(candidate);
}

inline int getScaleDegreeMidi(int keyRoot, int scaleIdx, int degree, int baseOctave) noexcept
{
    const auto& sd = getScaleDef(scaleIdx);
    const int rootPc = ((keyRoot % 12) + 12) % 12;
    int deg = degree;
    int octShift = 0;
    while (deg < 0) { deg += sd.length; --octShift; }
    while (deg >= sd.length) { deg -= sd.length; ++octShift; }
    return clampMidi((baseOctave + 1 + octShift) * 12 + rootPc + sd.intervals[static_cast<size_t>(deg)]);
}

inline int getChordIntervals(int chordType, std::array<int, 5>& outIntervals) noexcept
{
    // 0:Maj, 1:Min, 2:7, 3:Maj7, 4:Min7, 5:Sus4, 6:Dim, 7:Aug
    switch (std::clamp(chordType, 0, kNumChordTypes - 1))
    {
        case 0: outIntervals = { 0, 4, 7, 14, 11 }; return 3; // Maj (+9 optional)
        case 1: outIntervals = { 0, 3, 7, 14, 10 }; return 3; // Min
        case 2: outIntervals = { 0, 4, 7, 10, 14 }; return 4; // 7 (+9)
        case 3: outIntervals = { 0, 4, 7, 11, 14 }; return 4; // Maj7 (+9)
        case 4: outIntervals = { 0, 3, 7, 10, 14 }; return 4; // Min7 (+9)
        case 5: outIntervals = { 0, 5, 7, 10, 14 }; return 3; // Sus4
        case 6: outIntervals = { 0, 3, 6, 9,  12 }; return 4; // Dim7
        case 7: outIntervals = { 0, 4, 8, 10, 14 }; return 3; // Aug
        default: outIntervals = { 0, 4, 7, 11, 14 }; return 3;
    }
}

inline bool isNoteInChord(int midiNote, int chordRoot, int chordType) noexcept
{
    const int pc = ((midiNote % 12) + 12) % 12;
    const int rootPc = ((chordRoot % 12) + 12) % 12;
    std::array<int, 5> ivs {};
    const int n = getChordIntervals(chordType, ivs);
    for (int i = 0; i < n; ++i)
    {
        if ((rootPc + ivs[static_cast<size_t>(i)]) % 12 == pc)
            return true;
    }
    return false;
}

inline int computePianoVoicing(int chordRoot,
                               int chordType,
                               PianoVoicingMode mode,
                               int baseOctave,
                               int lhBassMode, // 0=Off, 1=Root, 2=Root+Oct
                               float voiceLeadingAmt,
                               const std::array<int, 6>& prevNotes,
                               int prevCount,
                               std::array<int, 6>& outNotes,
                               std::array<int, 6>& outRoles) noexcept // 0=Root, 1=Chord, 2=Ext
{
    const int rootPc = ((chordRoot % 12) + 12) % 12;
    const int safeOct = std::clamp(baseOctave, 2, 5);
    const int baseMidi = (safeOct + 1) * 12 + rootPc;

    std::array<int, 5> ivs {};
    const int baseCount = getChordIntervals(chordType, ivs);

    std::array<int, 4> rhNotes {};
    std::array<int, 4> rhRoles {};
    int rhCount = 0;

    switch (mode)
    {
        case PianoVoicingMode::Triad:
            rhCount = 3;
            for (int i = 0; i < 3; ++i)
            {
                rhNotes[static_cast<size_t>(i)] = baseMidi + ivs[static_cast<size_t>(i)];
                rhRoles[static_cast<size_t>(i)] = (i == 0) ? 0 : 1;
            }
            break;

        case PianoVoicingMode::Seventh:
            rhCount = std::min(4, std::max(3, baseCount));
            for (int i = 0; i < rhCount; ++i)
            {
                const int iv = (i == 3 && baseCount < 4) ? ((chordType == 1 || chordType == 5) ? 10 : 11) : ivs[static_cast<size_t>(i)];
                rhNotes[static_cast<size_t>(i)] = baseMidi + iv;
                rhRoles[static_cast<size_t>(i)] = (i == 0) ? 0 : (i == 3 ? 2 : 1);
            }
            break;

        case PianoVoicingMode::Ninth:
            rhCount = 4;
            rhNotes = { baseMidi + ivs[1], baseMidi + ivs[2],
                        baseMidi + ((baseCount >= 4) ? ivs[3] : 11),
                        baseMidi + 14 }; // rootless 3-5-7-9
            rhRoles = { 1, 1, 2, 2 };
            break;

        case PianoVoicingMode::Shell:
            rhCount = 3;
            rhNotes = { baseMidi, baseMidi + ivs[1],
                        baseMidi + ((baseCount >= 4) ? ivs[3] : (chordType == 1 ? 10 : 11)) };
            rhRoles = { 0, 1, 2 };
            break;

        case PianoVoicingMode::Drop2:
        {
            const int n = std::min(4, std::max(3, baseCount));
            std::array<int, 4> tmp {};
            std::array<int, 4> tmpR {};
            for (int i = 0; i < n; ++i)
            {
                const int iv = (i == 3 && baseCount < 4) ? 11 : ivs[static_cast<size_t>(i)];
                tmp[static_cast<size_t>(i)] = baseMidi + iv;
                tmpR[static_cast<size_t>(i)] = (i == 0) ? 0 : (i == 3 ? 2 : 1);
            }
            if (n >= 4)
                tmp[2] -= 12; // Drop 2nd highest down an octave
            rhCount = n;
            rhNotes = tmp;
            rhRoles = tmpR;
            break;
        }

        case PianoVoicingMode::Open:
        default:
            rhCount = 4;
            rhNotes = { baseMidi, baseMidi + ivs[2], baseMidi + 12 + ivs[1],
                        baseMidi + 12 + ((baseCount >= 4) ? ivs[3] : 14) };
            rhRoles = { 0, 1, 1, 2 };
            break;
    }

    // Voice leading inversion search if previous notes exist
    if (voiceLeadingAmt > 0.15f && prevCount > 0 && rhCount > 0)
    {
        float prevCenter = 0.0f;
        for (int i = 0; i < prevCount; ++i)
            prevCenter += static_cast<float>(prevNotes[static_cast<size_t>(i)]);
        prevCenter /= static_cast<float>(prevCount);

        // Shift notes octaves individually inside [baseMidi-7 .. baseMidi+17] to stay near prevCenter
        const int lowBound = std::max(44, baseMidi - 5);
        const int hiBound  = std::min(84, baseMidi + 14);
        for (int i = 0; i < rhCount; ++i)
        {
            int n = rhNotes[static_cast<size_t>(i)];
            while (n - 12 >= lowBound && std::abs((n - 12) - prevCenter) < std::abs(n - prevCenter) - 1.5f)
                n -= 12;
            while (n + 12 <= hiBound && std::abs((n + 12) - prevCenter) < std::abs(n - prevCenter) - 1.5f)
                n += 12;
            if (voiceLeadingAmt > 0.65f || std::abs(n - rhNotes[static_cast<size_t>(i)]) <= 12)
                rhNotes[static_cast<size_t>(i)] = n;
        }
    }

    int outCount = 0;
    if (lhBassMode >= 1)
    {
        const int bassNote = clampMidi(baseMidi - 12, 32, 60);
        outNotes[static_cast<size_t>(outCount)] = bassNote;
        outRoles[static_cast<size_t>(outCount++)] = 0;
        if (lhBassMode >= 2 && outCount + rhCount < 6)
        {
            outNotes[static_cast<size_t>(outCount)] = clampMidi(bassNote - 12, 28, 52);
            outRoles[static_cast<size_t>(outCount++)] = 0;
        }
    }

    for (int i = 0; i < rhCount && outCount < 6; ++i)
    {
        const int note = clampMidi(rhNotes[static_cast<size_t>(i)], 36, 96);
        bool dup = false;
        for (int j = 0; j < outCount; ++j)
            if (outNotes[static_cast<size_t>(j)] == note) { dup = true; break; }
        if (!dup)
        {
            outNotes[static_cast<size_t>(outCount)] = note;
            outRoles[static_cast<size_t>(outCount++)] = rhRoles[static_cast<size_t>(i)];
        }
    }

    // Sort ascending for natural piano low->high strum
    for (int i = 0; i < outCount - 1; ++i)
    {
        for (int j = i + 1; j < outCount; ++j)
        {
            if (outNotes[static_cast<size_t>(j)] < outNotes[static_cast<size_t>(i)])
            {
                std::swap(outNotes[static_cast<size_t>(i)], outNotes[static_cast<size_t>(j)]);
                std::swap(outRoles[static_cast<size_t>(i)], outRoles[static_cast<size_t>(j)]);
            }
        }
    }
    return outCount;
}

inline int computeGuitarVoicing(int chordRoot,
                                int chordType,
                                GuitarVoicingMode mode,
                                std::array<int, 6>& outStringMidi,
                                std::array<int, 6>& outFrets) noexcept
{
    static constexpr std::array<int, 6> kOpenStrings { 40, 45, 50, 55, 59, 64 }; // E2 A2 D3 G3 B3 E4
    outStringMidi.fill(-1);
    outFrets.fill(-1);

    const int rootPc = ((chordRoot % 12) + 12) % 12;
    std::array<int, 5> ivs {};
    const int ivCount = getChordIntervals(chordType, ivs);

    auto isChordTonePc = [&](int pc, int& outRank) noexcept -> bool
    {
        const int rel = (pc - rootPc + 12) % 12;
        for (int i = 0; i < ivCount; ++i)
        {
            if (ivs[static_cast<size_t>(i)] % 12 == rel)
            {
                outRank = i;
                return true;
            }
        }
        return false;
    };

    if (mode == GuitarVoicingMode::Power5)
    {
        // Clean movable 5th power chord rooted on 6th or 5th string
        const bool useLowE = (rootPc == 4 || rootPc == 5 || rootPc == 6 || rootPc == 7 || rootPc == 8);
        if (useLowE)
        {
            const int fret = (rootPc - 4 + 12) % 12;
            outStringMidi = { 40 + fret, 40 + fret + 7, 40 + fret + 12, -1, -1, -1 };
            outFrets      = { fret, fret + 2, fret + 2, -1, -1, -1 };
        }
        else
        {
            const int fret = (rootPc - 9 + 12) % 12;
            outStringMidi = { -1, 45 + fret, 45 + fret + 7, 45 + fret + 12, -1, -1 };
            outFrets      = { -1, fret, fret + 2, fret + 2, -1, -1 };
        }
        return 3;
    }

    int minFret = 0;
    int maxFret = 4;
    int firstStr = 0;
    int lastStr = 5;

    if (mode == GuitarVoicingMode::Barre)
    {
        const int barreFret = std::max(1, (rootPc - 4 + 12) % 12);
        minFret = std::min(barreFret, 10);
        maxFret = minFret + 3;
    }
    else if (mode == GuitarVoicingMode::FunkHigh)
    {
        firstStr = 2; // D, G, B, e top-4 strings
        lastStr = 5;
        minFret = std::max(2, ((rootPc + 5) % 9) + 2);
        maxFret = minFret + 3;
    }

    // Choose playable chord tones per string within [minFret..maxFret]
    int activeCount = 0;
    for (int s = firstStr; s <= lastStr; ++s)
    {
        const int openMidi = kOpenStrings[static_cast<size_t>(s)];
        int chosenFret = -1;
        int bestScore = -99;

        for (int f = minFret; f <= maxFret; ++f)
        {
            int rank = 99;
            if (!isChordTonePc((openMidi + f) % 12, rank))
                continue;
            int score = 20 - rank * 3 - (f - minFret);
            if (s <= 1 && rank != 0)
                score -= 10; // Prefer root on lowest bass strings
            if (mode == GuitarVoicingMode::AcousticOpen && f == 0)
                score += 6;  // Reward natural open strings
            if (score > bestScore)
            {
                bestScore = score;
                chosenFret = f;
            }
        }

        if (chosenFret >= 0)
        {
            outStringMidi[static_cast<size_t>(s)] = openMidi + chosenFret;
            outFrets[static_cast<size_t>(s)] = chosenFret;
            ++activeCount;
        }
    }

    // Fallback: guarantee at least a compact triad on D-G-B if strict span missed a voice
    if (activeCount < 3)
    {
        const int base = 48 + rootPc;
        for (int s = 2; s < 5; ++s)
        {
            const int note = base + ivs[static_cast<size_t>(s - 2)];
            const int fret = std::clamp(note - kOpenStrings[static_cast<size_t>(s)], 0, 12);
            outStringMidi[static_cast<size_t>(s)] = kOpenStrings[static_cast<size_t>(s)] + fret;
            outFrets[static_cast<size_t>(s)] = fret;
        }
        activeCount = 3;
    }

    return activeCount;
}

inline int computeBassApproachNote(int curRoot,
                                   int nextRoot,
                                   int keyRoot,
                                   int scaleIdx,
                                   int baseOctave,
                                   BassApproachMode mode) noexcept
{
    const int safeOct = std::clamp(baseOctave, 1, 3);
    const int curPc = ((curRoot % 12) + 12) % 12;
    const int nextPc = ((nextRoot % 12) + 12) % 12;
    const int targetMidi = (safeOct + 1) * 12 + nextPc;
    const int curMidi = (safeOct + 1) * 12 + curPc;

    switch (mode)
    {
        case BassApproachMode::Off:
            return clampMidi(curMidi, 28, 58);

        case BassApproachMode::OctaveSlide:
            return clampMidi(curMidi + 12, 36, 62);

        case BassApproachMode::Chromatic:
            if (curPc == nextPc)
                return clampMidi(targetMidi - 1, 28, 58);
            return clampMidi((targetMidi > curMidi) ? (targetMidi - 1) : (targetMidi + 1), 28, 58);

        case BassApproachMode::Diatonic:
        default:
        {
            const int step = (curPc == nextPc) ? (curMidi - 2) : ((targetMidi > curMidi) ? (targetMidi - 2) : (targetMidi + 2));
            return clampMidi(quantizeToScale(step, keyRoot, scaleIdx), 28, 58);
        }
    }
}

// Allocation-free Bjorklund Euclidean rhythm generator up to 32 steps
inline uint32_t generateEuclideanMask(int pulses, int steps, int rotation) noexcept
{
    const int n = std::clamp(steps, 1, 32);
    const int k = std::clamp(pulses, 0, n);
    if (k <= 0) return 0u;
    if (k >= n) return (n == 32) ? 0xFFFFFFFFu : ((1u << n) - 1u);

    uint32_t rawMask = 0u;
    // Bresenham / Euclidean pulse spacing produces exact maximally even distribution in O(N)
    int bucket = 0;
    for (int i = 0; i < n; ++i)
    {
        bucket += k;
        if (bucket >= n)
        {
            bucket -= n;
            rawMask |= (1u << i);
        }
    }

    const int rot = ((rotation % n) + n) % n;
    if (rot == 0)
        return rawMask;

    uint32_t rotated = 0u;
    for (int i = 0; i < n; ++i)
    {
        if ((rawMask & (1u << i)) != 0u)
            rotated |= (1u << ((i + rot) % n));
    }
    return rotated;
}

} // namespace mimo::dsp::theory
