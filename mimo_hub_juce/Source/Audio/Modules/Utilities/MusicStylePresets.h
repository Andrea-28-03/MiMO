#pragma once

#include <array>
#include <cstdint>
#include <algorithm>

namespace mimo::dsp::styles
{

struct ChordStepDef
{
    int semitoneOffset; // offset from root (0..11)
    int chordType;      // 0:Maj, 1:Min, 2:7, 3:Maj7, 4:Min7, 5:Sus4, 6:Dim, 7:Aug
};

struct DrumLayerDef
{
    uint16_t kickMask;
    uint16_t snareMask;
    uint16_t clapMask;
    uint16_t hatMask;
    uint16_t hatRollMask; // 1 = 2x/3x ratchet
};

struct MusicStyleDef
{
    const char* name;
    float defaultBpm;
    float defaultSwing;
    int defaultSteps;
    std::array<ChordStepDef, 4> progression;
    std::array<DrumLayerDef, 4> drumLevels; // 0=Minimal, 1=Groove, 2=Full, 3=Peak/Fill
};

static constexpr int kNumStyles = 6;

inline const MusicStyleDef& getStyleDef(int idx) noexcept
{
    static const std::array<MusicStyleDef, kNumStyles> kStyles = {{
        // 0: House / Deep (i - VI - III - VII in Min)
        {
            "House", 122.0f, 0.08f, 16,
            {{ { 0, 4 }, { 8, 3 }, { 3, 3 }, { 10, 0 } }},
            {{
                { 0x1111, 0x0000, 0x0000, 0x4444, 0x0000 }, // Minimal: 4/4 kick + offbeat hat
                { 0x1111, 0x1010, 0x1010, 0x5555, 0x0000 }, // Groove: + clap & 8th hats
                { 0x5111, 0x1090, 0x1010, 0xFFFF, 0x0000 }, // Full: + syncopated kick & 16th hats
                { 0x5911, 0x5292, 0x1010, 0xFFFF, 0x8080 }  // Peak/Fill
            }}
        },
        // 1: Techno / Acid (i - bII - i - VII)
        {
            "Techno", 132.0f, 0.0f, 16,
            {{ { 0, 1 }, { 1, 0 }, { 0, 1 }, { 10, 1 } }},
            {{
                { 0x1111, 0x0000, 0x0000, 0x4444, 0x0000 },
                { 0x1111, 0x0000, 0x1010, 0xEEEE, 0x0000 },
                { 0x1119, 0x1010, 0x1010, 0xFFFF, 0x2000 },
                { 0x9519, 0xD212, 0x1010, 0xFFFF, 0xA020 }
            }}
        },
        // 2: Hip-Hop / BoomBap (i - iv - VI - V7)
        {
            "Hip-Hop", 90.0f, 0.28f, 16,
            {{ { 0, 4 }, { 5, 4 }, { 8, 3 }, { 7, 2 } }},
            {{
                { 0x0401, 0x1010, 0x0000, 0x5555, 0x0000 },
                { 0x2409, 0x1010, 0x1000, 0x5555, 0x0000 },
                { 0x2689, 0x3010, 0x1000, 0xDDDD, 0x0000 },
                { 0x6689, 0xB250, 0x1010, 0xFFFF, 0x4000 }
            }}
        },
        // 3: Trap / 808 (i - VI - iv - V)
        {
            "Trap", 140.0f, 0.05f, 16,
            {{ { 0, 1 }, { 8, 0 }, { 5, 1 }, { 7, 2 } }},
            {{
                { 0x0101, 0x0100, 0x0100, 0x5555, 0x0000 },
                { 0x2109, 0x0100, 0x0100, 0xFFFF, 0x0800 },
                { 0x6909, 0x0100, 0x0100, 0xFFFF, 0x4820 },
                { 0xE949, 0x4100, 0x0100, 0xFFFF, 0xCA44 }
            }}
        },
        // 4: Lo-Fi / Chill (ii7 - V7 - Imaj7 - vi7)
        {
            "Lo-Fi", 78.0f, 0.22f, 16,
            {{ { 2, 4 }, { 7, 2 }, { 0, 3 }, { 9, 4 } }},
            {{
                { 0x0401, 0x1010, 0x0000, 0x1111, 0x0000 },
                { 0x2401, 0x1010, 0x0000, 0x5555, 0x0000 },
                { 0x2481, 0x1210, 0x1000, 0x5D55, 0x0000 },
                { 0x6489, 0x1290, 0x1010, 0xDDDD, 0x0000 }
            }}
        },
        // 5: Afro / Latin (i - IV7 - VII - III)
        {
            "Afro", 116.0f, 0.14f, 16,
            {{ { 0, 4 }, { 5, 2 }, { 10, 0 }, { 3, 3 } }},
            {{
                { 0x0841, 0x0408, 0x0000, 0x5555, 0x0000 },
                { 0x4849, 0x2408, 0x1000, 0xD5D5, 0x0000 },
                { 0x4949, 0x2488, 0x1010, 0xFFFF, 0x0000 },
                { 0xC949, 0x6498, 0x1010, 0xFFFF, 0x2200 }
            }}
        }
    }};

    const int safe = (idx < 0) ? 0 : (idx >= kNumStyles ? kNumStyles - 1 : idx);
    return kStyles[static_cast<size_t>(safe)];
}

} // namespace mimo::dsp::styles
