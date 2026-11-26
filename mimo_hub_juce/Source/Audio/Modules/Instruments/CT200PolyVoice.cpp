#include "CT200PolyVoice.h"
#include <algorithm>
#include <cmath>

namespace mimo::dsp::ct200
{

namespace
{
constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

inline float wrapPhase(float p) noexcept
{
    p -= std::floor(p);
    return p < 0.0f ? p + 1.0f : p;
}

inline float semiToRatio(float semis) noexcept
{
    return std::pow(2.0f, semis * (1.0f / 12.0f));
}

inline bool usesKarplusString(const ToneVoiceProfile& p) noexcept
{
    switch (p.model)
    {
        case ToneVoiceModel::DulcimerHammer:
        case ToneVoiceModel::AcousticNylonGuitar:
        case ToneVoiceModel::Steel12StrGuitar:
        case ToneVoiceModel::CleanJazzGuitar:
        case ToneVoiceModel::MutedPalmGuitar:
        case ToneVoiceModel::OverdriveDistGuitar:
        case ToneVoiceModel::PizzicatoString:
        case ToneVoiceModel::OrchestralHarp:
        case ToneVoiceModel::SitarSympathetic:
        case ToneVoiceModel::BanjoKotoKalimba:
            return p.model != ToneVoiceModel::BanjoKotoKalimba || p.variant != 3; // Kalimba usa modal tine puro
        default:
            return false;
    }
}
} // namespace

float CT200PolyVoice::polyBlep(float t, float dt) noexcept
{
    if (dt <= 0.0f)
        return 0.0f;
    if (t < dt)
    {
        const float n = t / dt;
        return n + n - n * n - 1.0f;
    }
    if (t > 1.0f - dt)
    {
        const float n = (t - 1.0f) / dt;
        return n * n + n + n + 1.0f;
    }
    return 0.0f;
}

float CT200PolyVoice::polySaw(float p, float dt) noexcept
{
    return (2.0f * p - 1.0f) - polyBlep(p, dt);
}

float CT200PolyVoice::polyPulse(float p, float dt, float duty) noexcept
{
    const float d = std::clamp(duty, 0.05f, 0.95f);
    const float shifted = wrapPhase(p - d);
    // Differenza di due saw PolyBLEP + compensazione DC esatta
    return ((polySaw(p, dt) - polySaw(shifted, dt)) + (2.0f * d - 1.0f)) * 0.55f;
}

float CT200PolyVoice::nextRandBipolar(uint32_t& rng) noexcept
{
    rng = rng * 1664525u + 1013904223u;
    return static_cast<float>(static_cast<int32_t>(rng)) * (1.0f / 2147483648.0f);
}

void CT200PolyVoice::resetVoice(double sampleRate) noexcept
{
    const double sr = std::max(8000.0, sampleRate);
    active = false;
    midiNote = -1;
    freq = 220.0f;
    vel = 0.8f;
    age = 0.0f;
    phase = phase2 = phase3 = phase4 = modPhase = lfoPhase = 0.0f;
    pitchEnv = filterEnv = transientBurst = 0.0f;
    lpState = pluckLastOut = 0.0f;
    dcPrevIn = dcPrevOut = smoothEnv = 0.0f;
    delayWritePos = 0;
    delayLine.fill(0.0f);

    adsr.reset(sr);
    voiceFilter.reset(sr);
    formant1.reset(sr);
    formant2.reset(sr);
    breathFilter.reset(sr);
}

float CT200PolyVoice::readKarplusFrac(float delaySamples) const noexcept
{
    const float d = std::clamp(delaySamples, 2.0f, static_cast<float>(kKarplusMaxDelay - 2));
    const float readPos = static_cast<float>(delayWritePos) - d;
    float wrapped = std::fmod(readPos, static_cast<float>(kKarplusMaxDelay));
    if (wrapped < 0.0f)
        wrapped += static_cast<float>(kKarplusMaxDelay);

    const int i0 = static_cast<int>(wrapped);
    const int i1 = (i0 + 1) % kKarplusMaxDelay;
    const float frac = wrapped - static_cast<float>(i0);
    return delayLine[static_cast<size_t>(i0)] * (1.0f - frac)
         + delayLine[static_cast<size_t>(i1)] * frac;
}

float CT200PolyVoice::renderKarplusStep(float cutoffHz, float dampGain, float drive, float feedbackMod) noexcept
{
    const float delayed = readKarplusFrac(delaySamplesF);
    const float nextPrev = readKarplusFrac(delaySamplesF - 1.0f);

    // Media Karplus-Strong con controllo morbidezza lowpass per separare Nylon, Steel, Banjo, Muted
    float avg = 0.5f * (delayed + nextPrev);
    const float lpAlpha = std::clamp(cutoffHz / 12000.0f, 0.08f, 0.96f);
    lpState = lpState + (avg - lpState) * lpAlpha;

    float fb = lpState * dampGain + feedbackMod;
    if (drive > 0.01f)
        fb = softClipTanh(fb * (1.0f + drive)) * 0.92f;

    delayLine[static_cast<size_t>(delayWritePos)] = sanitizeSample(fb);
    delayWritePos = (delayWritePos + 1) % kKarplusMaxDelay;
    pluckLastOut = lpState;
    return lpState;
}

void CT200PolyVoice::noteOn(int note, float velocity, const ToneEntry& tone, double sampleRate,
                            float macroCutoffHz, float macroDecaySec, float macroReso, float /*macroMorph*/,
                            uint32_t& rng, float autoGateSec) noexcept
{
    const auto& prof = getToneVoiceProfile(tone.toneNumber);

    active = true;
    midiNote = std::clamp(note, 0, 127);
    vel = std::clamp(velocity, 0.05f, 1.0f);
    freq = 440.0f * std::pow(2.0f, (static_cast<float>(midiNote) - 69.0f) / 12.0f);
    age = 0.0f;
    autoGateTargetSec = autoGateSec;

    // Fase iniziale coerente per transienti acustici puliti; leggero pan stereo naturale sui registri
    phase = 0.0f;
    phase2 = 0.13f;
    phase3 = 0.37f;
    phase4 = 0.61f;
    modPhase = 0.0f;
    lfoPhase = 0.0f;
    pitchEnv = 1.0f;
    filterEnv = 1.0f;
    transientBurst = vel;
    dcPrevIn = dcPrevOut = 0.0f;
    smoothEnv = 0.0f;

    const bool centeredInstrument = (prof.model == ToneVoiceModel::UprightAcousticBass
                                  || prof.model == ToneVoiceModel::FingerPickBass
                                  || prof.model == ToneVoiceModel::SlapPopBass
                                  || prof.model == ToneVoiceModel::SynthAcidBass
                                  || prof.model == ToneVoiceModel::DanceWobbleBass
                                  || prof.model == ToneVoiceModel::DanceSubDrop808
                                  || prof.model == ToneVoiceModel::TimpaniKettle
                                  || prof.model == ToneVoiceModel::TablaMembrane);
    const float pan = centeredInstrument ? 0.5f : std::clamp(0.5f + ((static_cast<float>(midiNote) - 60.0f) / 72.0f) * 0.24f, 0.28f, 0.72f);
    panL = std::cos(pan * juce::MathConstants<float>::halfPi);
    panR = std::sin(pan * juce::MathConstants<float>::halfPi);

    // Scala il decay rispetto al profilo specifico dello strumento e alla manopola Decay del nodo
    const float defaultDec = std::max(0.08f, tone.defaultDecaySec);
    const float userScale = std::clamp(macroDecaySec / defaultDec, 0.25f, 3.0f);
    const float effDecay = std::clamp(prof.decaySec * userScale, 0.05f, 6.5f);
    const float effRelease = std::clamp(prof.releaseSec * (0.5f + 0.5f * userScale), 0.04f, 2.5f);

    adsr.setParameters(prof.attackSec, effDecay, prof.sustainLevel, effRelease);
    adsr.noteOn(vel);

    // Configura filtri formanti dedicati se presenti nel profilo timbrico
    const float f1 = prof.formant1Hz > 20.0f ? prof.formant1Hz : 800.0f;
    const float f2 = prof.formant2Hz > 20.0f ? prof.formant2Hz : 1800.0f;
    formant1.setParameters(f1, prof.formantQ, SVF_ZDF::Mode::BandPass);
    formant2.setParameters(f2, prof.formantQ, SVF_ZDF::Mode::BandPass);
    breathFilter.setParameters(prof.model == ToneVoiceModel::AiryFlutePipe ? 2800.0f : 3600.0f,
                               1.2f, SVF_ZDF::Mode::BandPass);
    voiceFilter.setParameters(std::min(14000.0f, std::max(120.0f, macroCutoffHz)),
                              std::clamp(macroReso, 0.6f, 10.0f), SVF_ZDF::Mode::LowPass);

    // Prepara Karplus-Strong con ritardo frazionario esatto & eccitazione dedicata
    if (usesKarplusString(prof))
    {
        const double sr = std::max(8000.0, sampleRate);
        const float harmonicShift = (prof.model == ToneVoiceModel::Steel12StrGuitar && prof.variant == 2) ? 2.0f : 1.0f;
        delaySamplesF = std::clamp(static_cast<float>(sr) / std::max(30.0f, freq * harmonicShift) - 0.5f,
                                   4.0f, static_cast<float>(kKarplusMaxDelay - 4));
        const int fillLen = std::clamp(static_cast<int>(std::ceil(delaySamplesF)) + 2, 8, kKarplusMaxDelay);

        float exciteLp = 0.0f;
        const float excBrightness = (prof.model == ToneVoiceModel::AcousticNylonGuitar || prof.model == ToneVoiceModel::PizzicatoString) ? 0.34f
                                  : (prof.model == ToneVoiceModel::MutedPalmGuitar ? 0.28f : 0.78f);
        const float combRatio = (prof.model == ToneVoiceModel::BanjoKotoKalimba && prof.variant == 0) ? 0.14f
                              : (prof.model == ToneVoiceModel::SitarSympathetic ? 0.12f : 0.27f);
        const int combOffset = std::max(1, static_cast<int>(delaySamplesF * combRatio));

        for (int i = 0; i < kKarplusMaxDelay; ++i)
        {
            if (i < fillLen)
            {
                const float w = nextRandBipolar(rng);
                exciteLp = exciteLp + (w - exciteLp) * excBrightness;
                const float bodyPulse = (i < 10) ? std::sin(static_cast<float>(i) * 0.45f) * 0.45f : 0.0f;
                delayLine[static_cast<size_t>(i)] = (exciteLp * 0.85f + bodyPulse) * vel;
            }
            else
            {
                delayLine[static_cast<size_t>(i)] = 0.0f;
            }
        }
        // Simulazione posizione del plettro (comb cancellation dei nodi armonici sulla corda)
        for (int i = fillLen - 1; i >= combOffset; --i)
            delayLine[static_cast<size_t>(i)] -= delayLine[static_cast<size_t>(i - combOffset)] * 0.55f;

        // Scrivi posizionato subito dopo la fine del burst così delayWritePos - delaySamplesF legge [0..fillLen-1]!
        delayWritePos = fillLen % kKarplusMaxDelay;
        lpState = 0.0f;
        pluckLastOut = 0.0f;
        pluckDamp = (prof.model == ToneVoiceModel::MutedPalmGuitar) ? 0.855f
                  : (prof.model == ToneVoiceModel::PizzicatoString) ? 0.915f
                  : (prof.model == ToneVoiceModel::BanjoKotoKalimba && prof.variant <= 1) ? 0.972f
                  : 0.9955f;
    }
}

void CT200PolyVoice::noteOffVoice() noexcept
{
    adsr.noteOff();
}

void CT200PolyVoice::renderSample(const ToneEntry& tone, double sampleRate,
                                  float macroCutoffHz, float macroDecaySec, float macroReso, float macroMorph,
                                  float& outL, float& outR, uint32_t& rng) noexcept
{
    if (!active)
        return;

    const float env = adsr.getNextSample();
    if (!adsr.isActive() && env <= 0.0005f)
    {
        active = false;
        return;
    }

    const auto& prof = getToneVoiceProfile(tone.toneNumber);
    const float sr = static_cast<float>(std::max(8000.0, sampleRate));
    const float invSr = 1.0f / sr;
    const float morph = std::clamp(macroMorph, 0.0f, 1.0f);
    age += invSr;
    if (autoGateTargetSec > 0.0f && age >= autoGateTargetSec)
    {
        autoGateTargetSec = -1.0f;
        adsr.noteOff();
    }

    // Aggiornamento inviluppi interni per pitch e filtro dinamico
    const float pitchDecayCoeff = std::exp(-invSr / std::max(0.005f, prof.pitchEnvDecaySec));
    pitchEnv *= pitchDecayCoeff;
    const float fltDecayCoeff = std::exp(-invSr / std::max(0.01f, prof.envFilterDecaySec));
    filterEnv *= fltDecayCoeff;
    transientBurst *= std::exp(-invSr / 0.014f);

    if (prof.tremoloHz > 0.01f || prof.vibratoHz > 0.01f || prof.model == ToneVoiceModel::SynthPadAtmospheric
        || prof.model == ToneVoiceModel::DanceWobbleBass || prof.model == ToneVoiceModel::GmPitchedNoiseSfx)
    {
        const float lfoRate = prof.vibratoHz > 0.01f ? prof.vibratoHz
                            : (prof.tremoloHz > 0.01f ? prof.tremoloHz : 4.2f);
        lfoPhase = wrapPhase(lfoPhase + lfoRate * invSr);
    }

    // Calcolo frequenza effettiva (con vibrato ritardato naturale + pitch-drop se previsto)
    const float vibRamp = std::min(1.0f, age * 4.5f);
    const float vibSemis = (prof.vibratoDepthSemis > 0.001f)
        ? std::sin(lfoPhase * kTwoPi) * prof.vibratoDepthSemis * vibRamp
        : 0.0f;
    const float curFreq = std::max(24.0f, freq * semiToRatio(prof.pitchEnvSemis * pitchEnv + vibSemis));
    const float dt = std::min(0.45f, curFreq * invSr);

    phase = wrapPhase(phase + dt);

    float mono = 0.0f;
    float stereoSpread = 0.0f; // >0 sposta fase2 leggermente su L/R per coro reale
    bool bypassGlobalFilter = false;

    switch (prof.model)
    {
        // --------------------------------------------------------------------
        // PIANOFORTI & CLAVICEMBALO
        // --------------------------------------------------------------------
        case ToneVoiceModel::AcousticGrand:
        case ToneVoiceModel::BrightPiano:
        {
            const bool isBright = (prof.model == ToneVoiceModel::BrightPiano);
            const float brightScale = isBright ? (1.25f + vel * 0.55f) : (0.75f + vel * 0.35f);
            const float p = phase * kTwoPi;
            // Armoniche reali di corda percossa: i modi superiori decadono prima della fondamentale
            const float d2 = std::exp(-age * 1.4f);
            const float d3 = std::exp(-age * 2.8f);
            const float d4 = std::exp(-age * 4.6f);
            const float d5 = std::exp(-age * 6.8f);
            const float d6 = std::exp(-age * 9.5f);

            const float body = std::sin(p)
                             + std::sin(p * 2.0f) * (0.42f * d2 * brightScale)
                             + std::sin(p * 3.0f) * (0.20f * d3 * brightScale)
                             + std::sin(p * 4.0f) * (0.10f * d4 * brightScale)
                             + std::sin(p * 5.0f) * ((isBright ? 0.08f : 0.03f) * d5 * brightScale)
                             + std::sin(p * 6.0f) * ((isBright ? 0.05f : 0.01f) * d6 * brightScale);

            const float hammer = nextRandBipolar(rng) * transientBurst * (isBright ? 0.22f : 0.14f)
                               + std::sin(p * 2.4f) * transientBurst * (isBright ? 0.16f : 0.08f);
            mono = (body * 0.42f + hammer);
            break;
        }

        case ToneVoiceModel::HonkyTonkPiano:
        {
            phase2 = wrapPhase(phase2 + dt * semiToRatio(+0.14f));
            phase3 = wrapPhase(phase3 + dt * semiToRatio(-0.15f));
            const float d3 = std::exp(-age * 2.4f);
            auto renderDetuned = [&](float ph) noexcept
            {
                const float r = ph * kTwoPi;
                return std::sin(r) + std::sin(r * 2.0f) * 0.46f + std::sin(r * 3.0f) * 0.22f * d3;
            };
            const float a = renderDetuned(phase);
            const float b = renderDetuned(phase2);
            const float c = renderDetuned(phase3);
            mono = (a + b + c) * 0.22f + nextRandBipolar(rng) * transientBurst * 0.18f;
            stereoSpread = (b - c) * 0.25f;
            break;
        }

        case ToneVoiceModel::OctaveStringsPiano:
        {
            phase2 = wrapPhase(phase2 + dt * (prof.variant == 0 ? 2.0f : 1.005f));
            phase3 = wrapPhase(phase3 + dt * 0.995f);
            const float d2 = std::exp(-age * 1.8f);
            const float pianoPart = (std::sin(phase * kTwoPi) + std::sin(phase * kTwoPi * 2.0f) * 0.35f * d2)
                                  * std::exp(-age * 0.85f) + nextRandBipolar(rng) * transientBurst * 0.12f;

            if (prof.variant == 0) // Octave Piano (+12 st)
            {
                const float octPart = std::sin(phase2 * kTwoPi) * std::exp(-age * 1.2f) * 0.48f;
                mono = (pianoPart + octPart) * 0.42f;
            }
            else // Strings Piano (1) o EP & Strings (2)
            {
                const float chime = (prof.variant == 2)
                    ? std::sin(phase * kTwoPi * 14.0f) * std::exp(-age * 24.0f) * 0.65f
                    : 0.0f;
                const float pBase = std::sin(phase * kTwoPi + chime) * std::exp(-age * 0.95f) * 0.55f;
                const float swell = std::min(1.0f, age * 5.0f);
                const float strL = polySaw(phase2, dt) * 0.26f * swell;
                const float strR = polySaw(phase3, dt) * 0.26f * swell;
                mono = pBase + (strL + strR) * 0.5f;
                stereoSpread = (strL - strR) * 0.45f;
            }
            break;
        }

        case ToneVoiceModel::Harpsichord:
        {
            const float saw = polySaw(phase, dt);
            const float pluckFade = std::exp(-age * 2.8f);
            const float comb = saw * 0.55f + polySaw(wrapPhase(phase * 2.0f), dt * 2.0f) * 0.34f * pluckFade;
            mono = comb * 0.64f + nextRandBipolar(rng) * transientBurst * 0.22f;
            if (prof.variant == 1) // Harpsichord & Strings
            {
                phase2 = wrapPhase(phase2 + dt * 1.006f);
                phase3 = wrapPhase(phase3 + dt * 0.994f);
                const float str = (polySaw(phase2, dt) + polySaw(phase3, dt)) * 0.22f * std::min(1.0f, age * 4.5f);
                mono += str;
            }
            break;
        }

        // --------------------------------------------------------------------
        // ELECTRIC PIANOS & CLAVINET
        // --------------------------------------------------------------------
        case ToneVoiceModel::Clavinet:
        {
            // Plettro Hohner D6 asimmetrico con snap filtro D6
            const float duty = (prof.variant == 1) ? 0.16f : 0.22f;
            const float raw = polyPulse(phase, dt, duty) + polySaw(phase, dt) * 0.32f;
            const float claviCut = std::clamp(macroCutoffHz * 0.55f + prof.envFilterDepthHz * filterEnv, 240.0f, sr * 0.42f);
            voiceFilter.setParameters(claviCut, prof.variant == 2 ? 4.2f : 2.3f, SVF_ZDF::Mode::LowPass);
            mono = softClipTanh(voiceFilter.process(raw) * 1.75f) * 0.62f;
            bypassGlobalFilter = true;
            break;
        }

        case ToneVoiceModel::RhodesTineFM:
        {
            const float tineDecay = (prof.variant == 1 || prof.variant == 3) ? 14.0f : 28.0f;
            const float modRatio = (prof.variant == 1) ? 7.0f : (prof.variant == 3 ? 3.5f : 14.0f);
            const float tineIdx = (prof.variant == 1 ? 1.45f : (prof.variant == 3 ? 1.9f : 1.05f)) * std::exp(-age * tineDecay) * vel;
            const float bodyMod = std::sin(phase * kTwoPi * 2.0f) * 0.24f * std::exp(-age * 3.5f);
            const float fm = std::sin(phase * kTwoPi * modRatio) * tineIdx;
            const float s = std::sin(phase * kTwoPi + fm + bodyMod);

            phase2 = wrapPhase(phase2 + dt * semiToRatio(prof.detuneCents * 0.01f));
            const float chorusSig = prof.detuneCents > 0.5f ? std::sin(phase2 * kTwoPi + fm * 0.8f) : s;
            mono = (s + chorusSig) * 0.28f;
            stereoSpread = (s - chorusSig) * 0.28f;

            if (prof.variant == 2) // Phaser EP
            {
                const float sweepHz = 650.0f + 1650.0f * (0.5f + 0.5f * std::sin(lfoPhase * kTwoPi));
                voiceFilter.setParameters(std::clamp(sweepHz, 120.0f, sr * 0.42f), 2.5f, SVF_ZDF::Mode::Notch);
                mono = voiceFilter.process(mono * 1.25f);
                bypassGlobalFilter = true;
            }
            break;
        }

        case ToneVoiceModel::WurlitzerReed:
        {
            const float reedFM = std::sin(phase * kTwoPi * 3.0f) * (0.28f + 0.42f * vel) * std::exp(-age * 7.5f);
            const float core = std::sin(phase * kTwoPi + reedFM);
            mono = softClipTanh(core * (1.35f + vel * 1.65f)) * 0.42f;
            break;
        }

        // --------------------------------------------------------------------
        // CHROMATIC PERCUSSION (MODAL / BELL / MARIMBA / VIBES / DULCIMER)
        // --------------------------------------------------------------------
        case ToneVoiceModel::MusicBoxTine:
        {
            const bool isCelesta = (prof.variant == 1);
            const float modR = isCelesta ? 2.0f : 4.12f;
            const float modLvl = isCelesta ? 0.35f : 0.82f;
            const float ping = std::sin(phase * kTwoPi * modR) * std::exp(-age * (isCelesta ? 9.0f : 26.0f)) * modLvl;
            mono = (std::sin(phase * kTwoPi + ping) + std::sin(phase * kTwoPi * 2.0f) * (isCelesta ? 0.24f : 0.08f)) * 0.44f;
            break;
        }

        case ToneVoiceModel::Vibraphone:
        {
            const float strike = std::sin(phase * kTwoPi * 4.0f) * std::exp(-age * 24.0f) * 0.42f;
            const float bar = std::sin(phase * kTwoPi) + strike;
            const float motor = 1.0f - prof.tremoloDepth * (0.5f + 0.5f * std::sin(lfoPhase * kTwoPi));
            mono = bar * motor * 0.46f;
            stereoSpread = bar * 0.14f * std::sin(lfoPhase * kTwoPi);
            break;
        }

        case ToneVoiceModel::MarimbaWood:
        case ToneVoiceModel::XylophoneSharp:
        {
            const bool isXylo = (prof.model == ToneVoiceModel::XylophoneSharp);
            const float overRatio = isXylo ? 3.00f : 3.99f;
            const float overFade = std::exp(-age * (isXylo ? 18.0f : 34.0f));
            const float overAmt = isXylo ? 0.52f : 0.36f;
            const float thud = nextRandBipolar(rng) * transientBurst * (isXylo ? 0.26f : 0.14f);
            mono = (std::sin(phase * kTwoPi) + std::sin(phase * kTwoPi * overRatio) * overAmt * overFade) * 0.45f + thud;
            break;
        }

        case ToneVoiceModel::Glockenspiel:
        {
            const float p = phase * kTwoPi;
            const float s = std::sin(p)
                          + std::sin(p * 2.756f) * 0.38f * std::exp(-age * 3.8f)
                          + std::sin(p * 5.404f) * 0.16f * std::exp(-age * 7.5f);
            mono = s * 0.36f + nextRandBipolar(rng) * transientBurst * 0.08f;
            break;
        }

        case ToneVoiceModel::TubularBell:
        {
            // Modi inarmonici reali di campana tubolare
            const float p = phase * kTwoPi;
            const float m0 = std::sin(p * 0.5f) * 0.35f;
            const float m1 = std::sin(p * 1.0f) * 0.60f;
            const float m2 = std::sin(p * 1.199f) * 0.42f * std::exp(-age * 0.6f);
            const float m3 = std::sin(p * 1.503f) * 0.36f * std::exp(-age * 0.9f);
            const float m4 = std::sin(p * 2.002f) * 0.40f * std::exp(-age * 1.2f);
            const float m5 = std::sin(p * 2.756f) * 0.28f * std::exp(-age * 2.1f);
            const float m6 = std::sin(p * 3.310f) * 0.18f * std::exp(-age * 3.4f);
            mono = (m0 + m1 + m2 + m3 + m4 + m5 + m6) * 0.30f + nextRandBipolar(rng) * transientBurst * 0.12f;
            stereoSpread = (m2 - m3) * 0.22f;
            break;
        }

        // --------------------------------------------------------------------
        // ORGANI, FISARMONICA & ARMONICA A BOCCA
        // --------------------------------------------------------------------
        case ToneVoiceModel::DrawbarOrgan:
        case ToneVoiceModel::PercussiveOrgan:
        case ToneVoiceModel::RockRotaryOrgan:
        {
            const float p = phase * kTwoPi;
            float draw = std::sin(p * 0.5f) * 0.45f
                       + std::sin(p * 1.0f) * 0.72f
                       + std::sin(p * 1.5f) * 0.32f
                       + std::sin(p * 2.0f) * 0.44f
                       + std::sin(p * 3.0f) * 0.20f
                       + std::sin(p * 4.0f) * 0.16f;
            if (prof.model == ToneVoiceModel::PercussiveOrgan)
                draw += std::sin(p * 3.0f) * 0.62f * std::exp(-age * 28.0f);

            if (prof.model == ToneVoiceModel::RockRotaryOrgan)
            {
                draw += std::sin(p * 6.0f) * 0.18f + std::sin(p * 8.0f) * 0.12f;
                draw = softClipTanh(draw * 1.75f);
                const float rot = 1.0f + 0.32f * std::sin(lfoPhase * kTwoPi);
                mono = draw * rot * 0.30f;
                stereoSpread = draw * 0.26f * std::cos(lfoPhase * kTwoPi);
            }
            else
            {
                mono = draw * 0.28f;
                if (prof.tremoloDepth > 0.01f)
                    stereoSpread = draw * 0.12f * std::sin(lfoPhase * kTwoPi);
            }
            break;
        }

        case ToneVoiceModel::ChurchPipeOrgan:
        {
            phase2 = wrapPhase(phase2 + dt * 1.004f);
            phase3 = wrapPhase(phase3 + dt * 0.996f);
            auto renderPipeRank = [&](float ph) noexcept
            {
                const float r = ph * kTwoPi;
                const float mixFactor = prof.variant == 1 ? 0.55f : 1.0f;
                return std::sin(r * 0.5f) * 0.50f
                     + std::sin(r * 1.0f) * 0.62f
                     + std::sin(r * 2.0f) * 0.40f
                     + std::sin(r * 3.0f) * (0.22f * mixFactor)
                     + std::sin(r * 4.0f) * (0.18f * mixFactor)
                     + polySaw(ph, dt) * (0.18f * mixFactor);
            };
            const float rankL = renderPipeRank(phase2);
            const float rankR = renderPipeRank(phase3);
            const float windChiff = nextRandBipolar(rng) * std::min(1.0f, transientBurst * 1.5f) * 0.08f;
            mono = (rankL + rankR) * 0.20f + windChiff;
            stereoSpread = (rankL - rankR) * 0.24f;
            break;
        }

        case ToneVoiceModel::AccordionReed:
        {
            phase2 = wrapPhase(phase2 + dt * semiToRatio(+prof.detuneCents * 0.01f));
            phase3 = wrapPhase(phase3 + dt * semiToRatio(-prof.detuneCents * 0.01f));
            const float reedMix = (polySaw(phase, dt) + polyPulse(phase2, dt, 0.34f) + polySaw(phase3, dt)) * 0.36f;
            const float f1 = formant1.process(reedMix);
            const float f2 = formant2.process(reedMix);
            mono = (reedMix * 0.32f + f1 * 0.45f + f2 * 0.35f) * 0.58f;
            stereoSpread = (polySaw(phase2, dt) - polySaw(phase3, dt)) * 0.14f;
            break;
        }

        case ToneVoiceModel::HarmonicaReed:
        {
            const float reed = polySaw(phase, dt) * 0.65f + polyPulse(phase, dt, 0.28f) * 0.55f;
            const float f1 = formant1.process(reed);
            const float f2 = formant2.process(reed);
            const float breath = nextRandBipolar(rng) * 0.05f;
            mono = softClipTanh((reed * 0.28f + f1 * 0.60f + f2 * 0.48f + breath) * 1.25f) * 0.46f;
            break;
        }

        // --------------------------------------------------------------------
        // CHITARRE & CORDE PIZZICATE (KARPLUS-STRONG FRAZIONARIO)
        // --------------------------------------------------------------------
        case ToneVoiceModel::DulcimerHammer:
        case ToneVoiceModel::AcousticNylonGuitar:
        case ToneVoiceModel::Steel12StrGuitar:
        case ToneVoiceModel::CleanJazzGuitar:
        case ToneVoiceModel::MutedPalmGuitar:
        case ToneVoiceModel::OverdriveDistGuitar:
        case ToneVoiceModel::PizzicatoString:
        case ToneVoiceModel::OrchestralHarp:
        {
            const float harmonicShift = (prof.model == ToneVoiceModel::Steel12StrGuitar && prof.variant == 2) ? 2.0f : 1.0f;
            delaySamplesF = std::clamp(sr / std::max(30.0f, curFreq * harmonicShift) - 0.5f,
                                       4.0f, static_cast<float>(kKarplusMaxDelay - 4));

            float feedbackBoost = 0.0f;
            if (prof.model == ToneVoiceModel::OverdriveDistGuitar)
            {
                // Aggiunge feedback continuo per sustain di chitarra rock/feedback
                phase2 = wrapPhase(phase2 + dt * (prof.variant == 2 ? 2.0f : 1.0f));
                feedbackBoost = std::sin(phase2 * kTwoPi) * 0.025f * std::min(1.0f, age * 3.0f);
            }

            const float kpCut = (prof.model == ToneVoiceModel::AcousticNylonGuitar || prof.model == ToneVoiceModel::CleanJazzGuitar)
                ? 3600.0f : macroCutoffHz;
            float s = renderKarplusStep(kpCut, pluckDamp, prof.saturation * 0.15f, feedbackBoost);

            if (prof.model == ToneVoiceModel::Steel12StrGuitar && prof.variant == 1)
            {
                phase2 = wrapPhase(phase2 + dt * 2.0f);
                s = s * 0.85f + std::sin(phase2 * kTwoPi) * std::exp(-age * 2.4f) * 0.22f * vel;
            }
            else if (prof.model == ToneVoiceModel::OverdriveDistGuitar)
            {
                const float preDrive = s * (3.5f + prof.saturation * 6.5f);
                const float clipped = softClipTanh(preDrive);
                // Cabinet 4x12 bandpass + rolloff sopra i 3.6 kHz per evitare zanzara digitale
                voiceFilter.setParameters(std::clamp(macroCutoffHz * 0.72f, 900.0f, 3600.0f), 1.4f, SVF_ZDF::Mode::LowPass);
                float cab = voiceFilter.process(clipped);
                if (prof.variant == 3) // Dist. Guitar & Bass
                {
                    phase3 = wrapPhase(phase3 + dt * 0.5f);
                    cab += softClipTanh(polySaw(phase3, dt * 0.5f) * 2.0f) * 0.35f;
                }
                s = cab * 0.48f;
                bypassGlobalFilter = true;
            }
            else if (prof.model == ToneVoiceModel::PizzicatoString)
            {
                s = s * 0.95f + std::sin(phase * kTwoPi) * std::exp(-age * 16.0f) * 0.24f;
            }

            mono = s * 0.72f;
            break;
        }

        // --------------------------------------------------------------------
        // BASSI (ACOUSTIC UPRIGHT, FINGER, PICK, FRETLESS, SLAP, SYNTH/ACID)
        // --------------------------------------------------------------------
        case ToneVoiceModel::UprightAcousticBass:
        {
            // Basso acustico legnoso e caldo, ZERO onda dente di sega stridula
            const float bodyEnv = std::exp(-age * 4.5f);
            const float fundamental = std::sin(phase * kTwoPi);
            const float wood2 = std::sin(phase * kTwoPi * 2.0f) * 0.34f * bodyEnv;
            const float wood3 = std::sin(phase * kTwoPi * 3.0f) * 0.14f * std::exp(-age * 11.0f);
            const float fingerThud = nextRandBipolar(rng) * transientBurst * 0.10f;
            voiceFilter.setParameters(std::clamp(macroCutoffHz, 240.0f, 1100.0f), 1.15f, SVF_ZDF::Mode::LowPass);
            mono = voiceFilter.process((fundamental + wood2 + wood3) * 0.62f + fingerThud);
            bypassGlobalFilter = true;
            break;
        }

        case ToneVoiceModel::FingerPickBass:
        {
            const float raw = (prof.variant == 1)
                ? (polySaw(phase, dt) * 0.60f + polyPulse(phase, dt, 0.35f) * 0.40f) // Picked
                : (std::sin(phase * kTwoPi) * 0.70f + polySaw(phase, dt) * 0.35f);   // Finger / Fretless
            const float cut = (prof.variant == 1)
                ? std::clamp(macroCutoffHz * 0.85f + 1600.0f * filterEnv, 240.0f, 6800.0f)
                : (prof.variant == 2 ? std::clamp(680.0f + 780.0f * std::sin(std::min(1.0f, age * 6.0f) * 1.57f), 260.0f, 3200.0f)
                                     : std::clamp(macroCutoffHz * 0.75f + 650.0f * filterEnv, 200.0f, 2400.0f));
            voiceFilter.setParameters(cut, prof.variant == 2 ? 2.5f : 1.3f, SVF_ZDF::Mode::LowPass);
            mono = voiceFilter.process(raw) * 0.64f;
            bypassGlobalFilter = true;
            break;
        }

        case ToneVoiceModel::SlapPopBass:
        {
            phase2 = wrapPhase(phase2 + dt * 0.5f);
            const float thumbSub = std::sin(phase2 * kTwoPi) * 0.45f + std::sin(phase * kTwoPi) * 0.70f;
            const float popSnap = polyPulse(phase, dt, 0.15f) * std::exp(-age * 22.0f) * (prof.variant == 1 ? 1.15f : 0.88f);
            const float cut = std::clamp(900.0f + 4600.0f * filterEnv, 280.0f, 9200.0f);
            voiceFilter.setParameters(cut, 2.2f, SVF_ZDF::Mode::LowPass);
            mono = softClipTanh(voiceFilter.process(thumbSub + popSnap) * 1.25f) * 0.62f;
            bypassGlobalFilter = true;
            break;
        }

        case ToneVoiceModel::SynthAcidBass:
        {
            phase2 = wrapPhase(phase2 + dt * 0.5f);
            const float saw = polySaw(phase, dt);
            const float sub = polyPulse(phase2, dt * 0.5f, 0.50f) * prof.subMix;
            const float raw = (prof.variant == 1) ? saw : (saw * 0.75f + sub);
            const float res = (prof.variant == 1) ? std::max(4.5f, macroReso * 2.2f) : std::max(1.8f, macroReso);
            const float baseCut = std::clamp(macroCutoffHz * 0.35f, 120.0f, 2600.0f);
            const float envCut = std::clamp(baseCut + prof.envFilterDepthHz * filterEnv, 140.0f, sr * 0.40f);
            voiceFilter.setParameters(envCut, std::min(8.5f, res), SVF_ZDF::Mode::LowPass);
            mono = softClipTanh(voiceFilter.process(raw) * (prof.variant == 1 ? 1.55f : 1.25f)) * 0.56f;
            bypassGlobalFilter = true;
            break;
        }

        // --------------------------------------------------------------------
        // ARCHI SOLISTI, ENSEMBLE, CORI, TIMPANI & STABS
        // --------------------------------------------------------------------
        case ToneVoiceModel::BowedSoloString:
        {
            const float bowSaw = polySaw(phase, dt);
            const float rosin = nextRandBipolar(rng) * prof.noiseMix * std::min(1.0f, age * 12.0f + 0.3f);
            const float src = bowSaw * 0.78f + rosin;
            const float f1 = formant1.process(src);
            const float f2 = formant2.process(src);
            float bowed = (src * 0.25f + f1 * 0.58f + f2 * 0.36f) * 0.52f;
            if (prof.tremoloDepth > 0.01f)
                bowed *= (1.0f - prof.tremoloDepth * (0.5f + 0.5f * std::sin(lfoPhase * kTwoPi)));
            mono = bowed;
            break;
        }

        case ToneVoiceModel::TimpaniKettle:
        {
            const float p = phase * kTwoPi;
            const float m1 = std::sin(p);
            const float m2 = std::sin(p * 1.50f) * 0.42f * std::exp(-age * 2.6f);
            const float m3 = std::sin(p * 1.98f) * 0.26f * std::exp(-age * 4.5f);
            const float mallet = nextRandBipolar(rng) * transientBurst * 0.22f;
            voiceFilter.setParameters(std::clamp(macroCutoffHz, 280.0f, 1800.0f), 1.2f, SVF_ZDF::Mode::LowPass);
            mono = voiceFilter.process((m1 + m2 + m3) * 0.58f + mallet);
            bypassGlobalFilter = true;
            break;
        }

        case ToneVoiceModel::EnsembleStringsPad:
        {
            phase2 = wrapPhase(phase2 + dt * semiToRatio(+prof.detuneCents * 0.01f));
            phase3 = wrapPhase(phase3 + dt * semiToRatio(-prof.detuneCents * 0.01f));
            phase4 = wrapPhase(phase4 + dt * (prof.octaveMix > 0.1f ? 2.004f : 1.004f));
            const float s1 = polySaw(phase, dt);
            const float s2 = polySaw(phase2, dt);
            const float s3 = polySaw(phase3, dt);
            const float s4 = polySaw(phase4, dt) * (prof.octaveMix > 0.1f ? 0.55f : 0.75f);
            mono = (s1 + s2 + s3 + s4) * 0.15f;
            stereoSpread = (s2 - s3 + s1 - s4) * 0.14f;
            break;
        }

        case ToneVoiceModel::ChoirFormant:
        {
            phase2 = wrapPhase(phase2 + dt * semiToRatio(+prof.detuneCents * 0.01f));
            phase3 = wrapPhase(phase3 + dt * semiToRatio(-prof.detuneCents * 0.01f));
            const float vocalOsc = (polySaw(phase, dt) + polySaw(phase2, dt) + polySaw(phase3, dt)) * 0.34f
                                 + nextRandBipolar(rng) * prof.noiseMix;
            const float v1 = formant1.process(vocalOsc);
            const float v2 = formant2.process(vocalOsc);
            mono = (v1 * 0.78f + v2 * 0.52f + vocalOsc * 0.10f) * 0.72f;
            stereoSpread = (polySaw(phase2, dt) - polySaw(phase3, dt)) * 0.08f;
            break;
        }

        case ToneVoiceModel::OrchestraHitStab:
        {
            phase2 = wrapPhase(phase2 + dt * semiToRatio(static_cast<float>(prof.chordSemi1)));
            phase3 = wrapPhase(phase3 + dt * semiToRatio(static_cast<float>(prof.chordSemi2)));
            phase4 = wrapPhase(phase4 + dt * (prof.chordSemi3 > 0 ? semiToRatio(static_cast<float>(prof.chordSemi3)) : 0.5f));

            float stab = 0.0f;
            if (prof.variant == 1) // D05 House Organ Triad
            {
                stab = (std::sin(phase * kTwoPi) + std::sin(phase * kTwoPi * 2.0f) * 0.55f
                      + std::sin(phase2 * kTwoPi) + std::sin(phase3 * kTwoPi) + std::sin(phase4 * kTwoPi) * 0.6f) * 0.38f;
            }
            else
            {
                stab = (polySaw(phase, dt) + polySaw(phase2, dt) + polySaw(phase3, dt)
                      + (prof.chordSemi3 > 0 ? polySaw(phase4, dt) : std::sin(phase4 * kTwoPi) * 0.8f)) * 0.34f
                     + nextRandBipolar(rng) * transientBurst * 0.18f;
            }
            const float cut = std::clamp(macroCutoffHz * 0.65f + prof.envFilterDepthHz * filterEnv, 320.0f, sr * 0.42f);
            voiceFilter.setParameters(cut, std::max(1.2f, macroReso), SVF_ZDF::Mode::LowPass);
            mono = softClipTanh(voiceFilter.process(stab) * (1.25f + prof.saturation * 0.8f)) * 0.68f;
            bypassGlobalFilter = true;
            break;
        }

        // --------------------------------------------------------------------
        // OTTONI, SAX, CLARINETTO & FLAUTI / PIPE
        // --------------------------------------------------------------------
        case ToneVoiceModel::BrassHorn:
        {
            phase2 = wrapPhase(phase2 + dt * (prof.detuneCents > 0.5f ? semiToRatio(+prof.detuneCents * 0.01f) : 1.003f));
            const float raw = polySaw(phase, dt) * 0.58f + polySaw(phase2, dt) * 0.44f;
            const float flareOpen = std::min(1.0f, age * 36.0f) * filterEnv;
            const float cut = std::clamp(macroCutoffHz * 0.45f + prof.envFilterDepthHz * flareOpen, 220.0f, sr * 0.42f);
            voiceFilter.setParameters(cut, 1.55f, SVF_ZDF::Mode::LowPass);
            mono = voiceFilter.process(raw) * 0.54f;
            bypassGlobalFilter = true;
            break;
        }

        case ToneVoiceModel::MutedTrumpet:
        {
            const float raw = polySaw(phase, dt) * 0.65f + polyPulse(phase, dt, 0.30f) * 0.35f;
            const float f1 = formant1.process(raw);
            const float f2 = formant2.process(raw);
            mono = (f1 * 0.72f + f2 * 0.52f + raw * 0.12f) * 0.55f;
            break;
        }

        case ToneVoiceModel::SaxophoneReed:
        {
            const float reed = polySaw(phase, dt) * 0.55f + polyPulse(phase, dt, 0.38f) * 0.45f;
            const float breath = nextRandBipolar(rng) * prof.noiseMix;
            const float f1 = formant1.process(reed + breath);
            const float f2 = formant2.process(reed);
            mono = softClipTanh((reed * 0.24f + f1 * 0.62f + f2 * 0.34f) * 1.25f) * 0.50f;
            break;
        }

        case ToneVoiceModel::ClarinetHollow:
        {
            // Cilindro a bocca chiusa: quasi solo armoniche dispari (50% square morbida)
            const float odd = polyPulse(phase, dt, 0.50f);
            const float chiff = nextRandBipolar(rng) * prof.noiseMix * std::exp(-age * 16.0f);
            voiceFilter.setParameters(std::clamp(macroCutoffHz, 700.0f, 3400.0f), 1.15f, SVF_ZDF::Mode::LowPass);
            mono = voiceFilter.process(odd * 0.56f + chiff);
            bypassGlobalFilter = true;
            break;
        }

        case ToneVoiceModel::AiryFlutePipe:
        {
            const float overblown = std::sin(phase * kTwoPi * 2.0f) * (0.09f + 0.14f * vel);
            const float pipe = std::sin(phase * kTwoPi) + overblown;
            const float attackChiff = std::min(1.0f, 0.25f + std::exp(-age * 24.0f) * 2.4f);
            const float air = breathFilter.process(nextRandBipolar(rng)) * prof.noiseMix * attackChiff;
            mono = pipe * 0.42f + air * 0.55f;
            break;
        }

        // --------------------------------------------------------------------
        // SYNTH LEADS & SYNTH PADS
        // --------------------------------------------------------------------
        case ToneVoiceModel::LeadSynthCustom:
        {
            float raw = 0.0f;
            if (prof.variant == 0) // Square / 8-bit
            {
                raw = polyPulse(phase, dt, 0.50f) * 0.55f + polyPulse(wrapPhase(phase * 1.002f), dt, 0.25f) * 0.25f;
            }
            else if (prof.variant == 6) // Fifths Lead
            {
                phase2 = wrapPhase(phase2 + dt * 1.4983f);
                raw = (polySaw(phase, dt) + polySaw(phase2, dt)) * 0.45f;
            }
            else if (prof.variant == 7) // Bass & Lead
            {
                phase2 = wrapPhase(phase2 + dt * 0.5f);
                raw = polyPulse(phase2, dt * 0.5f, 0.50f) * 0.50f + polySaw(phase, dt) * 0.48f;
            }
            else if (prof.variant == 9 || prof.variant == 1) // Supersaw / Trance
            {
                phase2 = wrapPhase(phase2 + dt * semiToRatio(+prof.detuneCents * 0.01f));
                phase3 = wrapPhase(phase3 + dt * semiToRatio(-prof.detuneCents * 0.01f));
                phase4 = wrapPhase(phase4 + dt * (prof.octaveMix > 0.1f ? 2.0f : 1.003f));
                const float s1 = polySaw(phase, dt);
                const float s2 = polySaw(phase2, dt);
                const float s3 = polySaw(phase3, dt);
                const float s4 = polySaw(phase4, dt) * 0.45f;
                raw = (s1 + s2 + s3 + s4) * 0.30f;
                stereoSpread = (s2 - s3) * 0.16f;
            }
            else if (prof.variant == 2) // Calliope flute lead
            {
                raw = std::sin(phase * kTwoPi) * 0.65f + polySaw(phase, dt) * 0.20f + nextRandBipolar(rng) * prof.noiseMix * 0.4f;
            }
            else if (prof.variant == 5) // Voice Lead
            {
                const float s = polySaw(phase, dt) * 0.65f;
                raw = formant1.process(s) * 0.7f + formant2.process(s) * 0.5f + s * 0.2f;
            }
            else if (prof.variant == 12) // Sine Lead
            {
                raw = std::sin(phase * kTwoPi) * 0.78f + std::sin(phase * kTwoPi * 2.0f) * 0.12f;
            }
            else
            {
                raw = polySaw(phase, dt) * 0.62f + nextRandBipolar(rng) * prof.noiseMix * std::exp(-age * 20.0f);
                if (prof.saturation > 0.1f)
                    raw = softClipTanh(raw * (1.2f + prof.saturation * 2.5f));
            }
            if (prof.variant == 8 || prof.variant == 11) // EDM Pluck o Acid Lead
            {
                const float c = std::clamp(macroCutoffHz * 0.35f + prof.envFilterDepthHz * filterEnv, 180.0f, sr * 0.42f);
                voiceFilter.setParameters(c, prof.defaultResonance, SVF_ZDF::Mode::LowPass);
                mono = voiceFilter.process(raw) * 0.55f;
                bypassGlobalFilter = true;
            }
            else
            {
                mono = raw * 0.48f;
            }
            break;
        }

        case ToneVoiceModel::SynthPadAtmospheric:
        {
            phase2 = wrapPhase(phase2 + dt * semiToRatio(+prof.detuneCents * 0.01f));
            phase3 = wrapPhase(phase3 + dt * semiToRatio(-prof.detuneCents * 0.01f));
            const float padL = polySaw(phase2, dt);
            const float padR = polySaw(phase3, dt);
            float pad = (polySaw(phase, dt) + padL + padR) * 0.16f;
            stereoSpread = (padL - padR) * 0.18f;

            if (prof.variant == 0) // Fantasy / Crystal bell attack + warm bed
            {
                const float crystal = std::sin(phase * kTwoPi * 3.5f) * std::exp(-age * 3.5f) * 0.30f;
                pad += crystal;
            }
            else if (prof.variant == 3) // Choir Pad
            {
                pad = (formant1.process(pad) + formant2.process(pad)) * 0.72f + pad * 0.25f;
            }
            else if (prof.variant == 7) // Sweep Pad
            {
                const float sweepCut = 420.0f + 3600.0f * (0.5f + 0.5f * std::sin(age * 1.8f));
                voiceFilter.setParameters(std::clamp(sweepCut, 180.0f, sr * 0.40f), 3.1f, SVF_ZDF::Mode::LowPass);
                pad = voiceFilter.process(pad * 1.45f);
                bypassGlobalFilter = true;
            }
            else if (prof.variant >= 8) // Rain FX / Sci-Fi Sparkle
            {
                const float sparkle = std::sin(phase * kTwoPi * (2.5f + 1.5f * std::sin(age * 9.0f))) * 0.16f;
                pad += sparkle;
            }
            mono = pad;
            break;
        }

        // --------------------------------------------------------------------
        // INDIAN, ETHNIC, BAGPIPE, BANJO, KOTO, KALIMBA, STEEL DRUMS
        // --------------------------------------------------------------------
        case ToneVoiceModel::SitarSympathetic:
        {
            delaySamplesF = std::clamp(sr / std::max(30.0f, curFreq) - 0.5f, 4.0f, static_cast<float>(kKarplusMaxDelay - 4));
            const float plucked = renderKarplusStep(macroCutoffHz, 0.9955f, 0.05f);
            // Jawari curved bridge buzzing fold + sympathetic fifth drone
            const float jawari = std::sin(plucked * 3.4f) * 0.36f + plucked * 0.72f;
            phase2 = wrapPhase(phase2 + dt * 1.4983f);
            const float symp = std::sin(phase2 * kTwoPi) * 0.12f * (prof.variant == 1 ? 1.8f : 0.75f);
            mono = (jawari + symp) * 0.60f;
            break;
        }

        case ToneVoiceModel::TablaMembrane:
        {
            // Tamburo indiano accordato: overtone armonici caratteristici + schiocco dita
            const float p = phase * kTwoPi;
            const float skin = std::sin(p) + std::sin(p * 1.58f) * 0.44f * std::exp(-age * 7.5f)
                             + std::sin(p * 2.0f) * 0.32f * std::exp(-age * 4.5f);
            const float finger = nextRandBipolar(rng) * transientBurst * 0.24f;
            mono = (skin * 0.44f + finger);
            break;
        }

        case ToneVoiceModel::BagpipeDrone:
        {
            // Cornamusa continua: 2 bordoni (-12st, -5st) + chanter nasal
            phase2 = wrapPhase(phase2 + dt * 0.50f);
            phase3 = wrapPhase(phase3 + dt * 0.74915f);
            const float drones = (polySaw(phase2, dt * 0.5f) + polyPulse(phase3, dt * 0.75f, 0.32f)) * 0.24f;
            const float chanterRaw = polyPulse(phase, dt, 0.28f) * 0.65f + polySaw(phase, dt) * 0.35f;
            const float chanter = formant1.process(chanterRaw) * 0.65f + formant2.process(chanterRaw) * 0.42f;
            mono = (drones + chanter) * 0.52f;
            break;
        }

        case ToneVoiceModel::BanjoKotoKalimba:
        {
            if (prof.variant == 3) // Kalimba: lamina legno morbida + plink breve 3.2x
            {
                const float plink = std::sin(phase * kTwoPi * 3.20f) * std::exp(-age * 38.0f) * 0.48f;
                mono = (std::sin(phase * kTwoPi) + plink) * 0.50f + nextRandBipolar(rng) * transientBurst * 0.08f;
            }
            else
            {
                delaySamplesF = std::clamp(sr / std::max(30.0f, curFreq) - 0.5f, 4.0f, static_cast<float>(kKarplusMaxDelay - 4));
                const float damp = (prof.variant == 0 || prof.variant == 1) ? 0.962f : 0.991f;
                float s = renderKarplusStep(macroCutoffHz, damp, 0.0f);
                if (prof.variant == 0) // Banjo nasal bridge resonance
                    s = s * 0.45f + formant1.process(s) * 0.95f;
                mono = s * 0.76f;
            }
            break;
        }

        case ToneVoiceModel::SteelDrumPan:
        {
            const float p = phase * kTwoPi;
            const float pan = std::sin(p) + std::sin(p * 2.0f) * 0.52f * std::exp(-age * 4.2f)
                            + std::sin(p * 3.01f) * 0.22f * std::exp(-age * 8.5f);
            mono = pan * 0.44f + nextRandBipolar(rng) * transientBurst * 0.14f;
            break;
        }

        // --------------------------------------------------------------------
        // DANCE VOICES & GM PERCUSSION / SFX (112..127)
        // --------------------------------------------------------------------
        case ToneVoiceModel::DanceWobbleBass:
        {
            phase2 = wrapPhase(phase2 + dt * 0.5f);
            const float sub = polyPulse(phase2, dt * 0.5f, 0.50f) * 0.55f + polySaw(phase, dt) * 0.65f;
            const float wobCut = std::clamp(160.0f + macroCutoffHz * (0.25f + 0.75f * (0.5f + 0.5f * std::sin(lfoPhase * kTwoPi))),
                                            110.0f, sr * 0.40f);
            voiceFilter.setParameters(wobCut, std::clamp(macroReso * 2.2f, 2.5f, 7.5f), SVF_ZDF::Mode::LowPass);
            mono = softClipTanh(voiceFilter.process(sub) * 1.45f) * 0.58f;
            bypassGlobalFilter = true;
            break;
        }

        case ToneVoiceModel::DanceSubDrop808:
        {
            const float body = std::sin(phase * kTwoPi);
            const float harm = std::sin(phase * kTwoPi * 2.0f) * 0.22f;
            const float click = nextRandBipolar(rng) * transientBurst * (prof.variant == 1 ? 0.14f : 0.06f);
            mono = softClipTanh((body + harm) * (1.25f + prof.saturation * 1.4f)) * 0.68f + click;
            break;
        }

        case ToneVoiceModel::DanceFxRiser:
        {
            const float riseFactor = std::min(1.0f, age / 2.2f);
            const float riserPitch = curFreq * (0.5f + 3.5f * riseFactor * riseFactor);
            const float riserDt = std::min(0.42f, riserPitch * invSr);
            phase2 = wrapPhase(phase2 + riserDt);
            const float n = nextRandBipolar(rng) * 0.45f;
            const float raw = polySaw(phase2, riserDt) * 0.55f + n;
            const float c = std::clamp(220.0f + riseFactor * 10500.0f, 180.0f, sr * 0.42f);
            voiceFilter.setParameters(c, 3.6f, SVF_ZDF::Mode::BandPass);
            mono = voiceFilter.process(raw) * (0.45f + 0.45f * riseFactor);
            bypassGlobalFilter = true;
            break;
        }

        case ToneVoiceModel::GmPitchedNoiseSfx:
        {
            const int sfx = prof.variant; // 0..15 corrisponde a GM 112..127
            if (sfx == 0 || sfx == 1 || sfx == 2) // 112 Tinkle Bell / 113 Agogo / 114 Steel Drums
            {
                const float r2 = sfx == 1 ? 1.50f : (sfx == 0 ? 2.756f : 2.0f);
                mono = (std::sin(phase * kTwoPi) + std::sin(phase * kTwoPi * r2) * 0.48f) * 0.44f;
            }
            else if (sfx == 3) // 115 Woodblock
            {
                mono = (std::sin(phase * kTwoPi * 2.0f) * std::exp(-age * 28.0f)
                      + std::sin(phase * kTwoPi * 3.1f) * std::exp(-age * 45.0f) * 0.6f) * 0.65f;
            }
            else if (sfx == 4 || sfx == 5 || sfx == 6) // 116 Taiko / 117 Melodic Tom / 118 Synth Drum
            {
                const float pDrop = (sfx == 4 ? 0.55f : 1.0f) * curFreq * (1.0f + (sfx == 6 ? 2.2f : 0.9f) * std::exp(-age * 16.0f));
                phase2 = wrapPhase(phase2 + std::min(0.42f, pDrop * invSr));
                mono = std::sin(phase2 * kTwoPi) * 0.68f + nextRandBipolar(rng) * transientBurst * 0.22f;
            }
            else if (sfx == 7) // 119 Reverse Cymbal (swell crescendo di piatto filtrato)
            {
                const float swell = std::min(1.0f, age / 0.85f);
                const float cym = nextRandBipolar(rng) * 0.65f + polyPulse(phase, dt, 0.5f) * 0.35f;
                voiceFilter.setParameters(std::clamp(1800.0f + swell * 7500.0f, 500.0f, sr * 0.42f), 2.0f, SVF_ZDF::Mode::HighPass);
                mono = voiceFilter.process(cym) * swell * 0.55f;
                bypassGlobalFilter = true;
            }
            else if (sfx == 8 || sfx == 9) // 120 Guitar Fret / 121 Breath Noise
            {
                voiceFilter.setParameters(sfx == 8 ? 3200.0f : 1900.0f, 2.8f, SVF_ZDF::Mode::BandPass);
                mono = voiceFilter.process(nextRandBipolar(rng)) * (sfx == 8 ? std::exp(-age * 24.0f) : 0.75f);
                bypassGlobalFilter = true;
            }
            else if (sfx == 10) // 122 Seashore (onda marina oscillante filtrata)
            {
                const float waveEnv = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(age * 1.4f));
                voiceFilter.setParameters(320.0f + 1600.0f * waveEnv, 1.4f, SVF_ZDF::Mode::BandPass);
                mono = voiceFilter.process(nextRandBipolar(rng)) * waveEnv * 0.72f;
                bypassGlobalFilter = true;
            }
            else if (sfx == 11) // 123 Bird Tweet
            {
                const float chirpHz = 1850.0f + 1350.0f * std::sin(age * 48.0f) + 600.0f * std::sin(age * 13.0f);
                phase2 = wrapPhase(phase2 + std::clamp(chirpHz * invSr, 0.01f, 0.42f));
                mono = std::sin(phase2 * kTwoPi) * (std::fmod(age, 0.22f) < 0.14f ? 0.50f : 0.05f);
            }
            else if (sfx == 12) // 124 Telephone Ring (trillo classico 20Hz su doppio tono 440+480Hz)
            {
                const bool ringGate = std::fmod(age, 0.90f) < 0.42f;
                const float mod20 = 0.5f + 0.5f * std::sin(age * 20.0f * kTwoPi);
                phase2 = wrapPhase(phase2 + 440.0f * invSr);
                phase3 = wrapPhase(phase3 + 480.0f * invSr);
                mono = ringGate ? (std::sin(phase2 * kTwoPi) + std::sin(phase3 * kTwoPi)) * mod20 * 0.32f : 0.0f;
            }
            else if (sfx == 13) // 125 Helicopter
            {
                const float rotor = 0.25f + 0.75f * std::pow(0.5f + 0.5f * std::sin(age * 18.0f * kTwoPi), 2.5f);
                voiceFilter.setParameters(420.0f, 1.6f, SVF_ZDF::Mode::LowPass);
                mono = voiceFilter.process(nextRandBipolar(rng) * 0.85f + std::sin(phase * 0.5f * kTwoPi) * 0.25f) * rotor;
                bypassGlobalFilter = true;
            }
            else if (sfx == 14) // 126 Applause
            {
                const float burst = (std::fmod(age * 19.0f, 1.0f) < 0.35f) ? 1.0f : 0.55f;
                voiceFilter.setParameters(2100.0f, 1.1f, SVF_ZDF::Mode::BandPass);
                mono = voiceFilter.process(nextRandBipolar(rng)) * burst * 0.82f;
                bypassGlobalFilter = true;
            }
            else // 127 Gunshot
            {
                const float crack = nextRandBipolar(rng) * std::exp(-age * 7.5f);
                const float boom = std::sin(phase * 0.25f * kTwoPi) * std::exp(-age * 12.0f);
                mono = softClipTanh((crack * 1.4f + boom * 0.8f) * 1.6f) * 0.65f;
            }
            break;
        }

        default:
            mono = std::sin(phase * kTwoPi) * 0.42f;
            break;
    }

    // Applica filtro timbrico macro globale dell'utente (manopola Cutoff & Resonance)
    if (!bypassGlobalFilter)
    {
        // Il parametro morph permette di schiarire o scaldare delicatamente qualunque strumento
        const float effCut = std::clamp(macroCutoffHz * (0.72f + morph * 0.62f), 90.0f, sr * 0.43f);
        const float effRes = std::clamp(macroReso, 0.5f, 8.5f);
        voiceFilter.setParameters(effCut, effRes, SVF_ZDF::Mode::LowPass);
        mono = voiceFilter.process(mono);
    }

    // DC blocker leggero per sicurezza dopo waveshaper/PWM/formanti
    const float dcCleaned = mono - dcPrevIn + 0.995f * dcPrevOut;
    dcPrevIn = mono;
    dcPrevOut = sanitizeSample(dcCleaned);

    const float shaped = dcCleaned * env;
    const float sampleL = sanitizeSample((shaped + stereoSpread * env) * panL * 0.88f);
    const float sampleR = sanitizeSample((shaped - stereoSpread * env) * panR * 0.88f);

    outL += sampleL;
    outR += sampleR;

    (void) macroDecaySec;
}

} // namespace mimo::dsp::ct200
