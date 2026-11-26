#pragma once

#include "CT200SoundBank.h"
#include <array>
#include <cstring>
#include <cctype>

namespace mimo::dsp::ct200
{

// ============================================================================
// Profili Timbrici Dedicati per i 412 Timbri Casio Casiotone CT-S200
// Ogni strumento riceve un modello di sintesi coerente col proprio nome e timbro
// reale (Piani, Clavi, Bells, Organi/Fisarmoniche, Chitarre, Bassi, Archi/Cori,
// Fiati ad ancia/legni/flauti, Ottoni, Etnici/Indiani, GM SFX e Dance Voices).
// Zero allocazioni heap sul thread audio: lookup O(1) in tabella statica.
// ============================================================================
enum class ToneVoiceModel : uint8_t
{
    AcousticGrand = 0,
    BrightPiano,
    HonkyTonkPiano,
    OctaveStringsPiano,
    Harpsichord,
    Clavinet,
    RhodesTineFM,
    WurlitzerReed,
    MusicBoxTine,
    Vibraphone,
    MarimbaWood,
    XylophoneSharp,
    Glockenspiel,
    TubularBell,
    DulcimerHammer,
    DrawbarOrgan,
    PercussiveOrgan,
    RockRotaryOrgan,
    ChurchPipeOrgan,
    AccordionReed,
    HarmonicaReed,
    AcousticNylonGuitar,
    Steel12StrGuitar,
    CleanJazzGuitar,
    MutedPalmGuitar,
    OverdriveDistGuitar,
    UprightAcousticBass,
    FingerPickBass,
    SlapPopBass,
    SynthAcidBass,
    BowedSoloString,
    PizzicatoString,
    OrchestralHarp,
    TimpaniKettle,
    EnsembleStringsPad,
    ChoirFormant,
    OrchestraHitStab,
    BrassHorn,
    MutedTrumpet,
    SaxophoneReed,
    ClarinetHollow,
    AiryFlutePipe,
    LeadSynthCustom,
    SynthPadAtmospheric,
    SitarSympathetic,
    TablaMembrane,
    BagpipeDrone,
    BanjoKotoKalimba,
    SteelDrumPan,
    DanceWobbleBass,
    DanceSubDrop808,
    DanceFxRiser,
    GmPitchedNoiseSfx,
    DrumKitVoice
};

struct ToneVoiceProfile
{
    ToneVoiceModel model = ToneVoiceModel::AcousticGrand;

    // Inviluppo naturale strumento
    float attackSec = 0.004f;
    float decaySec = 1.40f;
    float sustainLevel = 0.0f;
    float releaseSec = 0.35f;

    // Filtro ZDF & risonanza base
    float defaultCutoffHz = 4200.0f;
    float defaultResonance = 0.90f;
    float defaultMorph = 0.25f;
    float envFilterDepthHz = 1200.0f;
    float envFilterDecaySec = 0.14f;

    // Detuning / modulazioni / formanti / carattere timbrico
    float detuneCents = 0.0f;       // Scostamento voci secondarie (HonkyTonk, Chorus, Ensemble)
    float vibratoHz = 0.0f;
    float vibratoDepthSemis = 0.0f; // 0 = off
    float tremoloHz = 0.0f;
    float tremoloDepth = 0.0f;      // 0..1 AM/pan depth
    float noiseMix = 0.0f;          // Soffio flauto/clarinetto, arco, rullante chiff
    float saturation = 0.0f;        // Calore valvolare / overdrive / jawari
    float subMix = 0.0f;            // Livello sub-ottava (-12 st)
    float octaveMix = 0.0f;         // Livello +12 st o strato extra
    float pitchEnvSemis = 0.0f;     // Pitch bend iniziale (Timpani, Tabla, Koto, Laser, SubDrop)
    float pitchEnvDecaySec = 0.05f;

    float formant1Hz = 0.0f;        // Formante primaria (Choir, Sax, Muted, Accordion, Harmonica)
    float formant2Hz = 0.0f;        // Formante secondaria
    float formantQ = 2.4f;

    // Variante interna del modello (es. subtype per Leads/Pads/GM SFX/Ethnic/Pipes)
    uint8_t variant = 0;
    // Intervalli extra in semitoni per accordi / stabs (0 = disattivato)
    int8_t chordSemi1 = 0;
    int8_t chordSemi2 = 0;
    int8_t chordSemi3 = 0;
};

namespace detail
{
inline bool containsIC(const char* haystack, const char* needle) noexcept
{
    if (haystack == nullptr || needle == nullptr || *needle == '\0')
        return false;
    const size_t nLen = std::strlen(needle);
    for (size_t i = 0; haystack[i] != '\0'; ++i)
    {
        size_t j = 0;
        while (j < nLen && haystack[i + j] != '\0')
        {
            const unsigned char c1 = static_cast<unsigned char>(haystack[i + j]);
            const unsigned char c2 = static_cast<unsigned char>(needle[j]);
            if (std::tolower(c1) != std::tolower(c2))
                break;
            ++j;
        }
        if (j == nLen)
            return true;
    }
    return false;
}

inline ToneVoiceProfile buildBaseFromGmProgram(int prog, const char* name) noexcept
{
    ToneVoiceProfile p {};
    const int gm = std::clamp(prog, 0, 127);

    // 0..7 Piano
    if (gm <= 7)
    {
        if (gm == 3) // Honky-Tonk
        {
            p.model = ToneVoiceModel::HonkyTonkPiano;
            p.attackSec = 0.003f; p.decaySec = 1.35f; p.sustainLevel = 0.0f; p.releaseSec = 0.30f;
            p.defaultCutoffHz = 5200.0f; p.detuneCents = 15.0f; p.defaultMorph = 0.38f;
        }
        else if (gm == 6 || gm == 7) // Harpsichord / Clavi
        {
            if (gm == 7)
            {
                p.model = ToneVoiceModel::Clavinet;
                p.attackSec = 0.002f; p.decaySec = 0.42f; p.sustainLevel = 0.04f; p.releaseSec = 0.14f;
                p.defaultCutoffHz = 3600.0f; p.defaultResonance = 2.6f; p.envFilterDepthHz = 2800.0f; p.envFilterDecaySec = 0.09f;
                p.saturation = 0.25f; p.defaultMorph = 0.72f;
            }
            else
            {
                p.model = ToneVoiceModel::Harpsichord;
                p.attackSec = 0.002f; p.decaySec = 0.85f; p.sustainLevel = 0.02f; p.releaseSec = 0.18f;
                p.defaultCutoffHz = 6800.0f; p.defaultResonance = 1.4f; p.defaultMorph = 0.62f;
            }
        }
        else if (gm == 4 || gm == 5) // E.Piano 1 / 2
        {
            p.model = ToneVoiceModel::RhodesTineFM;
            p.attackSec = 0.003f; p.decaySec = 1.55f; p.sustainLevel = 0.06f; p.releaseSec = 0.38f;
            p.defaultCutoffHz = gm == 5 ? 5800.0f : 3800.0f;
            p.detuneCents = gm == 5 ? 6.5f : 0.0f;
            p.variant = static_cast<uint8_t>(gm == 5 ? 1 : 0);
            p.defaultMorph = 0.30f;
        }
        else if (gm == 1 || gm == 2) // Bright / Electric Grand
        {
            p.model = ToneVoiceModel::BrightPiano;
            p.attackSec = 0.003f; p.decaySec = 1.45f; p.sustainLevel = 0.03f; p.releaseSec = 0.34f;
            p.defaultCutoffHz = 6200.0f; p.defaultMorph = 0.32f; p.detuneCents = gm == 2 ? 4.0f : 0.0f;
        }
        else
        {
            p.model = ToneVoiceModel::AcousticGrand;
            p.attackSec = 0.004f; p.decaySec = 1.75f; p.sustainLevel = 0.04f; p.releaseSec = 0.42f;
            p.defaultCutoffHz = 4100.0f; p.defaultMorph = 0.18f;
        }
        return p;
    }

    // 8..15 Chromatic Percussion
    if (gm <= 15)
    {
        p.sustainLevel = 0.0f;
        if (gm == 8) { p.model = ToneVoiceModel::MusicBoxTine; p.variant = 1; p.attackSec = 0.002f; p.decaySec = 0.72f; p.releaseSec = 0.28f; p.defaultCutoffHz = 6200.0f; } // Celesta
        else if (gm == 9) { p.model = ToneVoiceModel::Glockenspiel; p.attackSec = 0.002f; p.decaySec = 1.15f; p.releaseSec = 0.40f; p.defaultCutoffHz = 11000.0f; }
        else if (gm == 10) { p.model = ToneVoiceModel::MusicBoxTine; p.variant = 0; p.attackSec = 0.002f; p.decaySec = 0.62f; p.releaseSec = 0.24f; p.defaultCutoffHz = 8600.0f; }
        else if (gm == 11) { p.model = ToneVoiceModel::Vibraphone; p.attackSec = 0.004f; p.decaySec = 1.75f; p.releaseSec = 0.55f; p.defaultCutoffHz = 5200.0f; p.tremoloHz = 4.6f; p.tremoloDepth = 0.52f; }
        else if (gm == 12) { p.model = ToneVoiceModel::MarimbaWood; p.attackSec = 0.002f; p.decaySec = 0.44f; p.releaseSec = 0.16f; p.defaultCutoffHz = 2800.0f; }
        else if (gm == 13) { p.model = ToneVoiceModel::XylophoneSharp; p.attackSec = 0.002f; p.decaySec = 0.24f; p.releaseSec = 0.10f; p.defaultCutoffHz = 6400.0f; }
        else if (gm == 14) { p.model = ToneVoiceModel::TubularBell; p.attackSec = 0.003f; p.decaySec = 2.60f; p.releaseSec = 0.90f; p.defaultCutoffHz = 8800.0f; }
        else { p.model = ToneVoiceModel::DulcimerHammer; p.attackSec = 0.002f; p.decaySec = 1.10f; p.releaseSec = 0.35f; p.defaultCutoffHz = 7200.0f; }
        return p;
    }

    // 16..23 Organ / Accordion / Harmonica
    if (gm <= 23)
    {
        p.attackSec = 0.008f; p.decaySec = 0.35f; p.sustainLevel = 0.92f; p.releaseSec = 0.16f;
        if (gm == 17) { p.model = ToneVoiceModel::PercussiveOrgan; p.defaultCutoffHz = 5600.0f; }
        else if (gm == 18) { p.model = ToneVoiceModel::RockRotaryOrgan; p.defaultCutoffHz = 6200.0f; p.saturation = 0.65f; p.tremoloHz = 6.2f; p.tremoloDepth = 0.45f; p.detuneCents = 8.0f; }
        else if (gm == 19 || gm == 20) { p.model = ToneVoiceModel::ChurchPipeOrgan; p.attackSec = 0.042f; p.releaseSec = 0.52f; p.defaultCutoffHz = gm == 19 ? 5400.0f : 3800.0f; p.detuneCents = 7.0f; p.noiseMix = 0.14f; p.variant = static_cast<uint8_t>(gm == 20 ? 1 : 0); }
        else if (gm == 21 || gm == 23) { p.model = ToneVoiceModel::AccordionReed; p.attackSec = 0.018f; p.releaseSec = 0.22f; p.defaultCutoffHz = 4400.0f; p.detuneCents = (gm == 23 ? 6.0f : 11.5f); p.formant1Hz = 780.0f; p.formant2Hz = 2050.0f; p.formantQ = 1.9f; }
        else if (gm == 22) { p.model = ToneVoiceModel::HarmonicaReed; p.attackSec = 0.014f; p.releaseSec = 0.18f; p.defaultCutoffHz = 4200.0f; p.formant1Hz = 1150.0f; p.formant2Hz = 2400.0f; p.formantQ = 2.6f; p.vibratoHz = 5.8f; p.vibratoDepthSemis = 0.18f; p.saturation = 0.22f; }
        else { p.model = ToneVoiceModel::DrawbarOrgan; p.defaultCutoffHz = 4800.0f; p.tremoloHz = 3.2f; p.tremoloDepth = 0.18f; }
        return p;
    }

    // 24..31 Guitar
    if (gm <= 31)
    {
        p.attackSec = 0.002f; p.sustainLevel = 0.0f; p.releaseSec = 0.25f;
        if (gm == 24) { p.model = ToneVoiceModel::AcousticNylonGuitar; p.decaySec = 1.15f; p.defaultCutoffHz = 2900.0f; p.defaultMorph = 0.24f; }
        else if (gm == 25) { p.model = ToneVoiceModel::Steel12StrGuitar; p.decaySec = 1.35f; p.defaultCutoffHz = 6200.0f; p.defaultMorph = 0.56f; }
        else if (gm == 26 || gm == 27) { p.model = ToneVoiceModel::CleanJazzGuitar; p.decaySec = 1.30f; p.defaultCutoffHz = gm == 26 ? 2200.0f : 4800.0f; p.variant = static_cast<uint8_t>(gm == 27 ? 1 : 0); }
        else if (gm == 28) { p.model = ToneVoiceModel::MutedPalmGuitar; p.decaySec = 0.22f; p.releaseSec = 0.08f; p.defaultCutoffHz = 1900.0f; }
        else if (gm == 29 || gm == 30) { p.model = ToneVoiceModel::OverdriveDistGuitar; p.sustainLevel = 0.38f; p.decaySec = 1.45f; p.releaseSec = 0.28f; p.defaultCutoffHz = 3600.0f; p.saturation = (gm == 30 ? 0.92f : 0.62f); p.variant = static_cast<uint8_t>(gm == 30 ? 1 : 0); }
        else { p.model = ToneVoiceModel::Steel12StrGuitar; p.variant = 2; p.decaySec = 1.50f; p.defaultCutoffHz = 7400.0f; } // Harmonics
        return p;
    }

    // 32..39 Bass
    if (gm <= 39)
    {
        p.attackSec = 0.003f; p.releaseSec = 0.18f;
        if (gm == 32) { p.model = ToneVoiceModel::UprightAcousticBass; p.decaySec = 0.65f; p.sustainLevel = 0.08f; p.defaultCutoffHz = 620.0f; p.defaultResonance = 1.1f; }
        else if (gm == 33 || gm == 34 || gm == 35)
        {
            p.model = ToneVoiceModel::FingerPickBass;
            p.variant = static_cast<uint8_t>(gm - 33); // 0=finger, 1=pick, 2=fretless
            p.decaySec = gm == 35 ? 0.85f : 0.70f;
            p.sustainLevel = 0.25f;
            p.defaultCutoffHz = (gm == 34 ? 1900.0f : (gm == 35 ? 1250.0f : 980.0f));
            p.defaultResonance = gm == 35 ? 2.4f : 1.3f;
            if (gm == 35) { p.pitchEnvSemis = -0.7f; p.pitchEnvDecaySec = 0.05f; p.vibratoHz = 4.8f; p.vibratoDepthSemis = 0.14f; }
        }
        else if (gm == 36 || gm == 37)
        {
            p.model = ToneVoiceModel::SlapPopBass;
            p.variant = static_cast<uint8_t>(gm - 36);
            p.decaySec = 0.55f; p.sustainLevel = 0.12f; p.defaultCutoffHz = 3200.0f; p.envFilterDepthHz = 2600.0f; p.envFilterDecaySec = 0.075f; p.subMix = 0.55f;
        }
        else
        {
            p.model = ToneVoiceModel::SynthAcidBass;
            p.variant = static_cast<uint8_t>(gm == 39 ? 1 : 0);
            p.decaySec = 0.48f; p.sustainLevel = 0.35f; p.defaultCutoffHz = 1350.0f; p.defaultResonance = gm == 39 ? 4.2f : 2.3f; p.envFilterDepthHz = 2800.0f; p.envFilterDecaySec = 0.13f; p.subMix = 0.55f;
        }
        return p;
    }

    // 40..47 Strings / Harp / Timpani
    if (gm <= 47)
    {
        if (gm <= 44)
        {
            p.model = ToneVoiceModel::BowedSoloString;
            p.variant = static_cast<uint8_t>(gm - 40); // 0=Violin, 1=Viola, 2=Cello, 3=Contrabass, 4=Tremolo
            p.attackSec = 0.068f; p.decaySec = 1.2f; p.sustainLevel = 0.88f; p.releaseSec = 0.38f;
            p.defaultCutoffHz = (gm == 42 ? 2600.0f : (gm == 43 ? 1600.0f : 4400.0f));
            p.vibratoHz = 5.4f; p.vibratoDepthSemis = 0.18f; p.noiseMix = 0.08f;
            if (gm == 44) { p.tremoloHz = 11.5f; p.tremoloDepth = 0.48f; }
            p.formant1Hz = (gm == 40 ? 520.0f : (gm == 41 ? 390.0f : (gm == 42 ? 220.0f : 120.0f)));
            p.formant2Hz = (gm == 40 ? 2350.0f : (gm == 41 ? 1850.0f : (gm == 42 ? 1150.0f : 650.0f)));
        }
        else if (gm == 45)
        {
            p.model = ToneVoiceModel::PizzicatoString;
            p.attackSec = 0.002f; p.decaySec = 0.24f; p.sustainLevel = 0.0f; p.releaseSec = 0.10f; p.defaultCutoffHz = 2800.0f;
        }
        else if (gm == 46)
        {
            p.model = ToneVoiceModel::OrchestralHarp;
            p.attackSec = 0.003f; p.decaySec = 1.65f; p.sustainLevel = 0.0f; p.releaseSec = 0.45f; p.defaultCutoffHz = 5600.0f;
        }
        else
        {
            p.model = ToneVoiceModel::TimpaniKettle;
            p.attackSec = 0.003f; p.decaySec = 0.92f; p.sustainLevel = 0.0f; p.releaseSec = 0.28f; p.defaultCutoffHz = 1200.0f;
            p.pitchEnvSemis = 4.8f; p.pitchEnvDecaySec = 0.075f;
        }
        return p;
    }

    // 48..55 Ensemble / Choir / Orch Hit
    if (gm <= 55)
    {
        if (gm >= 48 && gm <= 51)
        {
            p.model = ToneVoiceModel::EnsembleStringsPad;
            p.attackSec = (gm == 49 ? 0.16f : 0.075f); p.decaySec = 1.6f; p.sustainLevel = 0.90f; p.releaseSec = 0.55f;
            p.defaultCutoffHz = gm >= 50 ? 4800.0f : 4200.0f; p.detuneCents = 13.0f; p.variant = static_cast<uint8_t>(gm >= 50 ? 1 : 0);
        }
        else if (gm >= 52 && gm <= 54)
        {
            p.model = ToneVoiceModel::ChoirFormant;
            p.attackSec = 0.09f; p.decaySec = 1.5f; p.sustainLevel = 0.88f; p.releaseSec = 0.52f;
            p.defaultCutoffHz = 3600.0f; p.detuneCents = 10.0f; p.noiseMix = 0.09f; p.vibratoHz = 5.0f; p.vibratoDepthSemis = 0.12f;
            p.variant = static_cast<uint8_t>(gm - 52); // 0=Aah, 1=Ooh, 2=SynthVoice
            p.formant1Hz = (gm == 53 ? 320.0f : (gm == 54 ? 540.0f : 730.0f));
            p.formant2Hz = (gm == 53 ? 860.0f : (gm == 54 ? 1480.0f : 1120.0f));
            p.formantQ = 3.2f;
        }
        else
        {
            p.model = ToneVoiceModel::OrchestraHitStab;
            p.attackSec = 0.004f; p.decaySec = 0.34f; p.sustainLevel = 0.02f; p.releaseSec = 0.18f;
            p.defaultCutoffHz = 6200.0f; p.chordSemi1 = 7; p.chordSemi2 = 12; p.saturation = 0.35f;
        }
        return p;
    }

    // 56..63 Brass
    if (gm <= 63)
    {
        if (gm == 59)
        {
            p.model = ToneVoiceModel::MutedTrumpet;
            p.attackSec = 0.022f; p.decaySec = 0.45f; p.sustainLevel = 0.82f; p.releaseSec = 0.16f;
            p.defaultCutoffHz = 3600.0f; p.formant1Hz = 1950.0f; p.formant2Hz = 2750.0f; p.formantQ = 3.1f; p.vibratoHz = 5.2f; p.vibratoDepthSemis = 0.12f;
        }
        else
        {
            p.model = ToneVoiceModel::BrassHorn;
            p.variant = static_cast<uint8_t>(gm - 56);
            p.attackSec = (gm == 58 ? 0.038f : (gm >= 62 ? 0.018f : 0.026f));
            p.decaySec = 0.65f; p.sustainLevel = 0.84f; p.releaseSec = 0.22f;
            p.defaultCutoffHz = (gm == 58 ? 1150.0f : (gm == 60 ? 1950.0f : (gm >= 62 ? 5200.0f : 4200.0f)));
            p.defaultResonance = 1.65f; p.envFilterDepthHz = (gm == 58 ? 700.0f : 2600.0f); p.envFilterDecaySec = 0.18f;
            p.detuneCents = (gm >= 61 ? 10.5f : 0.0f);
            p.vibratoHz = gm < 61 ? 5.2f : 0.0f; p.vibratoDepthSemis = gm < 61 ? 0.11f : 0.0f;
        }
        return p;
    }

    // 64..79 Reed / Pipe
    if (gm <= 79)
    {
        if (gm <= 70)
        {
            p.model = ToneVoiceModel::SaxophoneReed;
            p.variant = static_cast<uint8_t>(gm - 64); // 0..3 sax, 4..6 oboe/ehorn/bassoon
            p.attackSec = 0.024f; p.decaySec = 0.55f; p.sustainLevel = 0.86f; p.releaseSec = 0.20f;
            p.defaultCutoffHz = (gm == 70 ? 1850.0f : 4400.0f);
            p.formant1Hz = (gm == 64 ? 1550.0f : (gm == 65 ? 1180.0f : (gm == 66 ? 840.0f : (gm == 67 ? 600.0f : (gm == 68 ? 1380.0f : (gm == 69 ? 980.0f : 520.0f))))));
            p.formant2Hz = p.formant1Hz * 2.05f;
            p.formantQ = (gm >= 68 ? 3.4f : 2.3f);
            p.vibratoHz = 5.4f; p.vibratoDepthSemis = 0.14f; p.noiseMix = 0.07f;
        }
        else if (gm == 71)
        {
            p.model = ToneVoiceModel::ClarinetHollow;
            p.attackSec = 0.026f; p.decaySec = 0.45f; p.sustainLevel = 0.88f; p.releaseSec = 0.18f;
            p.defaultCutoffHz = 2350.0f; p.defaultResonance = 1.25f; p.noiseMix = 0.06f; p.vibratoHz = 4.6f; p.vibratoDepthSemis = 0.09f;
        }
        else
        {
            p.model = ToneVoiceModel::AiryFlutePipe;
            p.variant = static_cast<uint8_t>(gm - 72); // 0=Piccolo,1=Flute,2=Recorder,3=PanFlute,4=Bottle,5=Shaku,6=Whistle,7=Ocarina
            p.attackSec = (gm == 77 ? 0.018f : 0.036f); p.decaySec = 0.50f; p.sustainLevel = 0.88f; p.releaseSec = 0.22f;
            p.defaultCutoffHz = (gm == 72 || gm == 78 ? 5800.0f : 3800.0f);
            p.noiseMix = (gm == 77 ? 0.46f : (gm == 75 || gm == 76 ? 0.34f : (gm == 78 || gm == 79 ? 0.04f : 0.18f)));
            p.vibratoHz = 5.2f; p.vibratoDepthSemis = (gm == 77 ? 0.22f : 0.12f);
            if (gm == 77) { p.pitchEnvSemis = -0.45f; p.pitchEnvDecaySec = 0.065f; }
        }
        return p;
    }

    // 80..87 Synth Lead
    if (gm <= 87)
    {
        p.model = ToneVoiceModel::LeadSynthCustom;
        p.variant = static_cast<uint8_t>(gm - 80); // 0=Sq,1=Saw,2=Calliope,3=Chiff,4=Charang,5=Voice,6=Fifths,7=BassLead
        p.attackSec = (gm == 82 || gm == 85 ? 0.024f : 0.005f);
        p.decaySec = 0.70f; p.sustainLevel = 0.84f; p.releaseSec = 0.22f;
        p.defaultCutoffHz = (gm == 80 ? 4800.0f : 7200.0f); p.defaultResonance = 1.9f;
        p.detuneCents = (gm == 81 ? 10.0f : 4.0f);
        if (gm == 82) { p.noiseMix = 0.16f; p.vibratoHz = 6.2f; p.vibratoDepthSemis = 0.16f; }
        else if (gm == 83) { p.noiseMix = 0.32f; }
        else if (gm == 84) { p.saturation = 0.78f; }
        else if (gm == 85) { p.formant1Hz = 680.0f; p.formant2Hz = 1350.0f; p.formantQ = 2.6f; }
        else if (gm == 86) { p.chordSemi1 = 7; }
        else if (gm == 87) { p.subMix = 0.75f; }
        return p;
    }

    // 88..95 Synth Pad
    if (gm <= 95)
    {
        p.model = ToneVoiceModel::SynthPadAtmospheric;
        p.variant = static_cast<uint8_t>(gm - 88); // 0=NewAge,1=Warm,2=Polysynth,3=Choir,4=Bowed,5=Metallic,6=Halo,7=Sweep
        p.attackSec = 0.14f; p.decaySec = 1.80f; p.sustainLevel = 0.88f; p.releaseSec = 0.75f;
        p.defaultCutoffHz = (gm == 89 ? 2200.0f : 3800.0f); p.defaultResonance = (gm == 95 ? 3.2f : 1.3f);
        p.detuneCents = 14.0f;
        return p;
    }

    // 96..103 Synth FX
    if (gm <= 103)
    {
        p.model = ToneVoiceModel::SynthPadAtmospheric;
        p.variant = static_cast<uint8_t>(8 + (gm - 96));
        p.attackSec = (gm == 99 ? 0.08f : 0.04f); p.decaySec = 1.60f; p.sustainLevel = 0.78f; p.releaseSec = 0.65f;
        p.defaultCutoffHz = 5400.0f; p.defaultResonance = 2.4f; p.detuneCents = 11.0f;
        return p;
    }

    // 104..111 Ethnic
    if (gm <= 111)
    {
        if (gm == 104) { p.model = ToneVoiceModel::SitarSympathetic; p.attackSec = 0.002f; p.decaySec = 1.55f; p.sustainLevel = 0.02f; p.releaseSec = 0.38f; p.defaultCutoffHz = 6200.0f; p.saturation = 0.55f; }
        else if (gm == 105) { p.model = ToneVoiceModel::BanjoKotoKalimba; p.variant = 0; p.attackSec = 0.002f; p.decaySec = 0.42f; p.sustainLevel = 0.0f; p.releaseSec = 0.14f; p.defaultCutoffHz = 5200.0f; p.formant1Hz = 1650.0f; }
        else if (gm == 106) { p.model = ToneVoiceModel::BanjoKotoKalimba; p.variant = 1; p.attackSec = 0.002f; p.decaySec = 0.36f; p.sustainLevel = 0.0f; p.releaseSec = 0.12f; p.defaultCutoffHz = 5800.0f; }
        else if (gm == 107) { p.model = ToneVoiceModel::BanjoKotoKalimba; p.variant = 2; p.attackSec = 0.002f; p.decaySec = 1.05f; p.sustainLevel = 0.0f; p.releaseSec = 0.30f; p.defaultCutoffHz = 6400.0f; p.pitchEnvSemis = -0.8f; p.pitchEnvDecaySec = 0.07f; }
        else if (gm == 108) { p.model = ToneVoiceModel::BanjoKotoKalimba; p.variant = 3; p.attackSec = 0.002f; p.decaySec = 0.52f; p.sustainLevel = 0.0f; p.releaseSec = 0.18f; p.defaultCutoffHz = 4600.0f; }
        else if (gm == 109) { p.model = ToneVoiceModel::BagpipeDrone; p.attackSec = 0.028f; p.decaySec = 0.60f; p.sustainLevel = 0.90f; p.releaseSec = 0.20f; p.defaultCutoffHz = 4200.0f; p.formant1Hz = 1480.0f; p.formant2Hz = 2700.0f; p.formantQ = 2.8f; }
        else if (gm == 110) { p.model = ToneVoiceModel::BowedSoloString; p.variant = 5; p.attackSec = 0.032f; p.decaySec = 1.0f; p.sustainLevel = 0.86f; p.releaseSec = 0.25f; p.defaultCutoffHz = 5200.0f; p.vibratoHz = 6.2f; p.vibratoDepthSemis = 0.16f; p.formant1Hz = 560.0f; p.formant2Hz = 2450.0f; }
        else { p.model = ToneVoiceModel::SaxophoneReed; p.variant = 4; p.attackSec = 0.020f; p.decaySec = 0.55f; p.sustainLevel = 0.85f; p.releaseSec = 0.18f; p.defaultCutoffHz = 4800.0f; p.formant1Hz = 1480.0f; p.formant2Hz = 2850.0f; p.formantQ = 3.6f; }
        return p;
    }

    // 112..127 Percussive + SFX
    p.model = ToneVoiceModel::GmPitchedNoiseSfx;
    p.variant = static_cast<uint8_t>(gm - 112);
    p.attackSec = (gm == 119 ? 0.35f : 0.003f);
    p.decaySec = (gm == 115 ? 0.11f : (gm == 124 || gm == 125 || gm == 122 ? 1.40f : 0.65f));
    p.sustainLevel = (gm == 124 || gm == 125 || gm == 122) ? 0.72f : 0.0f;
    p.releaseSec = 0.24f;
    p.defaultCutoffHz = (gm == 116 ? 1400.0f : 7200.0f);
    (void) name;
    return p;
}

inline ToneVoiceProfile classifyToneEntry(const ToneEntry& entry) noexcept
{
    if (entry.isDrumKit)
    {
        ToneVoiceProfile d {};
        d.model = ToneVoiceModel::DrumKitVoice;
        d.variant = static_cast<uint8_t>(std::clamp(entry.toneNumber - 395, 0, 5));
        d.defaultCutoffHz = (d.variant == 2 ? 7800.0f : (d.variant >= 4 ? 10800.0f : 9400.0f));
        d.decaySec = 1.0f;
        d.defaultResonance = 1.0f;
        d.defaultMorph = 0.5f;
        return d;
    }

    // Avvia sempre dalla mappatura GM precisa di base
    ToneVoiceProfile p = buildBaseFromGmProgram(entry.gmProgram, entry.name);
    const char* name = entry.name;

    // ------------------------------------------------------------------------
    // Categoria 17: Dance Music Voices (401..412)
    // ------------------------------------------------------------------------
    if (entry.categoryId == 17 || entry.toneNumber >= 401)
    {
        switch (entry.toneNumber)
        {
            case 401: // D01 EDM Synth Lead
                p.model = ToneVoiceModel::LeadSynthCustom; p.variant = 1;
                p.attackSec = 0.004f; p.decaySec = 0.75f; p.sustainLevel = 0.84f; p.releaseSec = 0.22f;
                p.defaultCutoffHz = 8600.0f; p.detuneCents = 14.0f; p.envFilterDepthHz = 2800.0f; p.saturation = 0.30f;
                return p;
            case 402: // D02 EDM Pluck Synth
                p.model = ToneVoiceModel::LeadSynthCustom; p.variant = 8;
                p.attackSec = 0.002f; p.decaySec = 0.26f; p.sustainLevel = 0.02f; p.releaseSec = 0.14f;
                p.defaultCutoffHz = 2400.0f; p.defaultResonance = 2.0f; p.envFilterDepthHz = 5600.0f; p.envFilterDecaySec = 0.085f; p.detuneCents = 11.0f;
                return p;
            case 403: // D03 EDM Wobble Bass
                p.model = ToneVoiceModel::DanceWobbleBass;
                p.attackSec = 0.004f; p.decaySec = 0.90f; p.sustainLevel = 0.88f; p.releaseSec = 0.18f;
                p.defaultCutoffHz = 2200.0f; p.defaultResonance = 4.2f; p.subMix = 0.80f; p.saturation = 0.45f;
                return p;
            case 404: // D04 EDM Sub Drop
                p.model = ToneVoiceModel::DanceSubDrop808; p.variant = 0;
                p.attackSec = 0.002f; p.decaySec = 1.15f; p.sustainLevel = 0.0f; p.releaseSec = 0.30f;
                p.defaultCutoffHz = 950.0f; p.pitchEnvSemis = 19.0f; p.pitchEnvDecaySec = 0.26f; p.saturation = 0.35f;
                return p;
            case 405: // D05 House Organ
                p.model = ToneVoiceModel::OrchestraHitStab; p.variant = 1;
                p.attackSec = 0.003f; p.decaySec = 0.32f; p.sustainLevel = 0.12f; p.releaseSec = 0.16f;
                p.defaultCutoffHz = 5400.0f; p.chordSemi1 = 3; p.chordSemi2 = 7; p.chordSemi3 = 12;
                return p;
            case 406: // D06 House Chord Stab
                p.model = ToneVoiceModel::OrchestraHitStab; p.variant = 2;
                p.attackSec = 0.003f; p.decaySec = 0.28f; p.sustainLevel = 0.04f; p.releaseSec = 0.14f;
                p.defaultCutoffHz = 4200.0f; p.defaultResonance = 2.4f; p.envFilterDepthHz = 4800.0f; p.envFilterDecaySec = 0.09f;
                p.chordSemi1 = 3; p.chordSemi2 = 7; p.chordSemi3 = 10; p.detuneCents = 9.0f;
                return p;
            case 407: // D07 Hip-Hop Brass Hit
                p.model = ToneVoiceModel::OrchestraHitStab; p.variant = 3;
                p.attackSec = 0.004f; p.decaySec = 0.36f; p.sustainLevel = 0.05f; p.releaseSec = 0.15f;
                p.defaultCutoffHz = 5800.0f; p.chordSemi1 = 7; p.chordSemi2 = 12; p.saturation = 0.45f;
                return p;
            case 408: // D08 Hip-Hop 808 Bass
                p.model = ToneVoiceModel::DanceSubDrop808; p.variant = 1;
                p.attackSec = 0.002f; p.decaySec = 0.95f; p.sustainLevel = 0.20f; p.releaseSec = 0.24f;
                p.defaultCutoffHz = 720.0f; p.pitchEnvSemis = 12.0f; p.pitchEnvDecaySec = 0.045f; p.saturation = 0.58f;
                return p;
            case 409: // D09 Trance Supersaw
            case 410: // D10 Electro/Trance Lead
                p.model = ToneVoiceModel::LeadSynthCustom; p.variant = 9;
                p.attackSec = 0.006f; p.decaySec = 0.85f; p.sustainLevel = 0.88f; p.releaseSec = 0.32f;
                p.defaultCutoffHz = 9600.0f; p.detuneCents = 19.0f; p.octaveMix = 0.35f; p.saturation = 0.20f;
                return p;
            case 411: // D11 Trap Bell Pluck
                p.model = ToneVoiceModel::RhodesTineFM; p.variant = 3;
                p.attackSec = 0.002f; p.decaySec = 0.68f; p.sustainLevel = 0.0f; p.releaseSec = 0.25f;
                p.defaultCutoffHz = 7800.0f; p.detuneCents = 5.0f;
                return p;
            case 412: // D12 Dance FX Riser
            default:
                p.model = ToneVoiceModel::DanceFxRiser;
                p.attackSec = 0.05f; p.decaySec = 1.60f; p.sustainLevel = 0.92f; p.releaseSec = 0.35f;
                p.defaultCutoffHz = 9200.0f; p.defaultResonance = 3.8f; p.noiseMix = 0.45f;
                return p;
        }
    }

    // ------------------------------------------------------------------------
    // Categoria 1..14: Affinamento fine per nome esatto del timbro CT-S200
    // ------------------------------------------------------------------------
    if (entry.categoryId == 1) // PIANO (1..14)
    {
        if (containsIC(name, "Harpsichord") || containsIC(name, "Harpsi"))
        {
            p.model = ToneVoiceModel::Harpsichord;
            p.variant = containsIC(name, "Strings") ? 1 : 0;
            p.attackSec = 0.002f; p.decaySec = 0.90f; p.sustainLevel = (p.variant == 1 ? 0.50f : 0.02f);
            p.defaultCutoffHz = 7200.0f;
        }
        else if (containsIC(name, "Honky"))
        {
            p.model = ToneVoiceModel::HonkyTonkPiano;
            p.detuneCents = 15.0f; p.defaultCutoffHz = 5400.0f;
        }
        else if (containsIC(name, "Octave") || containsIC(name, "Strings"))
        {
            p.model = ToneVoiceModel::OctaveStringsPiano;
            p.variant = containsIC(name, "Strings") ? 1 : 0;
            p.sustainLevel = p.variant == 1 ? 0.58f : 0.05f;
            p.decaySec = 1.85f; p.octaveMix = 0.48f; p.detuneCents = 7.0f; p.defaultCutoffHz = 4800.0f;
        }
        else if (containsIC(name, "Bright") || containsIC(name, "Dance") || containsIC(name, "Rock") || containsIC(name, "Modern"))
        {
            p.model = ToneVoiceModel::BrightPiano;
            p.defaultCutoffHz = 6600.0f; p.decaySec = 1.35f; p.detuneCents = containsIC(name, "Dance") ? 5.0f : 0.0f;
        }
        else
        {
            p.model = ToneVoiceModel::AcousticGrand;
            p.detuneCents = containsIC(name, "Stereo") ? 3.5f : 0.0f;
            p.defaultCutoffHz = 4100.0f; p.decaySec = 1.75f;
        }
        return p;
    }

    if (entry.categoryId == 2) // ELECTRIC PIANO (15..28)
    {
        if (containsIC(name, "Clavi"))
        {
            p.model = ToneVoiceModel::Clavinet;
            p.variant = containsIC(name, "Wah") ? 2 : (containsIC(name, "2") ? 1 : 0);
            p.attackSec = 0.002f; p.decaySec = 0.44f; p.sustainLevel = 0.04f;
            p.defaultCutoffHz = 3600.0f; p.defaultResonance = (p.variant == 2 ? 4.4f : 2.3f);
            p.envFilterDepthHz = 3200.0f; p.envFilterDecaySec = 0.09f; p.saturation = 0.25f;
        }
        else if (containsIC(name, "Wurlitzer") || containsIC(name, "60's"))
        {
            p.model = ToneVoiceModel::WurlitzerReed;
            p.attackSec = 0.003f; p.decaySec = 1.30f; p.sustainLevel = 0.08f; p.defaultCutoffHz = 3600.0f;
            p.saturation = 0.42f; p.vibratoHz = 4.2f; p.vibratoDepthSemis = 0.06f;
        }
        else if (containsIC(name, "Strings") || containsIC(name, "Pad"))
        {
            p.model = ToneVoiceModel::OctaveStringsPiano; p.variant = 2; // EP + Strings
            p.decaySec = 1.95f; p.sustainLevel = 0.62f; p.detuneCents = 8.0f; p.defaultCutoffHz = 4400.0f;
        }
        else
        {
            p.model = ToneVoiceModel::RhodesTineFM;
            p.variant = containsIC(name, "FM") ? 1 : (containsIC(name, "Phaser") ? 2 : 0);
            if (containsIC(name, "Tremolo")) { p.tremoloHz = 5.4f; p.tremoloDepth = 0.56f; }
            if (containsIC(name, "Chorus"))  { p.detuneCents = 9.0f; }
            if (containsIC(name, "Phaser"))  { p.tremoloHz = 0.65f; p.tremoloDepth = 0.45f; p.defaultResonance = 2.4f; }
            p.defaultCutoffHz = containsIC(name, "Soft") ? 2700.0f : (containsIC(name, "FM") ? 6400.0f : 4200.0f);
        }
        return p;
    }

    if (entry.categoryId == 3) // CHROMATIC PERC (29..42)
    {
        if (containsIC(name, "Tubular") || containsIC(name, "Bell")) { p.model = ToneVoiceModel::TubularBell; p.decaySec = 2.65f; p.defaultCutoffHz = 9000.0f; }
        else if (containsIC(name, "Glock")) { p.model = ToneVoiceModel::Glockenspiel; p.decaySec = 1.20f; p.defaultCutoffHz = 11200.0f; }
        else if (containsIC(name, "Music Box")) { p.model = ToneVoiceModel::MusicBoxTine; p.variant = 0; p.decaySec = 0.62f; p.defaultCutoffHz = 8600.0f; }
        else if (containsIC(name, "Celesta")) { p.model = ToneVoiceModel::MusicBoxTine; p.variant = 1; p.decaySec = 0.78f; p.defaultCutoffHz = 6200.0f; }
        else if (containsIC(name, "Vibraphone") || containsIC(name, "Vibe")) { p.model = ToneVoiceModel::Vibraphone; p.decaySec = 1.80f; p.tremoloHz = containsIC(name, "Soft") ? 3.5f : 4.8f; p.tremoloDepth = 0.55f; p.defaultCutoffHz = 5200.0f; }
        else if (containsIC(name, "Marimba")) { p.model = ToneVoiceModel::MarimbaWood; p.decaySec = 0.44f; p.defaultCutoffHz = 2800.0f; }
        else if (containsIC(name, "Xylophone")) { p.model = ToneVoiceModel::XylophoneSharp; p.decaySec = 0.24f; p.defaultCutoffHz = 6600.0f; }
        else if (containsIC(name, "Dulcimer") || containsIC(name, "Steel")) { p.model = ToneVoiceModel::DulcimerHammer; p.decaySec = 1.15f; p.defaultCutoffHz = 7400.0f; }
        return p;
    }

    if (entry.categoryId == 4) // ORGAN (43..64)
    {
        if (containsIC(name, "Accordion") || containsIC(name, "Bandoneon") || containsIC(name, "Musette"))
        {
            p.model = ToneVoiceModel::AccordionReed;
            p.detuneCents = containsIC(name, "Musette") ? 14.5f : (containsIC(name, "Tango") || containsIC(name, "Bandoneon") ? 6.5f : 11.0f);
            p.formant1Hz = 780.0f; p.formant2Hz = 2050.0f; p.formantQ = 1.9f;
            p.attackSec = 0.016f; p.sustainLevel = 0.90f; p.defaultCutoffHz = 4500.0f;
        }
        else if (containsIC(name, "Harmonica"))
        {
            p.model = ToneVoiceModel::HarmonicaReed;
            p.formant1Hz = 1150.0f; p.formant2Hz = 2400.0f; p.formantQ = 2.6f;
            p.vibratoHz = 5.8f; p.vibratoDepthSemis = 0.18f; p.saturation = 0.24f; p.defaultCutoffHz = 4200.0f;
        }
        else if (containsIC(name, "Church") || containsIC(name, "Pipe") || containsIC(name, "Chapel") || containsIC(name, "Reed"))
        {
            p.model = ToneVoiceModel::ChurchPipeOrgan;
            p.attackSec = 0.042f; p.releaseSec = 0.55f; p.detuneCents = 7.0f; p.noiseMix = 0.14f;
            p.variant = containsIC(name, "Reed") ? 1 : 0; p.defaultCutoffHz = containsIC(name, "Soft") ? 3600.0f : 5600.0f;
        }
        else if (containsIC(name, "Rock") || containsIC(name, "70's") || containsIC(name, "Drive") || containsIC(name, "Rotary"))
        {
            p.model = ToneVoiceModel::RockRotaryOrgan;
            p.saturation = 0.68f; p.tremoloHz = 6.2f; p.tremoloDepth = 0.45f; p.detuneCents = 8.0f; p.defaultCutoffHz = 6200.0f;
        }
        else if (containsIC(name, "Perc") || containsIC(name, "Click"))
        {
            p.model = ToneVoiceModel::PercussiveOrgan;
            p.defaultCutoffHz = 5600.0f;
        }
        else
        {
            p.model = ToneVoiceModel::DrawbarOrgan;
            p.tremoloHz = 3.2f; p.tremoloDepth = 0.20f; p.defaultCutoffHz = 4800.0f;
        }
        return p;
    }

    if (entry.categoryId == 5) // GUITAR (65..78)
    {
        if (containsIC(name, "Nylon")) { p.model = ToneVoiceModel::AcousticNylonGuitar; p.decaySec = 1.15f; p.defaultCutoffHz = 2900.0f; }
        else if (containsIC(name, "Muted")) { p.model = ToneVoiceModel::MutedPalmGuitar; p.decaySec = 0.22f; p.releaseSec = 0.08f; p.defaultCutoffHz = 1900.0f; }
        else if (containsIC(name, "Overdrive") || containsIC(name, "Dist") || containsIC(name, "Crunch") || containsIC(name, "Feedback"))
        {
            p.model = ToneVoiceModel::OverdriveDistGuitar;
            p.sustainLevel = 0.42f; p.decaySec = 1.50f;
            p.saturation = containsIC(name, "Overdrive") || containsIC(name, "Crunch") ? 0.65f : 0.94f;
            p.variant = containsIC(name, "Feedback") ? 2 : (containsIC(name, "Bass") ? 3 : 1);
            if (p.variant == 3) p.subMix = 0.72f;
            p.defaultCutoffHz = 3800.0f;
        }
        else if (containsIC(name, "Jazz") || containsIC(name, "Clean") || containsIC(name, "Chorus"))
        {
            p.model = ToneVoiceModel::CleanJazzGuitar;
            p.variant = containsIC(name, "Jazz") ? 0 : (containsIC(name, "Chorus") ? 2 : 1);
            p.defaultCutoffHz = containsIC(name, "Jazz") ? 2200.0f : 4800.0f;
            if (p.variant == 2) p.detuneCents = 8.0f;
        }
        else
        {
            p.model = ToneVoiceModel::Steel12StrGuitar;
            p.variant = containsIC(name, "12") ? 1 : (containsIC(name, "Harm") ? 2 : 0);
            p.defaultCutoffHz = 6400.0f; p.decaySec = 1.38f;
        }
        return p;
    }

    if (entry.categoryId == 6) // BASS (79..88)
    {
        if (containsIC(name, "Acoustic") || containsIC(name, "Wood")) { p.model = ToneVoiceModel::UprightAcousticBass; p.defaultCutoffHz = 620.0f; p.decaySec = 0.65f; p.sustainLevel = 0.08f; }
        else if (containsIC(name, "Slap")) { p.model = ToneVoiceModel::SlapPopBass; p.variant = containsIC(name, "2") ? 1 : 0; p.defaultCutoffHz = 3200.0f; p.envFilterDepthHz = 2600.0f; p.envFilterDecaySec = 0.075f; p.subMix = 0.55f; }
        else if (containsIC(name, "Acid") || containsIC(name, "Reso")) { p.model = ToneVoiceModel::SynthAcidBass; p.variant = 1; p.defaultCutoffHz = 1100.0f; p.defaultResonance = 4.8f; p.envFilterDepthHz = 3200.0f; p.envFilterDecaySec = 0.12f; p.subMix = 0.45f; p.saturation = 0.35f; }
        else if (containsIC(name, "Synth") || containsIC(name, "Saw") || containsIC(name, "Dance")) { p.model = ToneVoiceModel::SynthAcidBass; p.variant = 0; p.defaultCutoffHz = 1400.0f; p.defaultResonance = 2.2f; p.envFilterDepthHz = 2400.0f; p.envFilterDecaySec = 0.14f; p.subMix = 0.65f; }
        else if (containsIC(name, "Fretless")) { p.model = ToneVoiceModel::FingerPickBass; p.variant = 2; p.defaultCutoffHz = 1250.0f; p.defaultResonance = 2.4f; p.pitchEnvSemis = -0.7f; p.pitchEnvDecaySec = 0.05f; p.vibratoHz = 4.8f; p.vibratoDepthSemis = 0.14f; }
        else if (containsIC(name, "Pick")) { p.model = ToneVoiceModel::FingerPickBass; p.variant = 1; p.defaultCutoffHz = 1950.0f; p.defaultResonance = 1.4f; }
        else { p.model = ToneVoiceModel::FingerPickBass; p.variant = 0; p.defaultCutoffHz = 950.0f; p.defaultResonance = 1.2f; }
        return p;
    }

    if (entry.categoryId == 7 || entry.categoryId == 8) // STR/ORCHESTRA & ENSEMBLE (89..120)
    {
        if (containsIC(name, "Timpani")) { p.model = ToneVoiceModel::TimpaniKettle; p.attackSec = 0.003f; p.decaySec = 0.92f; p.sustainLevel = 0.0f; p.defaultCutoffHz = 1200.0f; p.pitchEnvSemis = 4.8f; p.pitchEnvDecaySec = 0.075f; }
        else if (containsIC(name, "Pizz")) { p.model = ToneVoiceModel::PizzicatoString; p.attackSec = 0.002f; p.decaySec = 0.24f; p.sustainLevel = 0.0f; p.defaultCutoffHz = 2800.0f; }
        else if (containsIC(name, "Harp")) { p.model = ToneVoiceModel::OrchestralHarp; p.attackSec = 0.003f; p.decaySec = 1.65f; p.sustainLevel = 0.0f; p.defaultCutoffHz = 5600.0f; }
        else if (containsIC(name, "Hit")) { p.model = ToneVoiceModel::OrchestraHitStab; p.attackSec = 0.004f; p.decaySec = 0.34f; p.sustainLevel = 0.02f; p.chordSemi1 = 7; p.chordSemi2 = 12; p.saturation = 0.38f; p.defaultCutoffHz = 6200.0f; }
        else if (containsIC(name, "Choir") || containsIC(name, "Voice") || containsIC(name, "Vocal") || containsIC(name, "Ooh") || containsIC(name, "Aah"))
        {
            p.model = ToneVoiceModel::ChoirFormant;
            p.variant = containsIC(name, "Ooh") ? 1 : (containsIC(name, "Synth") ? 2 : 0);
            p.formant1Hz = (p.variant == 1 ? 320.0f : (p.variant == 2 ? 540.0f : 730.0f));
            p.formant2Hz = (p.variant == 1 ? 860.0f : (p.variant == 2 ? 1480.0f : 1120.0f));
            p.formantQ = 3.2f; p.attackSec = 0.09f; p.sustainLevel = 0.88f; p.releaseSec = 0.52f;
            p.detuneCents = 10.0f; p.noiseMix = 0.09f; p.vibratoHz = 5.0f; p.vibratoDepthSemis = 0.12f; p.defaultCutoffHz = 3600.0f;
        }
        else if (containsIC(name, "Violin") || containsIC(name, "Viola") || containsIC(name, "Cello") || containsIC(name, "Contra") || containsIC(name, "Tremolo"))
        {
            p.model = ToneVoiceModel::BowedSoloString;
            p.variant = containsIC(name, "Tremolo") ? 4 : (containsIC(name, "Cello") ? 2 : (containsIC(name, "Contra") ? 3 : (containsIC(name, "Viola") ? 1 : 0)));
            p.attackSec = containsIC(name, "Slow") ? 0.14f : 0.068f; p.sustainLevel = 0.88f; p.releaseSec = 0.38f;
            p.vibratoHz = 5.4f; p.vibratoDepthSemis = 0.18f; p.noiseMix = 0.08f;
            if (p.variant == 4) { p.tremoloHz = 11.5f; p.tremoloDepth = 0.48f; }
            p.formant1Hz = (p.variant == 0 ? 520.0f : (p.variant == 1 ? 390.0f : (p.variant == 2 ? 220.0f : 120.0f)));
            p.formant2Hz = p.formant1Hz * 4.5f;
            p.defaultCutoffHz = (p.variant == 2 ? 2600.0f : (p.variant == 3 ? 1600.0f : 4400.0f));
        }
        else
        {
            p.model = ToneVoiceModel::EnsembleStringsPad;
            p.attackSec = containsIC(name, "Slow") || containsIC(name, "Warm") ? 0.15f : 0.072f;
            p.sustainLevel = 0.90f; p.releaseSec = 0.56f; p.detuneCents = 13.5f;
            p.octaveMix = containsIC(name, "Oct") ? 0.45f : 0.0f;
            p.defaultCutoffHz = containsIC(name, "Warm") ? 3100.0f : 4500.0f;
        }
        return p;
    }

    if (entry.categoryId == 9) // BRASS (121..140)
    {
        if (containsIC(name, "Muted"))
        {
            p.model = ToneVoiceModel::MutedTrumpet;
            p.formant1Hz = 1950.0f; p.formant2Hz = 2750.0f; p.formantQ = 3.1f; p.defaultCutoffHz = 3600.0f;
            p.attackSec = 0.022f; p.sustainLevel = 0.82f; p.vibratoHz = 5.2f; p.vibratoDepthSemis = 0.12f;
        }
        else
        {
            p.model = ToneVoiceModel::BrassHorn;
            p.detuneCents = (containsIC(name, "Section") || containsIC(name, "Synth") || containsIC(name, "80's") || containsIC(name, "Fanfare")) ? 10.5f : 0.0f;
            const bool isTuba = containsIC(name, "Tuba");
            const bool isHorn = containsIC(name, "French") || containsIC(name, "Horn");
            p.defaultCutoffHz = isTuba ? 1100.0f : (isHorn ? 2000.0f : 4400.0f);
            p.envFilterDepthHz = isTuba ? 700.0f : 2800.0f; p.envFilterDecaySec = 0.17f; p.defaultResonance = 1.65f;
            p.attackSec = isTuba ? 0.036f : 0.022f; p.sustainLevel = 0.84f;
        }
        return p;
    }

    if (entry.categoryId == 10) // REED / PIPE (141..165)
    {
        if (containsIC(name, "Clarinet"))
        {
            p.model = ToneVoiceModel::ClarinetHollow;
            p.defaultCutoffHz = containsIC(name, "Bass") ? 1650.0f : 2350.0f;
            p.attackSec = 0.026f; p.sustainLevel = 0.88f; p.noiseMix = 0.06f; p.vibratoHz = 4.6f; p.vibratoDepthSemis = 0.09f;
        }
        else if (containsIC(name, "Flute") || containsIC(name, "Piccolo") || containsIC(name, "Shakuhachi") || containsIC(name, "Recorder") || containsIC(name, "Ocarina") || containsIC(name, "Whistle") || containsIC(name, "Bottle") || containsIC(name, "Pipe"))
        {
            p.model = ToneVoiceModel::AiryFlutePipe;
            p.noiseMix = containsIC(name, "Shaku") ? 0.48f : (containsIC(name, "Pan") || containsIC(name, "Bottle") ? 0.34f : (containsIC(name, "Ocarina") || containsIC(name, "Whistle") ? 0.04f : 0.18f));
            if (containsIC(name, "Shaku")) { p.pitchEnvSemis = -0.45f; p.pitchEnvDecaySec = 0.065f; }
            p.vibratoHz = 5.2f; p.vibratoDepthSemis = 0.13f;
            p.defaultCutoffHz = containsIC(name, "Piccolo") ? 6400.0f : 3900.0f;
        }
        else
        {
            p.model = ToneVoiceModel::SaxophoneReed;
            p.formant1Hz = containsIC(name, "Soprano") ? 1550.0f : (containsIC(name, "Alto") ? 1180.0f : (containsIC(name, "Tenor") ? 840.0f : (containsIC(name, "Baritone") || containsIC(name, "Bassoon") ? 560.0f : 1380.0f)));
            p.formant2Hz = p.formant1Hz * 2.05f;
            p.formantQ = containsIC(name, "Oboe") || containsIC(name, "English") ? 3.5f : 2.3f;
            p.vibratoHz = 5.4f; p.vibratoDepthSemis = 0.14f; p.noiseMix = 0.07f;
            p.defaultCutoffHz = containsIC(name, "Bassoon") ? 1850.0f : 4400.0f;
        }
        return p;
    }

    if (entry.categoryId == 11) // SYNTH-LEAD (166..202)
    {
        p.model = ToneVoiceModel::LeadSynthCustom;
        p.attackSec = 0.005f; p.sustainLevel = 0.84f; p.releaseSec = 0.22f;
        if (containsIC(name, "Fifth")) { p.variant = 6; p.chordSemi1 = 7; }
        else if (containsIC(name, "Bass")) { p.variant = 7; p.subMix = 0.78f; }
        else if (containsIC(name, "Laser")) { p.variant = 10; p.pitchEnvSemis = 18.0f; p.pitchEnvDecaySec = 0.095f; }
        else if (containsIC(name, "8-Bit") || containsIC(name, "Chip") || containsIC(name, "Square") || containsIC(name, "Pulse") || containsIC(name, "PWM")) { p.variant = 0; p.defaultCutoffHz = 5200.0f; }
        else if (containsIC(name, "Charang") || containsIC(name, "Dist") || containsIC(name, "Fuzz")) { p.variant = 4; p.saturation = 0.85f; }
        else if (containsIC(name, "Calliope") || containsIC(name, "Whistle")) { p.variant = 2; p.noiseMix = 0.16f; p.vibratoHz = 6.2f; p.vibratoDepthSemis = 0.16f; }
        else if (containsIC(name, "Sine")) { p.variant = 12; p.defaultCutoffHz = 4200.0f; }
        else if (containsIC(name, "Glide")) { p.variant = 1; p.pitchEnvSemis = -2.2f; p.pitchEnvDecaySec = 0.085f; }
        else if (containsIC(name, "Chiff")) { p.variant = 3; p.noiseMix = 0.34f; }
        else if (containsIC(name, "Voice")) { p.variant = 5; p.formant1Hz = 680.0f; p.formant2Hz = 1350.0f; p.formantQ = 2.6f; }
        else if (containsIC(name, "Acid") || containsIC(name, "Reso")) { p.variant = 11; p.defaultResonance = 4.6f; p.envFilterDepthHz = 3600.0f; p.envFilterDecaySec = 0.12f; }
        else { p.variant = 1; p.detuneCents = 11.0f; p.defaultCutoffHz = 7600.0f; }
        return p;
    }

    if (entry.categoryId == 12) // SYNTH-PAD (203..242)
    {
        p.model = ToneVoiceModel::SynthPadAtmospheric;
        p.attackSec = 0.14f; p.decaySec = 1.90f; p.sustainLevel = 0.88f; p.releaseSec = 0.78f; p.detuneCents = 14.0f;
        if (containsIC(name, "Fantasy") || containsIC(name, "Crystal") || containsIC(name, "Halo") || containsIC(name, "Bright") || containsIC(name, "Shimmer")) { p.variant = 0; p.defaultCutoffHz = 5600.0f; }
        else if (containsIC(name, "Choir")) { p.variant = 3; p.defaultCutoffHz = 3400.0f; }
        else if (containsIC(name, "Sweep") || containsIC(name, "Reso") || containsIC(name, "Motion")) { p.variant = 7; p.defaultResonance = 3.4f; p.defaultCutoffHz = 4200.0f; }
        else if (containsIC(name, "Rain") || containsIC(name, "Cosmic") || containsIC(name, "FX") || containsIC(name, "Sci-Fi") || containsIC(name, "Goblins") || containsIC(name, "Echo")) { p.variant = 8; p.defaultCutoffHz = 6200.0f; }
        else if (containsIC(name, "Bowed") || containsIC(name, "Metallic") || containsIC(name, "Glass") || containsIC(name, "Bell")) { p.variant = 5; p.defaultCutoffHz = 4800.0f; }
        else if (containsIC(name, "Dark") || containsIC(name, "Submerged") || containsIC(name, "Warm") || containsIC(name, "Velvet")) { p.variant = 1; p.defaultCutoffHz = 1850.0f; }
        else { p.variant = 1; p.defaultCutoffHz = 2800.0f; }
        return p;
    }

    if (entry.categoryId == 13) // INDIAN (243..253)
    {
        if (containsIC(name, "Tabla")) { p.model = ToneVoiceModel::TablaMembrane; p.attackSec = 0.002f; p.decaySec = 0.48f; p.sustainLevel = 0.0f; p.pitchEnvSemis = 3.6f; p.pitchEnvDecaySec = 0.065f; p.defaultCutoffHz = 3200.0f; }
        else if (containsIC(name, "Harmonium")) { p.model = ToneVoiceModel::AccordionReed; p.detuneCents = 8.5f; p.formant1Hz = 860.0f; p.formant2Hz = 1950.0f; p.formantQ = 2.0f; p.attackSec = 0.018f; p.sustainLevel = 0.90f; p.defaultCutoffHz = 4200.0f; }
        else if (containsIC(name, "Bansuri")) { p.model = ToneVoiceModel::AiryFlutePipe; p.variant = 5; p.noiseMix = 0.30f; p.vibratoHz = 4.9f; p.vibratoDepthSemis = 0.16f; p.defaultCutoffHz = 3600.0f; }
        else if (containsIC(name, "Shehnai")) { p.model = ToneVoiceModel::SaxophoneReed; p.variant = 4; p.formant1Hz = 1480.0f; p.formant2Hz = 2850.0f; p.formantQ = 3.6f; p.vibratoHz = 5.6f; p.vibratoDepthSemis = 0.16f; p.defaultCutoffHz = 4800.0f; }
        else if (containsIC(name, "Sarangi")) { p.model = ToneVoiceModel::BowedSoloString; p.variant = 5; p.formant1Hz = 460.0f; p.formant2Hz = 2100.0f; p.vibratoHz = 5.8f; p.vibratoDepthSemis = 0.22f; p.noiseMix = 0.08f; p.defaultCutoffHz = 4200.0f; }
        else if (containsIC(name, "Santoor")) { p.model = ToneVoiceModel::DulcimerHammer; p.attackSec = 0.002f; p.decaySec = 1.25f; p.sustainLevel = 0.0f; p.defaultCutoffHz = 7600.0f; }
        else { p.model = ToneVoiceModel::SitarSympathetic; p.variant = containsIC(name, "Tanpura") ? 1 : 0; p.attackSec = 0.002f; p.decaySec = (p.variant == 1 ? 2.40f : 1.55f); p.sustainLevel = (p.variant == 1 ? 0.35f : 0.02f); p.saturation = 0.56f; p.defaultCutoffHz = 6200.0f; }
        return p;
    }

    if (entry.categoryId == 14) // ETHNIC (254..266)
    {
        if (containsIC(name, "Bagpipe")) { p.model = ToneVoiceModel::BagpipeDrone; p.attackSec = 0.028f; p.sustainLevel = 0.92f; p.formant1Hz = 1480.0f; p.formant2Hz = 2700.0f; p.formantQ = 2.8f; p.defaultCutoffHz = 4200.0f; }
        else if (containsIC(name, "Fiddle") || containsIC(name, "Erhu")) { p.model = ToneVoiceModel::BowedSoloString; p.variant = 5; p.attackSec = 0.032f; p.sustainLevel = 0.86f; p.vibratoHz = 6.0f; p.vibratoDepthSemis = 0.20f; p.formant1Hz = 560.0f; p.formant2Hz = 2400.0f; p.defaultCutoffHz = 4800.0f; }
        else if (containsIC(name, "Shanai")) { p.model = ToneVoiceModel::SaxophoneReed; p.variant = 4; p.formant1Hz = 1480.0f; p.formant2Hz = 2850.0f; p.formantQ = 3.6f; p.defaultCutoffHz = 4800.0f; }
        else if (containsIC(name, "Steel")) { p.model = ToneVoiceModel::SteelDrumPan; p.decaySec = 0.88f; p.sustainLevel = 0.0f; p.defaultCutoffHz = 7600.0f; }
        else if (containsIC(name, "Kalimba")) { p.model = ToneVoiceModel::BanjoKotoKalimba; p.variant = 3; p.decaySec = 0.52f; p.sustainLevel = 0.0f; p.defaultCutoffHz = 4600.0f; }
        else if (containsIC(name, "Koto")) { p.model = ToneVoiceModel::BanjoKotoKalimba; p.variant = 2; p.decaySec = 1.05f; p.sustainLevel = 0.0f; p.pitchEnvSemis = -0.8f; p.pitchEnvDecaySec = 0.07f; p.defaultCutoffHz = 6400.0f; }
        else if (containsIC(name, "Shamisen")) { p.model = ToneVoiceModel::BanjoKotoKalimba; p.variant = 1; p.decaySec = 0.36f; p.sustainLevel = 0.0f; p.defaultCutoffHz = 5800.0f; }
        else if (containsIC(name, "Harp")) { p.model = ToneVoiceModel::OrchestralHarp; p.decaySec = 1.65f; p.sustainLevel = 0.0f; p.defaultCutoffHz = 5600.0f; }
        else if (containsIC(name, "Oud")) { p.model = ToneVoiceModel::AcousticNylonGuitar; p.decaySec = 0.95f; p.defaultCutoffHz = 4400.0f; }
        else if (containsIC(name, "Mandolin") || containsIC(name, "Bouzouki")) { p.model = ToneVoiceModel::Steel12StrGuitar; p.variant = 1; p.decaySec = 1.15f; p.defaultCutoffHz = 6400.0f; }
        else { p.model = ToneVoiceModel::BanjoKotoKalimba; p.variant = 0; p.decaySec = 0.42f; p.sustainLevel = 0.0f; p.formant1Hz = 1650.0f; p.defaultCutoffHz = 5200.0f; }
        return p;
    }

    // Categoria 15 (GM 267..394) usa esattamente buildBaseFromGmProgram già calcolato!
    return p;
}

inline const std::array<ToneVoiceProfile, kTotalTones>& buildProfileTable() noexcept
{
    static const auto table = []()
    {
        std::array<ToneVoiceProfile, kTotalTones> profiles {};
        const auto& tones = getAllTones();
        for (size_t i = 0; i < static_cast<size_t>(kTotalTones) && i < tones.size(); ++i)
            profiles[i] = classifyToneEntry(tones[i]);
        return profiles;
    }();
    return table;
}
} // namespace detail

inline const ToneVoiceProfile& getToneVoiceProfile(int toneNumber) noexcept
{
    const int idx = std::clamp(toneNumber, 1, kTotalTones) - 1;
    return detail::buildProfileTable()[static_cast<size_t>(idx)];
}

inline const char* getToneVoiceModelName(ToneVoiceModel m) noexcept
{
    switch (m)
    {
        case ToneVoiceModel::AcousticGrand:       return "AcousticGrand";
        case ToneVoiceModel::BrightPiano:         return "BrightPiano";
        case ToneVoiceModel::HonkyTonkPiano:      return "HonkyTonkPiano";
        case ToneVoiceModel::OctaveStringsPiano:  return "OctaveStringsPiano";
        case ToneVoiceModel::Harpsichord:         return "Harpsichord";
        case ToneVoiceModel::Clavinet:            return "Clavinet";
        case ToneVoiceModel::RhodesTineFM:        return "RhodesTineFM";
        case ToneVoiceModel::WurlitzerReed:       return "WurlitzerReed";
        case ToneVoiceModel::MusicBoxTine:        return "MusicBoxTine";
        case ToneVoiceModel::Vibraphone:          return "Vibraphone";
        case ToneVoiceModel::MarimbaWood:         return "MarimbaWood";
        case ToneVoiceModel::XylophoneSharp:      return "XylophoneSharp";
        case ToneVoiceModel::Glockenspiel:        return "Glockenspiel";
        case ToneVoiceModel::TubularBell:         return "TubularBell";
        case ToneVoiceModel::DulcimerHammer:      return "DulcimerHammer";
        case ToneVoiceModel::DrawbarOrgan:        return "DrawbarOrgan";
        case ToneVoiceModel::PercussiveOrgan:     return "PercussiveOrgan";
        case ToneVoiceModel::RockRotaryOrgan:     return "RockRotaryOrgan";
        case ToneVoiceModel::ChurchPipeOrgan:     return "ChurchPipeOrgan";
        case ToneVoiceModel::AccordionReed:       return "AccordionReed";
        case ToneVoiceModel::HarmonicaReed:       return "HarmonicaReed";
        case ToneVoiceModel::AcousticNylonGuitar: return "AcousticNylonGuitar";
        case ToneVoiceModel::Steel12StrGuitar:    return "Steel12StrGuitar";
        case ToneVoiceModel::CleanJazzGuitar:     return "CleanJazzGuitar";
        case ToneVoiceModel::MutedPalmGuitar:     return "MutedPalmGuitar";
        case ToneVoiceModel::OverdriveDistGuitar: return "OverdriveDistGuitar";
        case ToneVoiceModel::UprightAcousticBass: return "UprightAcousticBass";
        case ToneVoiceModel::FingerPickBass:      return "FingerPickBass";
        case ToneVoiceModel::SlapPopBass:         return "SlapPopBass";
        case ToneVoiceModel::SynthAcidBass:       return "SynthAcidBass";
        case ToneVoiceModel::BowedSoloString:     return "BowedSoloString";
        case ToneVoiceModel::PizzicatoString:     return "PizzicatoString";
        case ToneVoiceModel::OrchestralHarp:      return "OrchestralHarp";
        case ToneVoiceModel::TimpaniKettle:       return "TimpaniKettle";
        case ToneVoiceModel::EnsembleStringsPad:  return "EnsembleStringsPad";
        case ToneVoiceModel::ChoirFormant:        return "ChoirFormant";
        case ToneVoiceModel::OrchestraHitStab:    return "OrchestraHitStab";
        case ToneVoiceModel::BrassHorn:           return "BrassHorn";
        case ToneVoiceModel::MutedTrumpet:        return "MutedTrumpet";
        case ToneVoiceModel::SaxophoneReed:       return "SaxophoneReed";
        case ToneVoiceModel::ClarinetHollow:      return "ClarinetHollow";
        case ToneVoiceModel::AiryFlutePipe:       return "AiryFlutePipe";
        case ToneVoiceModel::LeadSynthCustom:     return "LeadSynthCustom";
        case ToneVoiceModel::SynthPadAtmospheric: return "SynthPadAtmospheric";
        case ToneVoiceModel::SitarSympathetic:    return "SitarSympathetic";
        case ToneVoiceModel::TablaMembrane:       return "TablaMembrane";
        case ToneVoiceModel::BagpipeDrone:        return "BagpipeDrone";
        case ToneVoiceModel::BanjoKotoKalimba:    return "BanjoKotoKalimba";
        case ToneVoiceModel::SteelDrumPan:        return "SteelDrumPan";
        case ToneVoiceModel::DanceWobbleBass:     return "DanceWobbleBass";
        case ToneVoiceModel::DanceSubDrop808:     return "DanceSubDrop808";
        case ToneVoiceModel::DanceFxRiser:        return "DanceFxRiser";
        case ToneVoiceModel::GmPitchedNoiseSfx:   return "GmPitchedNoiseSfx";
        case ToneVoiceModel::DrumKitVoice:        return "DrumKitVoice";
        default:                                  return "Unknown";
    }
}

} // namespace mimo::dsp::ct200
