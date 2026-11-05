#include "PresetCatalog.h"
#include "MiMOLookAndFeel.h"

namespace mimo
{

void PresetCatalog::initCatalogs(std::vector<CatalogItem>& instrumentCatalog,
                                 std::vector<CatalogItem>& effectCatalog,
                                 std::vector<CatalogItem>& utilityCatalog)
{
    // Fase 11.1 & 10.6: Color Coding Semantico Gerarchico + Volume sempre PRIMO a sinistra
    // Strumenti Sonori: Famiglia Terracotta / Rame / Ambra (dal più scuro al più chiaro per categoria)
    const juce::Colour colInstDrum   = juce::Colour(0xFFB8433E); // Terracotta Profondo (Percussioni & Batteria)
    const juce::Colour colInstKeys   = juce::Colour(0xFFC95A42); // Rame Caldo (Tastiere & Corde)
    const juce::Colour colInstSynth  = juce::Colour(0xFFD67248); // Ambra Rame (Sintetizzatori & VA)
    const juce::Colour colInstPhys   = juce::Colour(0xFFE08A54); // Pesca Terracotta Chiaro (Modellazione Fisica)

    instrumentCatalog = {
        { "ins-drum-analog",   "Percussioni & Batteria",  "Kit Percussioni Analogico", "Faust", "5 Voci Discrete + Tendina Voci Singole (808, Snare, Hat...)", colInstDrum, false, false,
          { { "b0", "Stadio Uscita & Drive", "Genera guadagno master e saturazione valvolare calda", colInstDrum, false, { 260.0f, 150.0f },
              { { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "drive", "Drive",  0.0f, 100.0f, 20.0f, 20.0f, " %", false } } },
            { "b1", "Sintesi Percussiva 5-Voci", "Sintetizza Kick, Snare, Clap, Hi-Hat e Tom analogici", colInstKeys, false, { 560.0f, 150.0f },
              { { "pitch", "Pitch", -12.0f, 12.0f, 0.0f, 0.0f, " st", true },
                { "decay", "Decay", 0.25f, 2.5f, 1.0f, 1.0f, " x", true } } } } },
        { "ins-felt-piano",    "Tastiere & Corde",        "Warm Felt Piano",           "Faust", "Pianoforte Verticale Intimo con Smorzamento in Feltro",      colInstKeys, false, false,
          { { "b0", "Stadio Uscita", "Controlla il livello d'uscita principale del pianoforte", colInstKeys, false, { 260.0f, 150.0f },
              { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true } } },
            { "b1", "Corde & Martelletti", "Modella l'attacco in feltro e il decadimento armonico", colInstSynth, false, { 540.0f, 150.0f },
              { { "cutoff", "Cutoff", 200.0f, 12000.0f, 3600.0f, 3600.0f, " Hz", true },
                { "decay",  "Decay",  0.08f, 4.2f, 1.35f, 1.35f, " s", true } } } } },
        { "ins-synth-va",      "Sintetizzatori & VA",     "PolyBLEP Analog Synth",     "Faust", "Sintetizzatore Sottrattivo Dual-Oscillator Lead & Bass",     colInstSynth, false, false,
          { { "b0", "Inviluppo ADSR & VCA", "Controlla il Volume principale e la durata della nota", colInstSynth, false, { 260.0f, 150.0f },
              { { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "decay", "Decay",  0.05f, 3.0f, 0.65f, 0.65f, " s", true } } },
            { "b1", "Oscillatore & Filtro ZDF", "Genera onda PolyBLEP e filtra le alte frequenze", colInstPhys, false, { 560.0f, 150.0f },
              { { "cutoff", "Cutoff",    40.0f, 14000.0f, 3200.0f, 3200.0f, " Hz", true },
                { "res",    "Risonanza", 0.1f, 10.0f, 1.4f, 1.4f, "", true } } } } },
        { "ins-theremin-3d",   "Sintetizzatori & VA",     "Spatial Theremin 3D",       "Faust", "Sintetizzatore Espressivo Vettoriale 3D con Glide",          colInstSynth.brighter(0.08f), false, false,
          { { "b0", "Antenna Volume", "Regola l'ampiezza continua del segnale d'uscita", colInstSynth, false, { 260.0f, 150.0f },
              { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true } } },
            { "b1", "Antenna Pitch & Glide", "Intona l'oscillatore con portamento fluido 3D", colInstPhys, false, { 540.0f, 150.0f },
              { { "scale", "Scala", 0.0f, 5.0f, 1.0f, 1.0f, "", true },
                { "decay", "Glide", 0.01f, 0.2f, 0.045f, 0.045f, " s", true } } } } },
        { "ins-karplus-pluck", "Modellazione Fisica",     "Kalimba & Acoustic Pluck",  "Faust", "Risuonatore a Guida d'Onda Karplus-Strong & Corde Pizzicate", colInstPhys, false, false,
          { { "b0", "Cassa Armonica & Vol", "Amplifica la risonanza acustica del corpo", colInstPhys, false, { 260.0f, 150.0f },
              { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true } } },
            { "b1", "Guida d'Onda Corda", "Linea di ritardo Karplus-Strong per corde pizzicate", colInstSynth, false, { 540.0f, 150.0f },
              { { "decay",  "Damping",    0.1f, 4.0f, 1.5f, 1.5f, " s", true },
                { "cutoff", "Brilliance", 200.0f, 12000.0f, 4500.0f, 4500.0f, " Hz", true } } } } }
    };

    // Fase 11.1: Utility & Controllo -> Famiglia Ocra / Bronzo / Ambra Dorata (dal più scuro al più chiaro)
    const juce::Colour colUtilTrack = juce::Colour(0xFF8C583A); // Bronzo Scuro (Tracce & Clock)
    const juce::Colour colUtilLoop  = juce::Colour(0xFF9E6640); // Cuoio / Nastro Magnetico
    const juce::Colour colUtilSeq   = juce::Colour(0xFFB57845); // Ocra Ambrata (Sequencer & Arp)
    const juce::Colour colUtilHarm  = juce::Colour(0xFFC88B4B); // Senape Caldo (Armonia & Accordi)
    const juce::Colour colUtilLfo   = juce::Colour(0xFF9A6644); // Marrone/Ocra LFO CV (fedele allo screenshot)

    utilityCatalog = {
        { "track-node",                 "Composizione & Tracce", "Traccia Canzone / Pattern",     "Faust", "Hub Strumenti Rinominabile con Sequencer 8-Step Integrato",   colUtilTrack, false, false, {} },
        { "node-submaster",             "Composizione & Tracce", "Sub-Master Canzone",            "Faust", "Mixer di Sezione Stereo con Volume, Mute e Pan",             colUtilTrack.brighter(0.08f), false, false, {} },
        { "ut-looper-tape",             "Looper & Performance",  "Analog Tape Looper",            "Faust", "Registratore Magnetico a Bobine Rotanti (Rec/Play/Dub/Rev)", colUtilLoop,  false, false, {} },
        { "util-circle-sequencer",      "Sequencer & Ritmo",     "Sequencer Circolare Radiale",   "Faust", "4 Anelli Poliritmici Concentrici con Lancetta e Trigger Out",colUtilSeq.darker(0.05f), false, false, {} },
        { "util-drum-grid-sequencer",   "Sequencer & Ritmo",     "Drum Sequencer a Griglia",      "Faust", "16 Step Drum Machine con 4 Tracce Indipendenti",             colUtilSeq,   false, false, {} },
        { "util-step-sequencer",        "Sequencer & Ritmo",     "Step Sequencer 8/16",           "Faust", "Sequencer Melodico e Ritmico a 8/16 Step con Swing & Gate",  colUtilSeq.brighter(0.06f), false, false, {} },
        { "util-piano-roll",            "Sequencer & Ritmo",     "Piano Roll Libero",             "Faust", "Canvas Melodico a 16 Step con Tasti e Pitch CV",             colUtilSeq.brighter(0.12f), false, false, {} },
        { "util-arpeggiator",           "Sequencer & Ritmo",     "Arpeggiatore Espressivo",       "Faust", "Arpeggiatore Sincronizzato (Up, Down, Up/Down, Random)",     colUtilSeq.brighter(0.18f), false, false, {} },
        { "util-chord-generator",       "Armonia & Accordi",     "Chord Machine Polifonica",      "Faust", "Generatore di Accordi a 4 Voci (Maj7, Min7, Dom7, Sus4)",    colUtilHarm,  false, false, {} },
        { "util-master-clock",          "Clock & Trasporto",     "Master Clock & Tap Tempo",      "Faust", "Generatore BPM Globale con Divisioni 1x, 2x, 4x e Sync",     colUtilTrack.brighter(0.06f), false, false, {} },
        { "ut-scale-lock",              "Armonia & Accordi",     "Smart Scale Quantizer",         "Faust", "Quantizzatore Intonazione CV in Tempo Reale su Scale Modali",colUtilHarm.brighter(0.10f), false, false, {} },
        { "mod-env-follower",           "Modulatori CV",         "Dynamic Envelope Follower",     "Faust", "Estrattore d'Inviluppo Dinamico Audio-to-CV (Peak & RMS)",   colUtilLfo.brighter(0.08f),  false, false, {} },
        { "mod-lfo-poly",               "Modulatori CV",         "LFO Multi-Onda",                "Faust", "Oscillatore LFO Multi-Forma d'Onda (Sin, Tri, Saw, S&H)",    colUtilLfo,   false, false, {} }
    };

    effectCatalog.clear();

    // Fase 11.1 & 10.6: Effetti & Filtri -> Famiglia Verde Salvia / Petrolio / Menta (dal più scuro al più chiaro)
    // Volume è SEMPRE la prima manopola esposta a sinistra!
    const juce::Colour colFxFilterDark = juce::Colour(0xFF3B7A6B); // Verde Petrolio Scuro (Filtri)
    const juce::Colour colFxFilterMid  = juce::Colour(0xFF478978); // Verde Salvia Intenso (Ladder Filter)
    const juce::Colour colFxDrive      = juce::Colour(0xFF569985); // Salvia Medio (Dynamics & Drive)
    const juce::Colour colFxMod        = juce::Colour(0xFF66A892); // Salvia Chiaro (Modulation)
    const juce::Colour colFxSpace      = juce::Colour(0xFF78B8A0); // Menta Salvia (Time & Space Delay)
    const juce::Colour colFxReverb     = juce::Colour(0xFF8AC4AE); // Menta Eterea (FDN Reverb)

    {
        CatalogItem filtro;
        filtro.id = "fx-filtro-svf";
        filtro.category = "Filters & EQ";
        filtro.name = "ZDF State Variable Filter";
        filtro.engine = "Faust";
        filtro.hint = "12dB/oct Zero-Delay Feedback Resonant Filter";
        filtro.colour = colFxFilterDark;
        filtro.isEffect = true;
        filtro.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", "Controlla il Volume principale (1° knob) e il bilanciamento Dry/Wet", colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true } } },
            { "b1", "Filtro SVF ZDF 12dB", "Taglia le frequenze sopra il Cutoff con risonanza analogica", colFxFilterDark, false, { 550.0f, 155.0f },
              { { "cutoff", "Cutoff",    20.0f, 18000.0f, 1800.0f, 1800.0f, " Hz", true },
                { "res",    "Risonanza", 0.1f, 10.0f, 1.4f, 1.4f, "", true } } }
        };
        effectCatalog.push_back(filtro);
    }

    {
        CatalogItem moog;
        moog.id = "fx-moog-ladder";
        moog.category = "Filters & EQ";
        moog.name = "Transistor Ladder Filter 24dB";
        moog.engine = "Faust";
        moog.hint = "Vintage 4-Pole 24dB Moog Ladder with Transistor Drive";
        moog.colour = colFxFilterMid;
        moog.isEffect = true;
        moog.templateBlocks = {
            { "b0", "Uscita, Drive & Mix", "Regola il Volume (1° knob), la saturazione e il Mix", colFxDrive, false, { 250.0f, 155.0f },
              { { "vol",   "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "drive", "Drive",  0.0f, 24.0f, 6.0f, 6.0f, " dB", true },
                { "mix",   "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", false } } },
            { "b1", "Moog Ladder 4-Poli", "Filtro passa-basso 24dB/oct con stadi a transistor tanh", colFxFilterMid, false, { 560.0f, 155.0f },
              { { "cutoff", "Cutoff",    20.0f, 18000.0f, 1200.0f, 1200.0f, " Hz", true },
                { "res",    "Risonanza", 0.0f, 100.0f, 45.0f, 45.0f, " %", true } } }
        };
        effectCatalog.push_back(moog);
    }

    {
        CatalogItem sat;
        sat.id = "fx-saturazione-soft";
        sat.category = "Dynamics & Drive";
        sat.name = "Tape Saturator & Overdrive";
        sat.engine = "Faust";
        sat.hint = "Warm Triode Tube & Tape Saturation";
        sat.colour = colFxDrive;
        sat.isEffect = true;
        sat.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", "Controlla il Volume d'uscita (1° knob) e il Mix parallelo", colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true } } },
            { "b1", "Saturatore a Nastro", "Aggiunge armoniche calde tramite distorsione morbida cubica", colFxDrive, false, { 550.0f, 155.0f },
              { { "drive", "Drive", 0.0f, 36.0f, 12.0f, 12.0f, " dB", true },
                { "tone",  "Tono",  400.0f, 16000.0f, 6500.0f, 6500.0f, " Hz", true } } }
        };
        effectCatalog.push_back(sat);
    }

    {
        CatalogItem chorus;
        chorus.id = "fx-chorus-bbd";
        chorus.category = "Modulation";
        chorus.name = "BBD Stereo Ensemble Chorus";
        chorus.engine = "Faust";
        chorus.hint = "Bucket-Brigade Analog Chorus with Dual LFO";
        chorus.colour = colFxMod;
        chorus.isEffect = true;
        chorus.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", "Controlla il Volume principale (1° knob) e la profondità Mix", colFxSpace, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 50.0f, 50.0f, " %", true } } },
            { "b1", "BBD Stereo Ensemble", "Modula il ritardo stereo con doppio oscillatore LFO", colFxMod, false, { 550.0f, 155.0f },
              { { "rate",  "Velocita", 0.1f, 8.0f, 1.25f, 1.25f, " Hz", true },
                { "depth", "Profond.", 0.0f, 100.0f, 65.0f, 65.0f, " %", true } } }
        };
        effectCatalog.push_back(chorus);
    }

    {
        CatalogItem delay;
        delay.id = "fx-eco-nastro";
        delay.category = "Time & Space";
        delay.name = "Tape Echo & Ping-Pong Delay";
        delay.engine = "Faust";
        delay.hint = "Vintage Analogue Tape Delay with Flutter & Tone";
        delay.colour = colFxSpace;
        delay.isEffect = true;
        delay.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", "Controlla il Volume principale (1° knob) e il livello dell'eco", colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 35.0f, 35.0f, " %", true } } },
            { "b1", "Linea di Ritardo Nastro", "Ripete il suono nel tempo con filtro passa-basso nel feedback", colFxSpace, false, { 550.0f, 155.0f },
              { { "time", "Tempo",    20.0f, 1200.0f, 380.0f, 380.0f, " ms", true },
                { "fb",   "Feedback", 0.0f, 95.0f, 45.0f, 45.0f, " %", true } } }
        };
        effectCatalog.push_back(delay);
    }

    {
        CatalogItem rev;
        rev.id = "fx-riverbero-fdn";
        rev.category = "Time & Space";
        rev.name = "Lush FDN Reverb";
        rev.engine = "Faust";
        rev.hint = "High-Density Feedback Delay Network Reverb";
        rev.colour = colFxReverb;
        rev.isEffect = true;
        rev.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", "Controlla il Volume principale (1° knob) e la quantità di riverbero", colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 35.0f, 35.0f, " %", true } } },
            { "b1", "Rete Diffusione FDN", "Simula le riflessioni acustiche di una stanza o cattedrale", colFxReverb, false, { 550.0f, 155.0f },
              { { "room", "Stanza",   0.0f, 100.0f, 75.0f, 75.0f, " %", true },
                { "damp", "Smorzam.", 0.0f, 100.0f, 40.0f, 40.0f, " %", true } } }
        };
        effectCatalog.push_back(rev);
    }
}

std::vector<CatalogItem> PresetCatalog::getDrumSingleVoices()
{
    auto makeDrumBlocks = [](const juce::String& name, juce::Colour col) -> std::vector<InnerFaustBlock> {
        return {
            { "b0", "Stadio Uscita & Drive", "Regola il Volume (1° knob) e la saturazione transiente", col, false, { 260.0f, 150.0f },
              { { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "drive", "Drive",  0.0f, 100.0f, 20.0f, 20.0f, " %", true } } },
            { "b1", name + " Sintesi", "Generatore timbrico risonante con controllo di intonazione e coda", col.brighter(0.12f), false, { 560.0f, 150.0f },
              { { "pitch", "Pitch", -12.0f, 12.0f, 0.0f, 0.0f, " st", true },
                { "decay", "Decay", 0.25f, 2.5f, 1.0f, 1.0f, " x", true } } }
        };
    };

    // Fase 11.1: Sottocartella Voci Singole parte dal colore radice del Drum Kit (0xFFB8433E) schiarendosi progressivamente
    const juce::Colour baseCol(0xFFB8433E);
    return {
        { "drum-voice-kick808",       "Voce Percussione", "808 Sub Kick",          "Faust", "Boom analogico 808 con Pitch Sweep & Punch",          baseCol.brighter(0.04f), false, false, makeDrumBlocks("808 Kick", baseCol.brighter(0.04f)) },
        { "drum-voice-kick-acoustic", "Voce Percussione", "Acoustic Studio Kick",  "Faust", "Grancassa calda da studio con attacco naturale",      baseCol.brighter(0.09f), false, false, makeDrumBlocks("Studio Kick", baseCol.brighter(0.09f)) },
        { "drum-voice-snare",         "Voce Percussione", "Analog Snare",          "Faust", "Corpo membranofonico + cordiera metallica ZDF",       baseCol.brighter(0.14f), false, false, makeDrumBlocks("Snare", baseCol.brighter(0.14f)) },
        { "drum-voice-clap",          "Voce Percussione", "Stereo 808 Clap",       "Faust", "Battito di mani multi-burst con riverbero corto",     baseCol.brighter(0.19f), false, false, makeDrumBlocks("Clap", baseCol.brighter(0.19f)) },
        { "drum-voice-hihat",         "Voce Percussione", "Metallic Hi-Hat",       "Faust", "Matrice a 6 oscillatori inarmonici + filtro HPF",     baseCol.brighter(0.24f), false, false, makeDrumBlocks("Hi-Hat", baseCol.brighter(0.24f)) },
        { "drum-voice-tom",           "Voce Percussione", "Analog Tom",            "Faust", "Percussione intonata con inviluppo dinamico",         baseCol.brighter(0.29f), false, false, makeDrumBlocks("Tom", baseCol.brighter(0.29f)) },
        { "drum-voice-cymbal",        "Voce Percussione", "Crash / Ride Cymbal",   "Faust", "Risonatore bronzeo a lunga coda cristallina",         baseCol.brighter(0.34f), false, false, makeDrumBlocks("Cymbal", baseCol.brighter(0.34f)) },
        { "drum-voice-woodshaker",    "Voce Percussione", "Woodblock & Shaker",    "Faust", "Legnetti risonanti organici + shaker granulare",      baseCol.brighter(0.39f), false, false, makeDrumBlocks("Wood/Shaker", baseCol.brighter(0.39f)) }
    };
}

std::vector<InnerFaustBlock> PresetCatalog::getMicroDspPaletteBlocks()
{
    return {
        { "pal-osc",   "Oscillatore PolyBLEP",      "Genera forme d'onda (Saw/Square/Sin) prive di aliasing", juce::Colour(0xFFD67248), false, { 260.0f, 155.0f },
          { { "pitch", "Freq / Pitch", -12.0f, 12.0f, 0.0f, 0.0f, " st", true },
            { "wave",  "Forma Onda",   0.0f, 3.0f, 0.0f, 0.0f, "", false } } },
        { "pal-noise", "Generatore Noise / Crackle","Sorgente di rumore bianco/rosa per soffi e percussioni", juce::Colour(0xFFC88B4B), false, { 300.0f, 155.0f },
          { { "tone",  "Colore", 200.0f, 12000.0f, 4000.0f, 4000.0f, " Hz", false } } },
        { "pal-svf",   "Filtro Risonante SVF ZDF",  "Scolpisce il timbro tagliando le frequenze alte/basse",  juce::Colour(0xFF3B7A6B), false, { 340.0f, 155.0f },
          { { "cutoff","Cutoff",    40.0f, 16000.0f, 2400.0f, 2400.0f, " Hz", true },
            { "res",   "Risonanza", 0.1f, 10.0f, 1.5f, 1.5f, "", true } } },
        { "pal-env",   "Inviluppo ADSR & VCA",      "Modella il volume della nota dall'attacco al rilascio",  juce::Colour(0xFF569985), false, { 380.0f, 155.0f },
          { { "vol",   "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "", true },
            { "decay", "Decay",   0.05f, 4.0f, 0.8f, 0.8f, " s", true } } },
        { "pal-sat",   "Saturatore Tape Tanh",      "Riscalda il suono con compressione e distorsione a nastro", juce::Colour(0xFFB8433E), false, { 420.0f, 155.0f },
          { { "drive", "Drive", 0.0f, 36.0f, 9.0f, 9.0f, " dB", true } } },
        { "pal-dly",   "Micro Delay / Comb",        "Crea echi ravvicinati o risonanze metalliche Karplus",   juce::Colour(0xFF78B8A0), false, { 460.0f, 155.0f },
          { { "time",  "Delay",    5.0f, 600.0f, 120.0f, 120.0f, " ms", false },
            { "fb",    "Feedback", 0.0f, 95.0f, 40.0f, 40.0f, " %", false } } },
        { "pal-lfo",   "Micro LFO Modulatore",      "Oscillatore lento per muovere automaticamente i parametri", juce::Colour(0xFF9A6644), true, { 500.0f, 155.0f },
          { { "rate",  "Rate LFO", 0.1f, 15.0f, 2.0f, 2.0f, " Hz", false },
            { "depth", "Depth CV", 0.0f, 100.0f, 50.0f, 50.0f, " %", false } } }
    };
}

void PresetCatalog::initDefaultStudioGraph(std::vector<CanvasNode>& nodes,
                                          std::vector<CanvasCable>& cables,
                                          const std::vector<CatalogItem>& effectCatalog)
{
    nodes.clear();
    cables.clear();

    // 1. Base Centrale Rock Pi 4 (Fissa al centro del foglio)
    CanvasNode rockPi;
    rockPi.id = "rockpi";
    rockPi.type = NodeType::RockPiCentral;
    rockPi.label = "MiMO Core";
    rockPi.subtitle = "Rock Pi 4 Plus - Hub I2C + Audio";
    rockPi.pos = { -175.0f, -135.0f };
    rockPi.size = { 350.0f, 218.0f };
    rockPi.crayonColour = juce::Colour(0xFF425468);
    nodes.push_back(rockPi);

    // 2. Modulo Periferico P1: Modulo Batteria (Posizionato in basso sotto al connettore P1)
    CanvasNode drum;
    drum.id = "hw-drum";
    drum.type = NodeType::HardwareModule;
    drum.label = "Modulo Percussioni Piezo";
    drum.subtitle = "1-5 Sensori Tattili Indipendenti";
    drum.portBadge = "P1";
    drum.pos = { -280.0f, 175.0f };
    drum.size = { 265.0f, 255.0f };
    drum.crayonColour = juce::Colour(0xFF4F647B);
    drum.modOutputs = {
        { "vel", "Velocity Dinamica", MiMOLookAndFeel::crayonCherry }
    };
    nodes.push_back(drum);

    // 3. Modulo Periferico P2: Modulo Occhio (Posizionato in basso sotto al connettore P2)
    CanvasNode eye;
    eye.id = "hw-eye";
    eye.type = NodeType::HardwareModule;
    eye.isIntegratedCamera = true;
    eye.label = "Modulo Occhio";
    eye.subtitle = "Tracking Mano 3D - 60 FPS";
    eye.portBadge = "P2";
    eye.pos = { 35.0f, 175.0f };
    eye.size = { 255.0f, 380.0f };
    eye.crayonColour = juce::Colour(0xFF5D7690);
    {
        NodeOutputGroup grpDxRoot;
        grpDxRoot.id = "eye_dx";
        grpDxRoot.name = "Mano Destra (DX)";
        grpDxRoot.parentGroup = "";
        grpDxRoot.isExpanded = true;

        NodeOutputGroup grpDxPalm;
        grpDxPalm.id = "eye_dx_palm";
        grpDxPalm.name = "Palmo 3D";
        grpDxPalm.parentGroup = "eye_dx";
        grpDxPalm.isExpanded = true;
        grpDxPalm.items = {
            { "mod:dx_x",    "Posizione Orizz. X",  MiMOLookAndFeel::crayonCyan,   false, "(verso manopola)" },
            { "mod:dx_y",    "Altezza Vert. Y",   MiMOLookAndFeel::crayonOchre,  false, "(verso manopola)" },
            { "mod:dx_z",    "Distanza / Prof. Z",     MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" },
            { "mod:dx_fist", "Apertura / Pugno",   MiMOLookAndFeel::crayonSage,   false, "(verso manopola)" },
            { "mod:dx_tilt", "Inclinazione Polso",   MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" }
        };

        NodeOutputGroup grpDxFingers;
        grpDxFingers.id = "eye_dx_fingers";
        grpDxFingers.name = "Dita & Falangi";
        grpDxFingers.parentGroup = "eye_dx";
        grpDxFingers.isExpanded = false;
        grpDxFingers.items = {
            { "mod:dx_thumb", "Chiusura Pollice",  MiMOLookAndFeel::crayonOchre,  false, "(verso manopola)" },
            { "mod:dx_idx",   "Chiusura Indice",   MiMOLookAndFeel::crayonCyan,   false, "(verso manopola)" },
            { "mod:dx_mid",   "Chiusura Medio",    MiMOLookAndFeel::crayonSage,   false, "(verso manopola)" },
            { "mod:dx_rng",   "Chiusura Anulare",  MiMOLookAndFeel::crayonOchre,  false, "(verso manopola)" },
            { "mod:dx_pky",   "Chiusura Mignolo",  MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" }
        };

        NodeOutputGroup grpDxPinches;
        grpDxPinches.id = "eye_dx_pinches";
        grpDxPinches.name = "Trigger Pinch";
        grpDxPinches.parentGroup = "eye_dx";
        grpDxPinches.isExpanded = false;
        grpDxPinches.items = {
            { "trigger:dx_pinch_idx", "Pinch Indice",  juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:dx_pinch_mid", "Pinch Medio",   juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:dx_pinch_rng", "Pinch Anulare", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:dx_pinch_pky", "Pinch Mignolo", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" }
        };

        NodeOutputGroup grpSxRoot;
        grpSxRoot.id = "eye_sx";
        grpSxRoot.name = "Mano Sinistra (SX)";
        grpSxRoot.parentGroup = "";
        grpSxRoot.isExpanded = false;

        NodeOutputGroup grpSxPalm;
        grpSxPalm.id = "eye_sx_palm";
        grpSxPalm.name = "Palmo 3D";
        grpSxPalm.parentGroup = "eye_sx";
        grpSxPalm.isExpanded = true;
        grpSxPalm.items = {
            { "mod:sx_x",    "Posizione Orizz. X",  MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:sx_y",    "Altezza Vert. Y",   MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:sx_z",    "Distanza / Prof. Z",     MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:sx_fist", "Apertura / Pugno",   MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:sx_tilt", "Inclinazione Polso",   MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" }
        };

        NodeOutputGroup grpSxFingers;
        grpSxFingers.id = "eye_sx_fingers";
        grpSxFingers.name = "Dita & Falangi";
        grpSxFingers.parentGroup = "eye_sx";
        grpSxFingers.isExpanded = false;
        grpSxFingers.items = {
            { "mod:sx_thumb", "Chiusura Pollice",  MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:sx_idx",   "Chiusura Indice",   MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:sx_mid",   "Chiusura Medio",    MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:sx_rng",   "Chiusura Anulare",  MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:sx_pky",   "Chiusura Mignolo",  MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" }
        };

        NodeOutputGroup grpSxPinches;
        grpSxPinches.id = "eye_sx_pinches";
        grpSxPinches.name = "Trigger Pinch";
        grpSxPinches.parentGroup = "eye_sx";
        grpSxPinches.isExpanded = false;
        grpSxPinches.items = {
            { "trigger:sx_pinch_idx", "Pinch Indice",  juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:sx_pinch_mid", "Pinch Medio",   juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:sx_pinch_rng", "Pinch Anulare", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:sx_pinch_pky", "Pinch Mignolo", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" }
        };

        eye.outputGroups = {
            grpDxRoot, grpDxPalm, grpDxFingers, grpDxPinches,
            grpSxRoot, grpSxPalm, grpSxFingers, grpSxPinches
        };
        eye.size.y = CanvasGeometry::getNodeCalculatedHeight(eye);
    }
    nodes.push_back(eye);

    // 4. Effetto Iniziale Nested: Filtro Naif
    CanvasNode filtro;
    if (!effectCatalog.empty())
        filtro = CanvasGraphHelper::createFxNodeFromCatalog(effectCatalog[0], { 205.0f, -95.0f }, 1);
    nodes.push_back(filtro);

    // 5. Nodo Master Output
    CanvasNode master;
    master.id = "master";
    master.type = NodeType::MasterOut;
    master.label = "MASTER OUT";
    master.subtitle = "ASIO - 64 campioni";
    master.pos = { 525.0f, -80.0f };
    master.size = { 165.0f, 155.0f };
    master.crayonColour = MiMOLookAndFeel::crayonSage;
    master.directParams = {
        { "gain", "Master Vol", -48.0f, 6.0f, 0.0f, 0.0f, " dB", true }
    };
    nodes.push_back(master);

    // Cavi audio iniziali a penna stilografica
    cables.push_back({ "c-drum-pi", "hw-drum", "audio:out", "rockpi",   "audio:p1", false, MiMOLookAndFeel::fountainInk, {} });
    cables.push_back({ "c-eye-pi",  "hw-eye",  "audio:out", "rockpi",   "audio:p2", false, MiMOLookAndFeel::fountainInk, {} });
    cables.push_back({ "c-pi-fx",   "rockpi",  "audio:out", filtro.id,  "audio:in", false, MiMOLookAndFeel::fountainInk, {} });
    cables.push_back({ "c-fx-mst",  filtro.id, "audio:out", "master",   "audio:in", false, MiMOLookAndFeel::fountainInk, {} });

    for (auto& n : nodes)
    {
        n.targetPos = n.pos;
        n.isAnimatingPos = false;
    }
}

void PresetCatalog::initDefaultLivePresets(std::vector<PolaroidItem>& photoAlbum,
                                          PolaroidItem sceneSlots[5],
                                          const std::vector<CanvasNode>& nodes,
                                          const std::vector<CanvasCable>& cables)
{
    photoAlbum.clear();

    // Preset 1: Batte-Funk 70 & Tape (Hybrid)
    {
        PolaroidItem p;
        p.id = "pol-vintage-beat";
        p.autoName = "Batte-Funk 70 & Tape";
        p.title = "Batte-Funk 70 & Tape";
        p.timestamp = "14:20";
        p.engineType = "hybrid";
        p.bpm = 112;
        p.rotationDeg = -1.2f;
        p.badges = {
            { "Percussioni 808 (Faust)", MiMOLookAndFeel::crayonCherry },
            { "Tape Delay (Faust)", MiMOLookAndFeel::crayonCyan },
            { "Vel -> Drive", MiMOLookAndFeel::crayonOchre }
        };
        p.snapshot = { nodes, cables };
        p.isValid = true;
        photoAlbum.push_back(p);
    }

    // Preset 2: Theremin Nuvola 3D (Faust)
    {
        PolaroidItem p;
        p.id = "pol-theremin-nuvola";
        p.autoName = "Theremin Nuvola 3D";
        p.title = "Theremin Nuvola 3D";
        p.timestamp = "14:24";
        p.engineType = "faust";
        p.bpm = 96;
        p.rotationDeg = 1.4f;
        p.badges = {
            { "Occhio AI 60 FPS", MiMOLookAndFeel::crayonCyan },
            { "Theremin Faust", MiMOLookAndFeel::crayonMint },
            { "Reverb 3D", MiMOLookAndFeel::crayonLilac }
        };
        p.snapshot = { nodes, cables };
        p.isValid = true;
        photoAlbum.push_back(p);
    }

    // Preset 3: Piano Feltro Ambient (Faust)
    {
        PolaroidItem p;
        p.id = "pol-piano-feltro";
        p.autoName = "Piano Feltro Ambient";
        p.title = "Piano Feltro Ambient";
        p.timestamp = "14:28";
        p.engineType = "faust";
        p.bpm = 84;
        p.rotationDeg = -0.8f;
        p.badges = {
            { "Piano Feltro (Faust)", MiMOLookAndFeel::crayonLilac },
            { "FDN Lush Reverb", MiMOLookAndFeel::crayonCherry },
            { "Dist -> Damp", MiMOLookAndFeel::crayonSage }
        };
        p.snapshot = { nodes, cables };
        p.isValid = true;
        photoAlbum.push_back(p);
    }

    // Preset 4: Percussioni Lofi & Fuzz (Faust)
    {
        PolaroidItem p;
        p.id = "pol-toy-drums";
        p.autoName = "Percussioni Lofi & Fuzz";
        p.title = "Percussioni Lofi & Fuzz";
        p.timestamp = "14:32";
        p.engineType = "faust";
        p.bpm = 126;
        p.rotationDeg = 1.1f;
        p.badges = {
            { "Percussioni Lofi (Faust)", MiMOLookAndFeel::crayonPeach },
            { "ZDF Resonant Filter", MiMOLookAndFeel::crayonCyan }
        };
        p.snapshot = { nodes, cables };
        p.isValid = true;
        photoAlbum.push_back(p);
    }

    // Preset 5: Pad Gessetto Granulare (Faust)
    {
        PolaroidItem p;
        p.id = "pol-pad-gessetto";
        p.autoName = "Pad Gessetto Granulare";
        p.title = "Pad Gessetto Granulare";
        p.timestamp = "14:35";
        p.engineType = "faust";
        p.bpm = 108;
        p.rotationDeg = -1.5f;
        p.badges = {
            { "Pad Gessetto (Faust)", MiMOLookAndFeel::crayonMint },
            { "Delay Spaziale", MiMOLookAndFeel::crayonCyan }
        };
        p.snapshot = { nodes, cables };
        p.isValid = true;
        photoAlbum.push_back(p);
    }

    // Preset 6: Acid Bass 303 & Sub (Faust)
    {
        PolaroidItem p;
        p.id = "pol-acid-bass";
        p.autoName = "Acid Bass 303 & Sub";
        p.title = "Acid Bass 303 & Sub";
        p.timestamp = "14:40";
        p.engineType = "faust";
        p.bpm = 128;
        p.rotationDeg = 0.9f;
        p.badges = {
            { "TB-303 Acid (Faust)", MiMOLookAndFeel::crayonCherry },
            { "Drive Analog", MiMOLookAndFeel::crayonPeach }
        };
        p.snapshot = { nodes, cables };
        p.isValid = true;
        photoAlbum.push_back(p);
    }

    // Pre-assegnazione dei primi 3 slot della Dock Hardware
    sceneSlots[0] = photoAlbum[0];
    sceneSlots[1] = photoAlbum[1];
    sceneSlots[2] = photoAlbum[2];
    sceneSlots[3].isValid = false;
    sceneSlots[4].isValid = false;
}

} // namespace mimo
