#pragma once

#include "MusicStyleGrammar.h"
#include <array>
#include <cstdint>
#include <algorithm>

namespace mimo::dsp::styles
{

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

static constexpr int kNumStyles = 10;

inline const MusicStyleDef& getStyleDef(int idx) noexcept
{
    static const std::array<MusicStyleDef, kNumStyles> kCompatStyles = []()
    {
        std::array<MusicStyleDef, kNumStyles> arr {};
        for (int s = 0; s < kNumStyles; ++s)
        {
            const auto& d = StyleRegistry::instance().get(s);
            auto& out = arr[static_cast<size_t>(s)];
            out.name = d.name.c_str();
            out.defaultBpm = d.defaultBpm;
            out.defaultSwing = d.defaultSwing;
            out.defaultSteps = d.defaultSteps;
            out.progression = d.progressions[0];
            for (int lv = 0; lv < 4; ++lv)
            {
                const auto& dl = d.drumLevels[static_cast<size_t>(lv)];
                out.drumLevels[static_cast<size_t>(lv)] = {
                    dl.kickMask, dl.snareMask, dl.clapMask, dl.hatMask, dl.hatRollMask
                };
            }
        }
        return arr;
    }();

    const int safe = (idx < 0) ? 0 : (idx >= kNumStyles ? kNumStyles - 1 : idx);
    return kCompatStyles[static_cast<size_t>(safe)];
}

} // namespace mimo::dsp::styles
