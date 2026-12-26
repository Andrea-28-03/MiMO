#pragma once

#include "MusicStyleGrammar.h"
#include <juce_core/juce_core.h>
#include <array>

namespace mimo::dsp::styles
{

// ============================================================================
// BuddyBandCasiotoneMap — abbina ogni ruolo della Band Buddy allo strumento
// Casiotone / MiMO Sound Bank (ins-cat-XX) piu' adatto, in base allo stile.
// E' solo un punto di partenza: l'utente puo' sempre cambiare timbro o
// sostituire lo strumento. Indici preset = 1-based (manifest index + 1).
// ============================================================================
enum class BandRole { Drummer = 0, Bassist = 1, Piano = 2, Guitarist = 3, Melodist = 4 };
static constexpr int kNumBandRoles = 5;

struct BandCasiotonePreset
{
    int categoryId = 1;
    int localPreset1Based = 1;
    const char* roleLabel = "";
    float mixerVolume = 0.80f;
    float mixerPan = 0.0f;
};

inline const char* getBandRoleLabel(BandRole r) noexcept
{
    static constexpr const char* kLbl[kNumBandRoles] = { "Band Drums", "Band Bass", "Band Keys", "Band Guitar", "Band Lead" };
    return kLbl[static_cast<int>(r)];
}

inline const char* getBandRoleBuddyCatalogId(BandRole r) noexcept
{
    static constexpr const char* kIds[kNumBandRoles] = { "buddy-drummer", "buddy-bass", "buddy-piano", "buddy-guitar", "buddy-melody" };
    return kIds[static_cast<int>(r)];
}

// Gain staging bilanciato di partenza per il Song Mixer
inline void getBandRoleMix(BandRole r, float& vol, float& pan) noexcept
{
    static constexpr float kVol[kNumBandRoles] = { 0.85f, 0.80f, 0.72f, 0.68f, 0.76f };
    static constexpr float kPan[kNumBandRoles] = { 0.00f, 0.00f, -0.22f, 0.25f, 0.08f };
    vol = kVol[static_cast<int>(r)];
    pan = kPan[static_cast<int>(r)];
}

// { catId, preset } per ruolo [Drum, Bass, Piano, Guitar, Melody]
struct StyleTimbreRow { int cat[kNumBandRoles]; int preset[kNumBandRoles]; };

inline const StyleTimbreRow& getStyleTimbreRowBuiltin(int builtinIdx) noexcept
{
    static constexpr StyleTimbreRow kRows[10] = {
        /* 0 House   */ { { 12, 6, 2, 5, 10 }, { 3, 5, 4, 2, 7 } },
        /* 1 Techno  */ { { 12, 6, 2, 5, 10 }, { 3, 6, 3, 3, 1 } },
        /* 2 Hip-Hop */ { { 12, 6, 2, 5,  8 }, { 2, 7, 8, 1, 1 } },
        /* 3 Trap    */ { { 12, 6, 1, 5, 10 }, { 2, 7, 8, 1, 3 } },
        /* 4 Lo-Fi   */ { { 12, 6, 2, 5,  3 }, { 5, 3, 8, 2, 3 } },
        /* 5 Afro    */ { { 12, 6, 1, 5,  9 }, { 8, 3, 3, 2, 4 } },
        /* 6 Pop     */ { { 12, 6, 1, 5, 10 }, { 1, 3, 1, 2, 2 } },
        /* 7 Funk    */ { { 12, 6, 2, 5,  8 }, { 1, 4, 3, 2, 2 } },
        /* 8 Jazz    */ { { 12, 6, 1, 5,  8 }, { 5, 1, 4, 2, 1 } },
        /* 9 Ambient */ { { 12, 6, 11, 5, 11 }, { 5, 6, 2, 4, 3 } },
    };
    return kRows[juce::jlimit(0, 9, builtinIdx)];
}

// Fallback per stili custom/futuri: deduce lo stile base dal nome
inline int resolveBuiltinStyleForTimbre(int styleIdx) noexcept
{
    if (styleIdx >= 0 && styleIdx < 10)
        return styleIdx;

    const juce::String n = juce::String(getStyleDescriptor(styleIdx).name).toLowerCase();
    static constexpr const char* kKeys[10] = { "house", "techno", "hip", "trap", "lo-fi", "afro", "pop", "funk", "jazz", "ambient" };
    for (int i = 0; i < 10; ++i)
        if (n.contains(kKeys[i]))
            return i;
    if (n.contains("lofi")) return 4;
    if (n.contains("latin")) return 5;
    if (n.contains("cinema")) return 9;
    if (n.contains("soul")) return 8;
    return 6; // Pop come default neutro
}

inline BandCasiotonePreset getBandCasiotonePreset(int styleIdx, BandRole role) noexcept
{
    const auto& row = getStyleTimbreRowBuiltin(resolveBuiltinStyleForTimbre(styleIdx));
    BandCasiotonePreset p;
    const int r = static_cast<int>(role);
    p.categoryId = row.cat[r];
    p.localPreset1Based = row.preset[r];
    p.roleLabel = getBandRoleLabel(role);
    getBandRoleMix(role, p.mixerVolume, p.mixerPan);
    return p;
}

inline juce::String getCatalogIdForCategory(int catId)
{
    return "ins-cat-" + juce::String(juce::jlimit(1, 99, catId)).paddedLeft('0', 2);
}

} // namespace mimo::dsp::styles
