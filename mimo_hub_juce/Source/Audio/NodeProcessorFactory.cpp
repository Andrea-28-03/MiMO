#include "NodeProcessorFactory.h"
#include "AudioDSP.h"
#include "Modules/Instruments/SingleSamplerVoice.h"
#include "Modules/Instruments/SamplerSuiteVoices.h"
#include "Modules/Effects/ParallelLibraryModules.h"
#include "Modules/Plugins/CmajorJitRuntime.h"
#include "Modules/Instruments/VocalAudioTrackNode.h"

namespace mimo::audio
{

std::unique_ptr<NodeAudioProcessor> NodeProcessorFactory::createProcessorForNode(
    const juce::String& id, const juce::String& label, const juce::String& category, const juce::String& engine)
{
    const juce::String full = (id + " " + label + " " + category + " " + engine).toLowerCase();

    // 0. Synth interno per Tastiera MIDI USB (uscita audio:out dedicata)
    if (id.startsWithIgnoreCase("hw-midi-keyboard"))
    {
        auto kbdVoice = std::make_unique<dsp::MelodicSynthVoice>();
        kbdVoice->setIsPianoFelt(true);
        return kbdVoice;
    }

    // 1. Voci Singole Percussioni Pre-Configurate (Fase 7.2 & 13.1 DaisySP)
    if (id.startsWithIgnoreCase("drum-voice-daisy") || engine.containsIgnoreCase("daisy") || id.startsWithIgnoreCase("daisy-drum")
        || id == "drum-voice-kick808" || id == "drum-voice-kick-acoustic" || id == "drum-voice-snare" || id == "drum-voice-hihat")
    {
        auto drm = std::make_unique<dsp::DaisyDrumVoice>();
        if (id.containsIgnoreCase("kick808") || id.containsIgnoreCase("sub-kick"))
            drm->setMode(dsp::DaisyDrumVoice::SubVoice::Kick808);
        else if (id.containsIgnoreCase("snare"))
            drm->setMode(dsp::DaisyDrumVoice::SubVoice::Snare);
        else if (id.containsIgnoreCase("hihat") || id.containsIgnoreCase("hat"))
            drm->setMode(dsp::DaisyDrumVoice::SubVoice::HiHat);
        else if (id.containsIgnoreCase("punch") || id.containsIgnoreCase("acoustic") || id.containsIgnoreCase("kick-acoustic"))
            drm->setMode(dsp::DaisyDrumVoice::SubVoice::PunchKick);
        else
            drm->setMode(dsp::DaisyDrumVoice::SubVoice::FullKit);
        return drm;
    }

    if (id.startsWithIgnoreCase("drum-voice-"))
    {
        auto drm = std::make_unique<dsp::AnalogDrumKit>();
        if (id.containsIgnoreCase("kick808"))               drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Kick808);
        else if (id.containsIgnoreCase("kick-acoustic"))    drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::KickAcoustic);
        else if (id.containsIgnoreCase("snare"))            drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Snare);
        else if (id.containsIgnoreCase("clap"))             drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Clap);
        else if (id.containsIgnoreCase("hihat") || id.containsIgnoreCase("hat")) drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::HiHat);
        else if (id.containsIgnoreCase("tom"))              drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Tom);
        else if (id.containsIgnoreCase("cymbal"))           drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Cymbal);
        else if (id.containsIgnoreCase("wood"))             drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::WoodShaker);
        return drm;
    }

    // 2. Moduli Buddy Suite, Generativi & Companion (Fase 14 & Priorità)
    if (id.startsWithIgnoreCase("buddy-bpm") || full.contains("buddy bpm") || full.contains("master bpm"))
        return std::make_unique<dsp::BuddyBpmNode>();
    if (id.startsWithIgnoreCase("buddy-steps") || full.contains("buddy steps") || full.contains("master steps"))
        return std::make_unique<dsp::BuddyStepsNode>();
    if (id.startsWithIgnoreCase("buddy-chord") || full.contains("buddy accordo") || full.contains("buddy chord"))
        return std::make_unique<dsp::BuddyChordNode>();
    if (id.startsWithIgnoreCase("buddy-math") || full.contains("buddy math") || full.contains("calcoli blender"))
        return std::make_unique<dsp::BuddyMathNode>();
    if (id.startsWithIgnoreCase("buddy-invert") || full.contains("buddy invert") || full.contains("inverti polarit"))
        return std::make_unique<dsp::BuddyInvertNode>();
    if (id.startsWithIgnoreCase("buddy-number") || full.contains("buddy numero") || full.contains("buddy number"))
        return std::make_unique<dsp::BuddyNumberNode>();
    if (id.startsWithIgnoreCase("buddy-grids") || full.contains("grids") || full.contains("topographic"))
        return std::make_unique<dsp::GridsDrummerNode>();
    if (id.startsWithIgnoreCase("buddy-marbles") || full.contains("marbles") || full.contains("deja vu") || full.contains("dejavu"))
        return std::make_unique<dsp::MarblesMelodyNode>();
    if (id.startsWithIgnoreCase("buddy-stochas") || full.contains("stochas") || full.contains("probabil"))
        return std::make_unique<dsp::StochasSequencerNode>();
    if (id.startsWithIgnoreCase("buddy-parsimonious") || full.contains("parsimonious") || full.contains("voice leading"))
        return std::make_unique<dsp::ParsimoniousChordNode>();
    if (id.startsWithIgnoreCase("buddy-vocal-sketch") || full.contains("vocal sketch") || full.contains("canticchia"))
        return std::make_unique<dsp::VocalSketchBuddyNode>();
    if (id.startsWithIgnoreCase("buddy-euclidean"))
        return std::make_unique<dsp::EuclideanTriggerNode>();
    if (id.startsWithIgnoreCase("util-trig-router"))
        return std::make_unique<dsp::TriggerRouterNode>();
    if (id.startsWithIgnoreCase("util-trig-button"))
        return std::make_unique<dsp::TriggerButtonNode>();

    if (id.startsWithIgnoreCase("buddy-style-director"))
        return std::make_unique<dsp::BuddyStyleDirectorNode>();
    if (id.startsWithIgnoreCase("buddy-drummer"))
        return std::make_unique<dsp::BuddyDrummerNode>();
    if (id.startsWithIgnoreCase("buddy-bass"))
        return std::make_unique<dsp::BuddyBassistNode>();
    if (id.startsWithIgnoreCase("buddy-piano"))
        return std::make_unique<dsp::BuddyPianoNode>();
    if (id.startsWithIgnoreCase("buddy-guitar"))
        return std::make_unique<dsp::BuddyGuitaristNode>();
    if (id.startsWithIgnoreCase("buddy-melody"))
        return std::make_unique<dsp::BuddyMelodistNode>();

    // 3. Moduli Mixer / Traccia Canzone / Sequencer / Arpeggiatore / Accordi / Master Clock
    if (id.startsWithIgnoreCase("node-song-mixer") || id.startsWithIgnoreCase("mixer") || full.contains("song part mixer") || full.contains("mixer"))
        return std::make_unique<dsp::SongPartMixerProcessor>();
    if (id.startsWithIgnoreCase("node-submaster") || full.contains("sub-master") || full.contains("submaster"))
        return std::make_unique<dsp::SubMasterProcessor>();
    if (id.startsWithIgnoreCase("util-circle-sequencer") || full.contains("circle"))
        return std::make_unique<dsp::CircleSequencerNode>();
    if (id.startsWithIgnoreCase("util-drum-grid-sequencer") || full.contains("drum grid") || full.contains("drum-grid"))
        return std::make_unique<dsp::DrumGridSequencerNode>();
    if (id.startsWithIgnoreCase("util-piano-roll") || full.contains("piano roll") || full.contains("piano-roll"))
        return std::make_unique<dsp::PianoRollNode>();
    if (id.startsWithIgnoreCase("util-arpeggiator") || id.startsWithIgnoreCase("arp-") || label.containsIgnoreCase("arpeggiat"))
        return std::make_unique<dsp::ArpeggiatorNode>();
    if (id.startsWithIgnoreCase("track-node") || id.startsWithIgnoreCase("util-step-sequencer") || label.containsIgnoreCase("step sequencer"))
        return std::make_unique<dsp::StepSequencerNode>();
    if (id.startsWithIgnoreCase("util-chord") || full.contains("chord"))
        return std::make_unique<dsp::ChordGeneratorNode>();
    if (id.startsWithIgnoreCase("util-harmonic-brain") || full.contains("harmonic intelligence") || full.contains("scale awareness"))
        return std::make_unique<dsp::HarmonicDirectorNode>();
    if (id.startsWithIgnoreCase("util-clocked-master") || id.startsWithIgnoreCase("util-master-clock") || full.contains("master clock") || full.contains("clocked"))
        return std::make_unique<dsp::ClockedMasterNode>();
    if (id.startsWithIgnoreCase("util-phrase-director") || full.contains("phrase-seq") || full.contains("song director"))
        return std::make_unique<dsp::PhraseDirectorNode>();

    if (id.startsWithIgnoreCase("hw-mvave") || id.startsWithIgnoreCase("ins-mvave") || full.contains("fm-1") || full.contains("fm1") || full.contains("mvave"))
        return std::make_unique<dsp::MvaveFm1Bridge>();

    if (id.startsWithIgnoreCase("ext-vst3-"))
        return std::make_unique<dsp::Vst3BridgeProcessor>(id.startsWithIgnoreCase("ext-vst3-inst"));

    if (id.startsWithIgnoreCase("ext-lua-"))
        return std::make_unique<dsp::LuaScriptNode>(true);
    if (id.startsWithIgnoreCase("cmaj-") || engine.containsIgnoreCase("cmajor"))
    {
        auto cmaj = std::make_unique<dsp::CmajorJitNode>();
        juce::String dummyErr;
        cmaj->compileCmajorSource(dsp::CmajorJitNode::getDefaultTemplateSource(), dummyErr);
        return cmaj;
    }

    if (id.startsWithIgnoreCase("inst-vocal-track") || full.contains("vocal & audio track") || full.contains("vocal track"))
        return std::make_unique<dsp::VocalAudioTrackNode>();

    if (id.startsWithIgnoreCase("util-midi-player") || full.contains("midi groove"))
        return std::make_unique<dsp::MidiGroovePlayerNode>();
    if (id.startsWithIgnoreCase("fx-ir-convolver") || full.contains("ir convolver"))
        return std::make_unique<dsp::SpaceIrConvolverNode>();
    if (id.startsWithIgnoreCase("ins-wavetable-synth") || full.contains("wavetable morph"))
        return std::make_unique<dsp::WavetableMorphSynthVoice>();
    if (id.startsWithIgnoreCase("ins-pad-rack") || full.contains("pad rack"))
        return std::make_unique<dsp::SamplePadRackVoice>();
    if (id.startsWithIgnoreCase("ins-beat-slicer") || full.contains("beat slicer"))
        return std::make_unique<dsp::BeatSlicerVoice>();
    if (id.startsWithIgnoreCase("ins-granular-cloud") || full.contains("granular cloud"))
        return std::make_unique<dsp::GranularCloudVoice>();
    if (id.startsWithIgnoreCase("ins-single-sampler") || id.startsWithIgnoreCase("ins-folder-sampler")
        || full.contains("single sampler") || full.contains("folder sampler"))
        return std::make_unique<dsp::SingleSamplerVoice>();

    if (id.startsWithIgnoreCase("ins-bank-all") || id.startsWithIgnoreCase("ins-cat-")
        || id.startsWithIgnoreCase("ins-ct") || engine.containsIgnoreCase("sound bank")
        || engine.containsIgnoreCase("mimo universal") || engine.containsIgnoreCase("mimo sf2")
        || engine.containsIgnoreCase("ct-s200") || engine.containsIgnoreCase("soundfont")
        || engine.containsIgnoreCase("sf2"))
    {
        const int lockedCatId = dsp::MiMOSoundBank::instance().resolveCatalogCategoryId(id);
        return std::make_unique<dsp::SoundFontInstrumentProcessor>(lockedCatId);
    }

    if (id.startsWithIgnoreCase("ins-wind-theremin") || full.contains("windscape"))
        return std::make_unique<dsp::WindscapeVoice>();
    if (id.startsWithIgnoreCase("ins-aeolian-harp") || full.contains("arpa eolica"))
        return std::make_unique<dsp::AeolianHarpVoice>();
    if (id.startsWithIgnoreCase("ins-wind-hybrid") || full.contains("eolo hybrid"))
        return std::make_unique<dsp::EoloHybridVoice>();
    if (full.contains("theremin")) return std::make_unique<dsp::Theremin3DVoice>();
    if (full.contains("karplus") || full.contains("pluck") || full.contains("kalimba") || full.contains("box") || full.contains("carillon"))
        return std::make_unique<dsp::KarplusPluckVoice>();
    if (full.contains("felt") || full.contains("piano"))
    {
        auto piano = std::make_unique<dsp::MelodicSynthVoice>();
        piano->setIsPianoFelt(true);
        return piano;
    }
    if (full.contains("daisy") || id.startsWithIgnoreCase("ins-daisy-drum"))
        return std::make_unique<dsp::DaisyDrumVoice>();
    if (full.contains("drum") || full.contains("kit") || full.contains("toy") || full.contains("percuss") || full.contains("cassa"))
        return std::make_unique<dsp::AnalogDrumKit>();
    if (full.contains("synth") || full.contains("va") || full.contains("lead") || full.contains("bass") || full.contains("chalk"))
        return std::make_unique<dsp::MelodicSynthVoice>();
    if (full.contains("saturaz") || full.contains("drive") || full.contains("soft") || full.contains("overdrive"))
        return std::make_unique<dsp::SoftSaturatorNode>();
    if (full.contains("bitcrush") || full.contains("crush") || full.contains("lofi"))
        return std::make_unique<dsp::BitcrushNode>();
    if (full.contains("autotune") || full.contains("pitch correct") || id.startsWithIgnoreCase("fx-autotune"))
        return std::make_unique<dsp::AutotunePitchNode>();
    if (full.contains("shuffler") || full.contains("stutter") || full.contains("glitch") || id.startsWithIgnoreCase("fx-shuffler"))
        return std::make_unique<dsp::BufferShufflerNode>();
    if (full.contains("ms20") || full.contains("ms-20") || full.contains("sallen") || id.startsWithIgnoreCase("fx-ms20"))
        return std::make_unique<dsp::MS20AcidFilterNode>();
    if (full.contains("formant") || full.contains("vowel") || id.startsWithIgnoreCase("fx-formant"))
        return std::make_unique<dsp::FormantVowelFilterNode>();
    if (full.contains("comb") || full.contains("modal") || full.contains("resonator") || id.startsWithIgnoreCase("fx-comb"))
        return std::make_unique<dsp::ModalCombResonatorNode>();
    if (full.contains("soap") || full.contains("phaser") || id.startsWithIgnoreCase("fx-soap"))
        return std::make_unique<dsp::SoapPhaserFilterNode>();
    if (full.contains("capacitor") || full.contains("tilt") || id.startsWithIgnoreCase("fx-capacitor"))
        return std::make_unique<dsp::CapacitorTiltFilterNode>();
    if (id.startsWithIgnoreCase("fx-compressor") || full.contains("compressor") || full.contains("sidechain"))
        return std::make_unique<dsp::CompressorSidechainNode>();
    if (id.startsWithIgnoreCase("fx-parametric-eq") || full.contains("parametric eq"))
        return std::make_unique<dsp::ParametricEqNode>();
    if (full.contains("moog") || full.contains("ladder")) return std::make_unique<dsp::MoogLadderNode>();
    if (full.contains("chorus") || full.contains("bbd") || full.contains("ensemble")) return std::make_unique<dsp::BBDChorusNode>();
    if (full.contains("filtro") || full.contains("filter") || full.contains("svf") || full.contains("naif")) return std::make_unique<dsp::SVFFilterNode>();
    if (full.contains("eco") || full.contains("delay") || full.contains("nastro")) return std::make_unique<dsp::StereoTapeDelay>();
    if (full.contains("riverbero") || full.contains("reverb") || full.contains("fdn") || full.contains("cattedrale")) return std::make_unique<dsp::LushReverb>();
    if (full.contains("lfo") || full.contains("mod_lfo")) return std::make_unique<dsp::MultiWaveLFONode>();
    if (full.contains("scale") || full.contains("quantiz")) return std::make_unique<dsp::ScaleLock>();
    if (full.contains("follower") || full.contains("env")) return std::make_unique<dsp::EnvelopeFollower>();
    if (full.contains("looper") || full.contains("tape_loop")) return std::make_unique<dsp::TapeLooperProcessor>();
    if (category.containsIgnoreCase("Effett") || id.startsWithIgnoreCase("fx-")) return std::make_unique<dsp::SVFFilterNode>();
    return std::make_unique<dsp::AnalogDrumKit>();
}

} // namespace mimo::audio
