#include "PresetCatalog.h"
#include "CanvasGraphEditor.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Instruments/MiMOSoundBank.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"
#include "../Data/CommunityMarketplace.h"
#include <array>

namespace mimo
{

const std::vector<CatalogItem>& PresetCatalog::getHardwareCatalog()
{
    // Famiglia Input & Controllo: gamma coerente Blu / Ciano / Azzurro
    static const std::vector<CatalogItem> catalog = {
        { "hw-drum",            "Tocco & Voce",                 "Modulo Pad Piezo",       "I2C / Trigger", "1-5 Sensori I2C / Trigger QWER",   juce::Colour(0xFF0284C7), false, true, {} },
        { "integrated-mic",     "Tocco & Voce",                 "Microfono Laptop",       "Audio In",      "Trigger audio, Pitch CV & Env",   juce::Colour(0xFF06B6D4), false, true, {} },
        { "hw-midi-keyboard",   "Tastiere & Fader",             "Tastiera MIDI USB",      "MIDI / CV",     "Mini-Tastiera 1 Ottava & Pitch CV",juce::Colour(0xFF1D4ED8), false, true, {} },
        { "hw-midi-controller", "Tastiere & Fader",             "Controller Fader Macro", "MIDI CC",       "4 Fader Macro CC per Modulazione CV",juce::Colour(0xFF3B82F6), false, true, {} },
        { "hw-eye",             "Corpo & Mani (Camera)",        juce::String::fromUTF8("MiMO Vision \xe2\x80\x94 Mani AI"), "MediaPipe", "Tracking mani 3D DX/SX", juce::Colour(0xFF0EA5E9), false, true, {} },
        { "hw-body",            "Corpo & Mani (Camera)",        "Corpo Intero AI",        "MediaPipe",     "Arti DX/SX, busto e gambe",       juce::Colour(0xFF0891B2), false, true, {} },
        { "hw-brows",           "Espressioni Volto (Camera)",   "Sopracciglia AI",        "MediaPipe",     "Alzata e aggrottamento DX/SX",    juce::Colour(0xFF0284C7), false, true, {} },
        { "hw-eyes",            "Espressioni Volto (Camera)",   "Occhi AI",               "MediaPipe",     "Blink, aperture e sguardo DX/SX", juce::Colour(0xFF0EA5E9), false, true, {} },
        { "hw-smile",           "Espressioni Volto (Camera)",   "Sorriso AI",             "MediaPipe",     "Sorriso e apertura bocca",        juce::Colour(0xFF38BDF8), false, true, {} },
        { "hw-mustache",        "Espressioni Volto (Camera)",   "Baffi AI",               "MediaPipe",     "Arriccio e micro-guizzi baffi",   juce::Colour(0xFF06B6D4), false, true, {} },
        { "hw-gest-hands",      "Gesture & Pubblico (Camera)",  "Gesture Mani AI",        "MediaPipe",     "Categorie pose mani ON/OFF",      juce::Colour(0xFF2563EB), false, true, {} },
        { "hw-gest-face",       "Gesture & Pubblico (Camera)",  "Gesture Volto & Testa",  "MediaPipe",     "Occhiolino, cenni & smirk ON/OFF",juce::Colour(0xFF3B82F6), false, true, {} },
        { "hw-gest-body",       "Gesture & Pubblico (Camera)",  "Gesture Corpo & Pose",   "MediaPipe",     "Braccia su, T-Pose, salto ON/OFF",juce::Colour(0xFF1D4ED8), false, true, {} },
        { "hw-gest-social",     "Gesture & Pubblico (Camera)",  "Gesture Social Multi-P.","MediaPipe",     "Cinque, pugni, spalla & abbraccio",juce::Colour(0xFF60A5FA), false, true, {} },
        { "hw-crowd-space",     "Gesture & Pubblico (Camera)",  "Crowd / Spazio Pubblico","Optical Flow",  "Concerti, pubblico & mostre (4 Zone)",juce::Colour(0xFF14B8A6), false, true, {} }
    };
    return catalog;
}

void PresetCatalog::initCatalogs(std::vector<CatalogItem>& instrumentCatalog,
                                 std::vector<CatalogItem>& effectCatalog,
                                 std::vector<CatalogItem>& utilityCatalog,
                                 std::vector<CatalogItem>& visualCatalog)
{
    auto& soundBank = mimo::dsp::MiMOSoundBank::instance();
    soundBank.rescanIfNeeded();

    // Strumenti: gamma calda coerente Corallo / Terracotta / Rame / Rosso Caldo (zero blu/verdi/viola)
    const juce::Colour colInstDrum   = juce::Colour(0xFFB8433E); // Rosso Mattone (Drum Set)
    const juce::Colour colInstKeys   = juce::Colour(0xFFC95A42); // Rame Caldo (Piano & Keys)
    const juce::Colour colInstSynth  = juce::Colour(0xFFE05A47); // Corallo Base (Synth Lead)
    const juce::Colour colInstPhys   = juce::Colour(0xFFEA7461); // Salmone Caldo (Modelli Fisici)

    static const std::array<uint32_t, 14> kCategoryColours = {
        0xFFC95A42u, // 01 Piano (Rame Caldo)
        0xFFD96B43u, // 02 Electric Keys (Terracotta Chiara)
        0xFFE47B58u, // 03 Mallets & Bells (Corallo Pesca)
        0xFFD6513Eu, // 04 Organ & Reed (Rosso Rame)
        0xFFCC664Au, // 05 Guitars & Harp (Argilla Calda)
        0xFFB5413Au, // 06 Bass (Mattone Profondo)
        0xFFED7C6Bu, // 07 Strings & Choir (Corallo Chiaro)
        0xFFDF5C4Au, // 08 Brass & Winds (Corallo Intenso)
        0xFFE66F5Du, // 09 World & Ethnic (Salmone)
        0xFFF27464u, // 10 Synth Leads (Corallo Vivo)
        0xFFEB8173u, // 11 Synth Pads (Corallo Pastello)
        0xFFB8433Eu, // 12 Drums & Percussion (Rosso Drum)
        0xFFD45242u, // 13 Experimental Acoustic (Rame Scuro)
        0xFFC94A3Cu  // 14 Experimental Synth (Terracotta Viva)
    };

    const int totalBankPresets = juce::jmax(200, soundBank.getTotalPresetCount());
    const int totalBankCats = juce::jmax(14, soundBank.getCategoryCount());

    instrumentCatalog.clear();

    // 0. Modulo Universale ALL SOUND BANK
    instrumentCatalog.push_back({
        "ins-bank-all",
        "Libreria Universale",
        "ALL SOUND BANK (" + juce::String(totalBankPresets) + " Suoni)",
        "MiMO Universal SF2",
        "Tutte le " + juce::String(totalBankCats) + juce::String::fromUTF8(" Categorie \xe2\x80\xa2 Manopole Categoria & Strumento Modulabili"),
        juce::Colour(0xFFC84636),
        false,
        false,
        {}
    });

    // Categoria "Eolo & Vento" — Strumenti fisicamente informati del vento
    instrumentCatalog.push_back({
        "ins-wind-theremin", "Eolo & Vento", "Windscape 3D", "MiMO Eolo",
        "Vento Gestuale 3D, Raffiche, Spazializzazione & Uccellini Procedurali", juce::Colour(0xFF4BA3C7), false, false,
        { { "b0", "Brezza & Raffiche", "Bilancia l'aria di fondo e la reattivita alle raffiche", colInstPhys, false, { 240.0f, 150.0f },
            { { "vol",    "Volume",   0.0f, 1.5f,   1.0f,  1.0f,  "",   true },
              { "breeze", "Brezza",   0.0f, 100.0f, 35.0f, 35.0f, " %", true },
              { "gust",   "Raffiche", 0.0f, 100.0f, 68.0f, 68.0f, " %", true } } },
          { "b1", "Uccellini & Quiete", "Regola il canto procedurale nella calma e la fuga alle raffiche", colInstSynth, false, { 500.0f, 150.0f },
            { { "birds", "Uccelli", 0.0f, 100.0f, 70.0f, 70.0f, " %", true } } },
          { "b2", "Spazio 3D", "Controlla l'ampiezza stereo direzionale e il ritardo binaurale ITD", colInstKeys, false, { 740.0f, 150.0f },
            { { "space", "Spazio", 0.0f, 100.0f, 80.0f, 80.0f, " %", true } } } }
    });

    instrumentCatalog.push_back({
        "ins-aeolian-harp", "Eolo & Vento", "Arpa Eolica", "MiMO Eolo",
        "6 Corde Fisiche Eoliche, Armonici Non-Lineari, Sync Accordi & Dita", juce::Colour(0xFF42B8A6), false, false,
        { { "b0", "Eccitazione & Soffio", "Regola il soffio continuo e gli armonici sopra le 6 corde", colInstPhys, false, { 240.0f, 150.0f },
            { { "vol",       "Volume",   0.0f, 1.5f,   1.0f,  1.0f,  "",   true },
              { "breeze",    "Soffio",   0.0f, 100.0f, 42.0f, 42.0f, " %", true },
              { "harmonics", "Armonici", 0.0f, 100.0f, 58.0f, 58.0f, " %", true } } },
          { "b1", "Cassa & Risonanza", "Controlla la durata naturale delle corde (guide d'onda)", colInstKeys, false, { 500.0f, 150.0f },
            { { "sustain", "Risonanza", 0.0f, 100.0f, 72.0f, 72.0f, " %", true } } },
          { "b2", "Spazio Stereo", "Distribuisce le 6 corde nello spazio stereo", colInstSynth, false, { 740.0f, 150.0f },
            { { "space", "Spazio", 0.0f, 100.0f, 78.0f, 78.0f, " %", true } } } }
    });

    instrumentCatalog.push_back({
        "ins-wind-hybrid", "Eolo & Vento", "Eolo Hybrid", "MiMO Eolo",
        "Sintesi Ibrida Continua: Natura (Vento/Uccelli) ↔ Musica (Arpa Eolica)", juce::Colour(0xFF6B8CE8), false, false,
        { { "b0", "Morph Natura-Musica", "Fonde il vento naturale con le 6 corde dell'Arpa Eolica", colInstSynth, false, { 240.0f, 150.0f },
            { { "vol",   "Volume",     0.0f, 1.5f,   1.0f,  1.0f,  "",   true },
              { "morph", "Natura/Mus", 0.0f, 100.0f, 50.0f, 50.0f, " %", true } } },
          { "b1", "Dinamica Eolica", "Controlla l'aria di fondo e la risposta alle raffiche/armonici", colInstPhys, false, { 500.0f, 150.0f },
            { { "breeze", "Brezza",   0.0f, 100.0f, 38.0f, 38.0f, " %", true },
              { "gust",   "Raffiche", 0.0f, 100.0f, 62.0f, 62.0f, " %", true } } },
          { "b2", "Spazializzazione", "Ampiezza stereo condivisa fra paesaggio sonoro e corde", colInstKeys, false, { 740.0f, 150.0f },
            { { "space", "Spazio", 0.0f, 100.0f, 80.0f, 80.0f, " %", true } } } }
    });

    // Strumenti organizzati per funzione musicale
    instrumentCatalog.push_back({
        "ins-drum-analog", "Batteria & Percussioni", "Kit Percussioni Analogico", "Faust",
        "5 Voci Discrete + Tendina Voci Singole (808, Snare, Hat...)", colInstDrum, false, false,
        { { "b0", "Stadio Uscita & Drive", "Genera guadagno master e saturazione valvolare calda", colInstDrum, false, { 260.0f, 150.0f },
            { { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
              { "drive", "Drive",  0.0f, 100.0f, 20.0f, 20.0f, " %", false } } },
          { "b1", "Sintesi Percussiva 5-Voci", "Sintetizza Kick, Snare, Clap, Hi-Hat e Tom analogici", colInstKeys, false, { 560.0f, 150.0f },
            { { "pitch", "Pitch", -12.0f, 12.0f, 0.0f, 0.0f, " st", true },
              { "decay", "Decay", 0.25f, 2.5f, 1.0f, 1.0f, " x", true } } } }
    });
    instrumentCatalog.push_back({
        "ins-daisy-drum", "Batteria & Percussioni", "Daisy DSP Percussion", "DaisySP",
        "Plaits Physical Modeling Drum Voice (Kick, Snare, HiHat)", colInstDrum.brighter(0.06f), false, false,
        { { "b0", "Stadio Uscita", "Controlla il volume d'uscita principale", colInstDrum, false, { 260.0f, 150.0f },
            { { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true } } },
          { "b1", "Sintesi Plaits Drum", "Modella intonazione, brillantezza e durata della percussione", colInstKeys, false, { 540.0f, 150.0f },
            { { "pitch", "Pitch", -12.0f, 12.0f, 0.0f, 0.0f, " st", true },
              { "decay", "Decay", 0.1f, 3.0f, 1.0f, 1.0f, " s", true } } } }
    });
    instrumentCatalog.push_back({
        "ins-pad-rack", "Batteria & Percussioni", "Sample Pad Rack", "MiMO Pad Rack",
        "4-8 Pad per Modulo Piezo P1, volume & pitch per pad", juce::Colour(0xFFC94A3C), false, false, {}
    });

    instrumentCatalog.push_back({
        "ins-felt-piano", "Piani, Corde & Acustici", "Warm Felt Piano", "Faust",
        "Pianoforte Verticale Intimo con Smorzamento in Feltro", colInstKeys.darker(0.06f), false, false,
        { { "b0", "Stadio Uscita", "Controlla il livello d'uscita principale del pianoforte", colInstKeys, false, { 260.0f, 150.0f },
            { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true } } },
          { "b1", "Corde & Martelletti", "Modella l'attacco in feltro e il decadimento armonico", colInstSynth, false, { 540.0f, 150.0f },
            { { "cutoff", "Cutoff", 200.0f, 12000.0f, 3600.0f, 3600.0f, " Hz", true },
              { "decay",  "Decay",  0.08f, 4.2f, 1.35f, 1.35f, " s", true } } } }
    });
    instrumentCatalog.push_back({
        "ins-karplus-pluck", "Piani, Corde & Acustici", "Kalimba & Acoustic Pluck", "Faust",
        "Risuonatore a Guida d'Onda Karplus-Strong & Corde Pizzicate", colInstPhys, false, false,
        { { "b0", "Cassa Armonica & Vol", "Amplifica la risonanza acustica del corpo", colInstPhys, false, { 260.0f, 150.0f },
            { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true } } },
          { "b1", "Guida d'Onda Corda", "Linea di ritardo Karplus-Strong per corde pizzicate", colInstSynth, false, { 540.0f, 150.0f },
            { { "decay",  "Damping",    0.1f, 4.0f, 1.5f, 1.5f, " s", true },
              { "cutoff", "Brilliance", 200.0f, 12000.0f, 4500.0f, 4500.0f, " Hz", true } } } }
    });

    instrumentCatalog.push_back({
        "ins-synth-va", "Synth & Espressivi", "PolyBLEP Analog Synth", "Faust",
        "Sintetizzatore Sottrattivo Dual-Oscillator Lead & Bass", colInstSynth.darker(0.06f), false, false,
        { { "b0", "Inviluppo ADSR & VCA", "Controlla il Volume principale e la durata della nota", colInstSynth, false, { 260.0f, 150.0f },
            { { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
              { "decay", "Decay",  0.05f, 3.0f, 0.65f, 0.65f, " s", true } } },
          { "b1", "Oscillatore & Filtro ZDF", "Genera onda PolyBLEP e filtra le alte frequenze", colInstPhys, false, { 560.0f, 150.0f },
            { { "cutoff", "Cutoff",    40.0f, 14000.0f, 3200.0f, 3200.0f, " Hz", true },
              { "res",    "Risonanza", 0.1f, 10.0f, 1.4f, 1.4f, "", true } } } }
    });
    instrumentCatalog.push_back({
        "ins-wavetable-synth", "Synth & Espressivi", "Wavetable Morph Synth", "MiMO Wavetable",
        "Synth polifonico wavetable .wav con Morph & Scope Lock", juce::Colour(0xFFE05A47), false, false, {}
    });
    instrumentCatalog.push_back({
        "ins-theremin-3d", "Synth & Espressivi", "Spatial Theremin 3D", "Faust",
        "Sintetizzatore Espressivo Vettoriale 3D con Glide", colInstSynth.brighter(0.08f), false, false,
        { { "b0", "Antenna Volume", "Regola l'ampiezza continua del segnale d'uscita", colInstSynth, false, { 260.0f, 150.0f },
            { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true } } },
          { "b1", "Antenna Pitch & Glide", "Intona l'oscillatore con portamento fluido 3D", colInstPhys, false, { 540.0f, 150.0f },
            { { "scale", "Scala", 0.0f, 5.0f, 1.0f, 1.0f, "", true },
              { "decay", "Glide", 0.01f, 0.2f, 0.045f, 0.045f, " s", true } } } }
    });
    instrumentCatalog.push_back({
        "ins-granular-cloud", "Synth & Espressivi", "Granular Cloud", "MiMO Granular",
        "Sintesi granulare 3D (Posizione, Densita, Grano, Freeze)", juce::Colour(0xFFEA7461), false, false, {}
    });

    instrumentCatalog.push_back({
        "ins-single-sampler", "Campionamento & Voce", "Single Sampler", "MiMO Sampler",
        "Trascina file audio, Colpo/Melodia, Start/End & REC", juce::Colour(0xFFE05A47), false, false, {}
    });
    instrumentCatalog.push_back({
        "ins-folder-sampler", "Campionamento & Voce", "Folder Sampler", "MiMO Folder Sampler",
        "Cartelle annidate, Scope Lock & rotella Sample modulabile", juce::Colour(0xFFD9534F), false, false, {}
    });
    instrumentCatalog.push_back({
        "ins-beat-slicer", "Campionamento & Voce", "Beat Slicer", "MiMO Beat Slicer",
        "Taglio automatico 4-16 fette sync BPM & REC", juce::Colour(0xFFE05A47), false, false, {}
    });
    instrumentCatalog.push_back({
        "inst-vocal-track", "Campionamento & Voce", "Vocal & Audio Track", "MiMO Vocal Track",
        "Registrazione lineare multi-take (Take 1-4), Punch-in/out & Trim", juce::Colour(0xFFE05A47), false, false, {}
    });

    // 1..14 Moduli Categoria Isolati (raggruppati in cartella secondaria chiusa di default)
    const auto& bankCats = soundBank.getCategories();
    if (!bankCats.empty())
    {
        for (const auto& cat : bankCats)
        {
            const uint32_t hexCol = kCategoryColours[static_cast<size_t>(juce::jlimit(0, 13, cat.id - 1))];
            const int cnt = static_cast<int>(cat.presets.size());
            instrumentCatalog.push_back({
                cat.catalogId,
                "Libreria Suoni (14 Categorie)",
                cat.name + " (" + juce::String(cnt) + ")",
                "MiMO SF2",
                cat.subtitle + juce::String::fromUTF8(" \xe2\x80\xa2 Solo suoni interni + Manopola Strumento"),
                juce::Colour(hexCol),
                false,
                false,
                {}
            });
        }
    }
    else
    {
        struct FallbackCat { const char* id; const char* name; const char* sub; };
        static const FallbackCat kFallback[] = {
            { "ins-cat-01", "Piano & Gran Coda",            "Steinway B, Kawai, Osiris, Upright" },
            { "ins-cat-02", "Tastiere Elettriche & FM",     "Rhodes, Clavicembalo, TX81Z FM, Clavi" },
            { "ins-cat-03", "Mallet, Campane & Glass",      "Marimba, Vibrafono, Hang, Wine Glasses" },
            { "ins-cat-04", "Organi, Fisarmoniche & Harm.", "Organo a Canne, Drawbar, Fisarmonica" },
            { "ins-cat-05", "Chitarre, Arpa & Pizzicati",   "Classica, Elettrica, Arpa, Ukulele" },
            { "ins-cat-06", "Bassi Acustici & Synth",       "Contrabbasso, Fingered, TX81Z, Growly" },
            { "ins-cat-07", "Archi Orchestra & Cori",       "Violino, Violoncello, Ensemble, Coro" },
            { "ins-cat-08", "Fiati, Ottoni & Legni",        "Sax, Tromba, Corno, Flauti Barocchi" },
            { "ins-cat-09", "Strumenti del Mondo & Etnici", "Erhu, Kalimba, Mbira, Sitar, Balafon" },
            { "ins-cat-10", "Synth Lead & Solisti",         "Square, Saw, Cowsynth, Polysynth" },
            { "ins-cat-11", "Synth Pad & Atmosfere",        "Sweep, Crystal, Bowed Glass, Space" },
            { "ins-cat-12", "Batterie & Percussioni",       "Kit Studio, TR-808, Brush, Cajon, Timpani" },
            { "ins-cat-13", "Sperimentali Acustici",        "Piano Preparato, Vibrafono ad Arco, Incudine" },
            { "ins-cat-14", "Sperimentali Synth & Glitch",  "Cyborg Noise, Glitch, Squidotron, SFX" }
        };
        for (int i = 0; i < 14; ++i)
        {
            instrumentCatalog.push_back({
                kFallback[i].id, "Libreria Suoni (14 Categorie)", kFallback[i].name, "MiMO SF2",
                kFallback[i].sub, juce::Colour(kCategoryColours[static_cast<size_t>(i)]), false, false, {}
            });
        }
    }

    // Plugin Esterni VST3/CLAP smistati per funzione
    {
        auto& hostMgr = mimo::dsp::PluginHostManager::instance();
        const juce::Colour colVstInst(0xFFD14D3B);
        const auto extInsts = hostMgr.getKnownInstruments();
        for (size_t i = 0; i < extInsts.size(); ++i)
        {
            const auto& d = extInsts[i];
            const juce::String fmt = mimo::dsp::PluginHostManager::formatToString(d.format);
            const juce::String rawCat = d.category.toLowerCase();
            const juce::String catName = (rawCat.contains("drum") || rawCat.contains("perc"))
                ? "Batteria & Percussioni"
                : ((rawCat.contains("piano") || rawCat.contains("key") || rawCat.contains("synth"))
                    ? "Synth & Espressivi"
                    : "Plugin Esterni");
            instrumentCatalog.push_back({
                "ext-vst3-inst-" + juce::String(static_cast<int>(i) + 1),
                catName,
                d.name,
                fmt + " (" + d.vendor + ")",
                juce::String::fromUTF8("Strumento ") + fmt + juce::String::fromUTF8(" \xe2\x80\xa2 ") + d.version,
                colVstInst.brighter(0.10f),
                false, false, {}, {}, d.identifier, d.fileOrIdentifier
            });
        }
    }

    // Ritmo, Armonia & Mix (raggruppati 100% per funzione)
    const juce::Colour colUtilMix   = MiMOLookAndFeel::familyMix;
    const juce::Colour colUtilLoop  = juce::Colour(0xFF3CB371);
    const juce::Colour colUtilSeq   = juce::Colour(0xFFD97706);
    const juce::Colour colUtilHarm  = juce::Colour(0xFFCA8A04);
    const juce::Colour colUtilLfo   = juce::Colour(0xFFB86B1B);

    utilityCatalog = {
        { "util-drum-grid-sequencer",   "Ritmo & Sequencer",     "Drum Sequencer a Griglia",      "DSP",     "16 Step Drum Machine con 4 Tracce Indipendenti",             colUtilSeq,   false, false, {}, "Ritmo & Sequencer" },
        { "util-circle-sequencer",      "Ritmo & Sequencer",     "Sequencer Circolare Radiale",   "DSP",     "4 Anelli Poliritmici Concentrici con Lancetta e Trigger Out",colUtilSeq.darker(0.05f), false, false, {}, "Ritmo & Sequencer" },
        { "util-step-sequencer",        "Ritmo & Sequencer",     "Step Sequencer 8/16",           "DSP",     "Sequencer Melodico e Ritmico a 8/16 Step con Swing & Gate",  colUtilSeq.brighter(0.06f), false, false, {}, "Ritmo & Sequencer" },
        { "buddy-grids",                "Ritmo & Sequencer",     "Grids Topographic Drummer",     "Mutable", juce::CharPointer_UTF8("Pattern Drum Organico 2D con X/Y, Densità e Caos (BD/SD/HH)"), juce::Colour(0xFFC88B4B), false, false,
          { { "b0", "Stadio Uscita & BPM", "Regola il volume master e il tempo BPM", colUtilSeq, false, { 250.0f, 150.0f },
              { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "bpm", "BPM", 40.0f, 240.0f, 120.0f, 120.0f, "", true } } },
            { "b1", "Mappa Topografica & Timbro", juce::CharPointer_UTF8("Sposta il cursore nella mappa 2D e modula densità, timbro e decay"), colUtilHarm, false, { 550.0f, 150.0f },
              { { "map_x",   "Mappa X", 0.0f, 100.0f, 35.0f, 35.0f, " %", true },
                { "map_y",   "Mappa Y", 0.0f, 100.0f, 40.0f, 40.0f, " %", true },
                { "density", juce::CharPointer_UTF8("Densità"), 0.0f, 100.0f, 65.0f, 65.0f, " %", true },
                { "chaos",   "Caos",    0.0f, 100.0f, 15.0f, 15.0f, " %", true },
                { "tone",    "Timbro",  0.0f, 100.0f, 50.0f, 50.0f, " %", true },
                { "decay",   "Decay",   10.0f, 100.0f, 55.0f, 55.0f, " %", true } } } }, "Ritmo & Sequencer" },
        { "buddy-stochas",              "Ritmo & Sequencer",     "Stochas Polyrhythmic Sequencer","Surge",   "Sequencer Probabilistico con Step Indipendenti e Swing",      juce::Colour(0xFFD99B26), false, false,
          { { "b0", "Stadio Uscita & BPM", juce::CharPointer_UTF8("Controlla il volume d'uscita e la velocità di riproduzione"), colUtilSeq, false, { 250.0f, 150.0f },
              { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "bpm", "BPM", 40.0f, 240.0f, 120.0f, 120.0f, "", true } } },
            { "b1", "Controllo Poliritmico & Filtro", juce::CharPointer_UTF8("Lunghezza sequenza, probabilità, swing, filtro e decay"), colUtilHarm, false, { 550.0f, 150.0f },
              { { "steps",  "Passi",   1.0f, 16.0f, 16.0f, 16.0f, "", true },
                { "prob",   "Probab.", 0.0f, 100.0f, 85.0f, 85.0f, " %", true },
                { "swing",  "Swing",   0.0f, 100.0f, 15.0f, 15.0f, " %", true },
                { "cutoff", "Filtro",  150.0f, 8000.0f, 2400.0f, 2400.0f, " Hz", true },
                { "decay",  "Decay",   10.0f, 100.0f, 50.0f, 50.0f, " %", true } } } }, "Ritmo & Sequencer" },
        { "buddy-euclidean",            "Ritmo & Sequencer",     "Buddy Euclidean Trigger",       "DSP",     "Generatore Ritmico Euclideo E(k, n, rot) Sync BPM & Visual", colUtilSeq.brighter(0.10f), false, false, {}, "Ritmo & Sequencer" },
        { "util-midi-player",           "Ritmo & Sequencer",     "MIDI Groove & Chord Player",    "MiMO MIDI Deck", "Sfoglia pattern .mid, Scope Lock & rotella Pattern sync BPM", juce::Colour(0xFFEAB308), false, false, {}, "Ritmo & Sequencer" },
        { "util-trig-button",           "Ritmo & Sequencer",     "Tasto Trigger",                 "DSP",     "Pulsante tattile: clicca per inviare Trigger e Gate",         colUtilSeq.brighter(0.12f), false, false, {}, "Ritmo & Sequencer" },
        { "util-trig-router",           "Ritmo & Sequencer",     "Trigger Router & Probability",  "DSP",     "Smista Trigger su 4 Uscite (Round-Robin / Random / Divider)",colUtilSeq.darker(0.08f),   false, false, {}, "Ritmo & Sequencer" },

        { "util-piano-roll",            "Melodia & Accordi",     "Piano Roll Libero",             "DSP",     "Canvas Melodico a 16 Step con Tasti e Pitch CV",             colUtilSeq.brighter(0.12f), false, false, {}, "Melodia & Accordi" },
        { "util-arpeggiator",           "Melodia & Accordi",     "Arpeggiatore Espressivo",       "DSP",     "Arpeggiatore Sincronizzato (Up, Down, Up/Down, Random)",     colUtilSeq.brighter(0.18f), false, false, {}, "Melodia & Accordi" },
        { "buddy-marbles",              "Melodia & Accordi",     "Marbles Melodic Companion",     "Mutable", juce::CharPointer_UTF8("Generatore Melodico con Registro Déjà Vu e Scale Modali"),     colUtilHarm.darker(0.04f), false, false,
          { { "b0", "Stadio Uscita & BPM", "Regola il volume d'uscita e il clock rate", colUtilSeq, false, { 250.0f, 150.0f },
              { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "bpm", "BPM", 40.0f, 240.0f, 120.0f, 120.0f, "", true } } },
            { "b1", juce::CharPointer_UTF8("Déjà Vu & Timbro"), "Blocca il loop melodico e regola estensione, scala e timbro FM", colUtilHarm, false, { 550.0f, 150.0f },
              { { "dejavu", juce::CharPointer_UTF8("Déjà Vu"), 0.0f, 100.0f, 85.0f, 85.0f, " %", true },
                { "length", "Passi",   1.0f, 16.0f, 8.0f, 8.0f, "", true },
                { "spread", "Ottave",  1.0f, 4.0f, 2.0f, 2.0f, "", true },
                { "scale",  "Scala",   0.0f, 4.0f, 3.0f, 3.0f, "", true },
                { "timbre", "Timbro",  0.0f, 100.0f, 45.0f, 45.0f, " %", true },
                { "decay",  "Decay",   10.0f, 100.0f, 50.0f, 50.0f, " %", true } } } }, "Melodia & Accordi" },
        { "buddy-parsimonious",         "Melodia & Accordi",     "Parsimonious Chord Machine",    "NeoRiem", "Conduzione Voci Armonica Fluida senza Salti Paralleli",      colUtilHarm.brighter(0.08f), false, false,
          { { "b0", "Stadio Uscita & BPM", "Controlla il livello generale e la cadenza degli accordi", colUtilHarm, false, { 250.0f, 150.0f },
              { { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "bpm", "BPM", 40.0f, 240.0f, 120.0f, 120.0f, "", true } } },
            { "b1", "Armonia & Parsimonia", juce::CharPointer_UTF8("Regola la fluidità della conduzione voci, lo stile, il voicing e il colore"), colUtilSeq, false, { 550.0f, 150.0f },
              { { "motion", juce::CharPointer_UTF8("Fluidità"), 0.0f, 100.0f, 90.0f, 90.0f, " %", true },
                { "type",   "Stile",   0.0f, 9.0f, 1.0f, 1.0f, "", true },
                { "rhythm", "Groove",  0.0f, 3.0f, 0.0f, 0.0f, "", true },
                { "spread", "Voicing", 0.0f, 2.0f, 0.0f, 0.0f, "", true },
                { "tone",   "Colore",  0.0f, 100.0f, 45.0f, 45.0f, " %", true } } } }, "Melodia & Accordi" },
        { "util-chord-generator",       "Melodia & Accordi",     "Chord Machine & Harmonizer",    "DSP",     "Generatore / Armonizzatore Accordi a 4 Voci (MIDI In/Out)",  colUtilHarm,  false, false, {}, "Melodia & Accordi" },
        { "ut-scale-lock",              "Melodia & Accordi",     "Smart Scale Quantizer",         "Bespoke", "Quantizzatore Intonazione CV & MIDI su Scale Modali",        colUtilHarm.brighter(0.10f), false, false, {}, "Melodia & Accordi" },
        { "util-harmonic-brain",        "Melodia & Accordi",     "Harmonic Brain (Helio)",        "DSP",     "Analisi Tonale Krumhansl-Schmuckler & 4 Accordi Consigliati",colUtilHarm.brighter(0.18f), false, false, {}, "Melodia & Accordi" },
        { "buddy-chord",                "Melodia & Accordi",     "Buddy Accordo",                 "DSP",     "Controllo Tonica e Tipo di Accordo con Pin Sync",            juce::Colour(0xFF34A853), false, false,
          { { "b0", "Controllo Accordo", "Seleziona Tonica (C..B) e Tipo Accordo", juce::Colour(0xFF34A853), false, { 250.0f, 150.0f },
              { { "root", "NOTA", 0.0f, 11.0f, 0.0f, 0.0f, "", true },
                { "type", "TIPO", 0.0f, 7.0f, 0.0f, 0.0f, "", false } } } }, "Melodia & Accordi" },
        { "buddy-vocal-sketch",         "Melodia & Accordi",     "Vocal Sketch Buddy",            "AI-Voice", "Canticchia Melodia o Beatbox e Trasformali in Canzone sul Canvas", colUtilHarm.brighter(0.14f), false, false,
          { { "b0", "Cattura & Quantizzazione", "Regola la precisione ritmica sulla griglia", colUtilHarm, false, { 260.0f, 140.0f },
              { { "quantize", "Quantizza", 0.0f, 100.0f, 85.0f, 85.0f, " %", true },
                { "bpm",      "BPM",       40.0f, 240.0f, 120.0f, 120.0f, "", true } } } }, "Melodia & Accordi" },

        { "node-song-mixer",            "Tempo, Mix & Struttura","Song Part Mixer",               "DSP",     "Mixer Multi-Traccia con Espansione Sezioni [+] [-]",         colUtilMix, false, false, {}, "Tempo, Mix & Struttura" },
        { "track-node",                 "Tempo, Mix & Struttura","Traccia Canzone / Pattern",     "DSP",     "Hub Strumenti Rinominabile con Sequencer 8-Step Integrato",   colUtilMix.darker(0.06f), false, false, {}, "Tempo, Mix & Struttura" },
        { "util-phrase-director",       "Tempo, Mix & Struttura","Phrase-Seq Song Director",      "DSP",     "Regia Struttura Brano a Blocchi con Cambio Scene Automatico", colUtilMix.brighter(0.06f), false, false, {}, "Tempo, Mix & Struttura" },
        { "buddy-style-director",       "Band Buddy & Stile",    "Buddy Style & Band Director 2.0","MiMO Band","Regia Musicale Estensibile (10+ Stili, Battute Auto/SongMap/Mani 3D) -> Bus sync:style", juce::Colour(0xFFE07A22), false, false,
          { { "b0", "Regia Stile & Limiti", "Seleziona Stile, Tonica e Limiti Min/Max per Mano 1/2 e Progressione", juce::Colour(0xFFE07A22), false, { 350.0f, 284.0f },
              { { "style",   "Stile",   0.0f, 9.0f, 0.0f, 0.0f, "", false },
                { "root",    "Tonica",  0.0f, 11.0f, 0.0f, 0.0f, "", true },
                { "min_lim", "Min Lim", 0.0f, 0.9f, 0.15f, 0.15f, "", true },
                { "max_lim", "Max Lim", 0.1f, 1.0f, 0.85f, 0.85f, "", true } } } }, "Band Buddy & Stile" },
        { "buddy-drummer",              "Band Buddy & Stile",    "Buddy Drummer & Percussions",   "MiMO Band", "Batterista 5 Voci + Perc Euclidee, Fill su Battute 4/8 e Pin Lock", juce::Colour(0xFFE25D4E), false, false,
          { { "b0", "Groove & Fill", "Complessita, Energia, Frequenza Fill, Swing e Layer Percussivo", juce::Colour(0xFFE25D4E), false, { 348.0f, 294.0f },
              { { "complexity", "Compl.",    0.0f, 100.0f, 45.0f, 45.0f, " %", true },
                { "energy",     "Energia",   0.0f, 100.0f, 65.0f, 65.0f, " %", true },
                { "fill_mode",  "Fill",      0.0f, 3.0f,   1.0f,  1.0f,  "",   false },
                { "swing",      "Swing",     0.0f, 45.0f,  8.0f,  8.0f,  " %", true },
                { "perc",       "Perc.",     0.0f, 100.0f, 42.0f, 42.0f, " %", true } } } }, "Band Buddy & Stile" },
        { "buddy-bass",                 "Band Buddy & Stile",    "Buddy Bassist",                 "MiMO Band", "Bassista Intelligente con Kick-Lock Reale, Approach Notes e 7 Stili", juce::Colour(0xFF3A8DDE), false, false,
          { { "b0", "Linea Basso & Incastro", "Stile linea, Aggancio Cassa, Densita, Approccio e Ottava", juce::Colour(0xFF3A8DDE), false, { 348.0f, 294.0f },
              { { "line_style", "Linea",     0.0f, 6.0f,   0.0f,  0.0f,  "",   false },
                { "kick_lock",  "Kick-Lock", 0.0f, 100.0f, 70.0f, 70.0f, " %", true },
                { "density",    "Densita",   0.0f, 100.0f, 55.0f, 55.0f, " %", true },
                { "approach",   "Approccio", 0.0f, 3.0f,   1.0f,  1.0f,  "",   false },
                { "octave",     "Ottava",    1.0f, 3.0f,   2.0f,  2.0f,  "",   false } } } }, "Band Buddy & Stile" },
        { "buddy-piano",                "Band Buddy & Stile",    "Buddy Piano & Chords",          "MiMO Band", "Pianista con 7 Comping, 6 Voicing, Voice Leading fluido e Tastiera Live", juce::Colour(0xFF38B89A), false, false,
          { { "b0", "Armonia & Tastiera", "Comping ritmico, Voicing (Triad..Open), Conduzione Voci, Strum e Ottava", juce::Colour(0xFF38B89A), false, { 348.0f, 294.0f },
              { { "comping",    "Comping",   0.0f, 6.0f,   1.0f,  1.0f,  "",   false },
                { "voicing",    "Voicing",   0.0f, 5.0f,   1.0f,  1.0f,  "",   false },
                { "voice_lead", "Fluidita",  0.0f, 100.0f, 80.0f, 80.0f, " %", true },
                { "strum",      "Strum",     0.0f, 100.0f, 25.0f, 25.0f, " %", true },
                { "octave",     "Ottava",    2.0f, 5.0f,   3.0f,  3.0f,  "",   false } } } }, "Band Buddy & Stile" },
        { "buddy-guitar",               "Band Buddy & Stile",    "Buddy Guitarist 6-String",      "MiMO Band", "Chitarrista 6 Corde reali con Pennata Giu/Su, Chuck, Palm Mute e Voicing", juce::Colour(0xFFD98B2B), false, false,
          { { "b0", "Tecnica & Pennata", "Tecnica ritmica, Posizione manico, Velocita pennata, Palm Mute e Umano", juce::Colour(0xFFD98B2B), false, { 348.0f, 294.0f },
              { { "technique", "Tecnica",   0.0f, 5.0f,   0.0f,  0.0f,  "",   false },
                { "voicing",   "Voicing",   0.0f, 4.0f,   0.0f,  0.0f,  "",   false },
                { "strum_spd", "Pennata",   0.0f, 100.0f, 45.0f, 45.0f, " %", true },
                { "palm_mute", "Palm Mute", 0.0f, 100.0f, 15.0f, 15.0f, " %", true },
                { "humanize",  "Umano",     0.0f, 100.0f, 30.0f, 30.0f, " %", true } } } }, "Band Buddy & Stile" },
        { "buddy-melody",               "Band Buddy & Stile",    "Buddy Melodist & Hook",         "MiMO Band", "Compositore di Hook con Frasi A-A'-B-A, Contorno, Respiro e Storico 5 Idee", juce::Colour(0xFF8B63E6), false, false,
          { { "b0", "Contorno & Frase", "Contorno melodico, Densita, Respiro, Colore/Tensione e DejaVu", juce::Colour(0xFF8B63E6), false, { 348.0f, 294.0f },
              { { "contour",  "Contorno",  0.0f, 4.0f,   0.0f,  0.0f,  "",   false },
                { "density",  "Densita",   0.0f, 100.0f, 48.0f, 48.0f, " %", true },
                { "space",    "Respiro",   0.0f, 100.0f, 35.0f, 35.0f, " %", true },
                { "tension",  "Tensione",  0.0f, 100.0f, 28.0f, 28.0f, " %", true },
                { "dejavu",   "Deja Vu",   0.0f, 100.0f, 72.0f, 72.0f, " %", true } } } }, "Band Buddy & Stile" },
        { "buddy-bpm",                  "Tempo, Mix & Struttura","Buddy Master BPM",              "DSP",     "Controllo Tempo BPM con Potenziometro, Schermo LCD e Frecce", MiMOLookAndFeel::crayonOchre, false, false,
          { { "b0", "Controllo BPM", "Regola il tempo principale da 30 a 300 BPM", MiMOLookAndFeel::crayonOchre, false, { 250.0f, 150.0f },
              { { "bpm", "BPM", 30.0f, 300.0f, 120.0f, 120.0f, " BPM", true } } } }, "Tempo, Mix & Struttura" },
        { "buddy-steps",                "Tempo, Mix & Struttura","Buddy Master Steps",            "DSP",     "Controllo Numero Step Sequencer con Potenziometro ed LCD", MiMOLookAndFeel::crayonLilac, false, false,
          { { "b0", "Controllo Step", "Regola il numero di passi della sequenza da 1 a 64", MiMOLookAndFeel::crayonLilac, false, { 250.0f, 150.0f },
              { { "steps", "STEPS", 1.0f, 64.0f, 16.0f, 16.0f, " STEPS", false } } } }, "Tempo, Mix & Struttura" },
        { "util-clocked-master",        "Tempo, Mix & Struttura","Clock Divider (3 Canali)",      "DSP",     "Divisore Clock Sample-Accurate a 3 Uscite, Swing & Tap",     MiMOLookAndFeel::crayonOchre, false, false, {}, "Tempo, Mix & Struttura" },
        { "ut-looper-tape",             "Tempo, Mix & Struttura","Analog Tape Looper",            "DSP",     "Registratore Magnetico a Bobine Rotanti (Rec/Play/Dub/Rev)", colUtilLoop,  false, false, {}, "Tempo, Mix & Struttura" },

        { "mod-lfo-poly",               "Modulazione & CV",      "LFO Multi-Onda",                "DSP",     "Oscillatore LFO Multi-Forma d'Onda (Sin, Tri, Saw, S&H)",    colUtilLfo,   false, false, {}, "Modulazione & CV" },
        { "mod-env-follower",           "Modulazione & CV",      "Dynamic Envelope Follower",     "DSP",     "Estrattore d'Inviluppo Dinamico Audio-to-CV (Peak & RMS)",   colUtilLfo.brighter(0.08f),  false, false, {}, "Modulazione & CV" },
        { "buddy-number",               "Modulazione & CV",      "Buddy Macro / Value (Hub CV)",  "Math",    "Hub CV 1-a-Molti: una manopola Macro + Preset [0/.25/.5/1] per guidare piu nodi insieme", juce::Colour(0xFFD99B26), false, false,
          { { "b0", "Macro CV Hub", "Controlla contemporaneamente piu nodi e ingressi di Buddy Math", juce::Colour(0xFFD99B26), false, { 248.0f, 162.0f },
              { { "val", "MACRO", 0.0f, 1.0f, 0.5f, 0.5f, "", true } } } }, "Modulazione & CV" },
        { "buddy-invert",               "Modulazione & CV",      "Buddy Inverti Polarita",       "Math",    "Inverte Segnale CV o Fader (Unipolare 1-x o Bipolare -x)", juce::Colour(0xFFC27A24), false, false,
          { { "b0", "Inversione Rapida", "Inverte la direzione della modulazione con 1 click", juce::Colour(0xFFC27A24), false, { 250.0f, 150.0f },
              { { "mode", "MODO", 0.0f, 1.0f, 0.0f, 0.0f, "", false } } } }, "Modulazione & CV" },
        { "buddy-math",                 "Modulazione & CV",      "Buddy Math (Blender Node)",     "Math",    "16 Operazioni CV Stile Blender (Add, Sub, Mul, Div, Map, SmoothMin, Sine) con Clamp", juce::Colour(0xFFB4781E), false, false,
          { { "b0", "Calcoli & Operandi", "Seleziona Operazione, Clamp e valori inline che spariscono quando cablati", juce::Colour(0xFFB4781E), false, { 216.0f, 168.0f },
              { { "op",    "MODO",  0.0f, 15.0f, 0.0f, 0.0f, "", false },
                { "a",     "VAL A", 0.0f, 1.0f,  0.5f, 0.5f, "", true },
                { "b",     "VAL B", 0.0f, 1.0f,  0.5f, 0.5f, "", true },
                { "c",     "VAL C", 0.0f, 1.0f,  0.0f, 0.0f, "", true },
                { "clamp", "CLAMP", 0.0f, 1.0f,  1.0f, 1.0f, "", false } } } }, "Modulazione & CV" },

        { "ext-lua-script",             "Script & Estensioni",   "Lua 5.4 Sandbox Node",          "Lua",     "Carica o scrivi script Lua real-time per Trigger, MIDI e CV", juce::Colour(0xFF8C583A), false, false, {}, "Script & Estensioni" }
    };

    // Popolamento automatico script .lua della Community (bundled + cartella CommunityPacks/scripts)
    {
        auto addLuaDir = [&](const juce::File& dir, const juce::String& tag, int& idxCounter)
        {
            if (!dir.isDirectory()) return;
            for (const auto& f : dir.findChildFiles(juce::File::findFiles, false, "*.lua"))
            {
                juce::String sName, sAuthor, sLic, sMode;
                mimo::data::CommunityMarketplace::parseLuaMetadata(f.loadFileAsString(), sName, sAuthor, sLic, sMode);
                if (sName.isEmpty()) sName = f.getFileNameWithoutExtension();
                utilityCatalog.push_back({
                    "ext-lua-" + juce::String(idxCounter++),
                    "Script & Estensioni",
                    sName,
                    "Lua 5.4 (" + (sMode.isNotEmpty() ? sMode : "custom") + ")",
                    (sAuthor.isNotEmpty() ? (sAuthor + " • ") : "") + tag,
                    juce::Colour(0xFFA06B49),
                    false, false, {}, "Script & Estensioni", {}, {}, f.getFullPathName()
                });
            }
        };
        int luaIdx = 1;
        addLuaDir(mimo::data::CommunityMarketplace::findResourcesDirectory().getChildFile("community_scripts"), "Script Base MIT", luaIdx);
        addLuaDir(mimo::data::CommunityMarketplace::getCommunityPacksDirectory().getChildFile("scripts"), "Pack Locale .lua", luaIdx);
    }

    // 5a Macro-Sezione: VISUAL & LUCI (sorgenti, nodi proprietari, effetti e uscite palco)
    visualCatalog.clear();
    visualCatalog = {
        { "vis-synth-gen",     "Sorgenti Video & Generative", "Generatore Scenico MiMO",   "MiMO Visual", "6 Stili Generativi Audio-Reattivi (Aurora, Particelle Vento, Anelli, Griglia...)", MiMOLookAndFeel::familyVisual, false, false, {} },
        { "vis-camera-in",     "Sorgenti Video & Generative", "Camera / Video In",         "MiMO Visual", "Feed webcam live per shader, mixer e uscite palco", MiMOLookAndFeel::familyVisual, false, false, {} },
        { "vis-folder-deck",   "Sorgenti Video & Generative", "Visual & Clip Folder Deck", "MiMO Visual", "Cartelle immagini/GIF/clip con Scope Lock & rotella Clip", MiMOLookAndFeel::familyVisual, false, false, {} },

        { "vis-isf-shader",    "Effetti, Colore & Mixing",    "Shader ISF / GLSL",         "ISF Shader",  "10 Effetti Video + file .fs/.isf reattivi a suono e beat", MiMOLookAndFeel::familyVisual, false, false, {} },
        { "vis-color-palette", "Effetti, Colore & Mixing",    "Regia Colore & Atmosfera",  "MiMO Visual", "6 Palette sceniche sincronizzate per Video, WLED e DMX", MiMOLookAndFeel::familyVisual, false, false, {} },
        { "vis-layer-mixer",   "Effetti, Colore & Mixing",    "Video Mixer A/B & Blend",   "MiMO Visual", "Crossfade e fusione 2 sorgenti (Mix, Additivo, Schermo, Diff.)", MiMOLookAndFeel::familyVisual, false, false, {} },
        { "vis-beat-pulse",    "Effetti, Colore & Mixing",    "Visual Beat Pulse",         "MiMO Visual", "Impulsi video a tempo di battute (Trigger / Sync BPM / Flash)", MiMOLookAndFeel::familyVisual, false, false, {} },

        { "vis-stage-out",     "Uscite Palco & Luci",         "Stage Projector Out",       "Stage Video", "Finestra secondaria fullscreen pulita per proiettore o TV", MiMOLookAndFeel::familyVisual, false, false, {} },
        { "vis-wled-out",      "Uscite Palco & Luci",         "WLED Wi-Fi LED",            "WLED DRGB",   "Trasmissione UDP live a strisce LED WLED su Wi-Fi (porta 21324)", MiMOLookAndFeel::familyVisual, false, false, {} },
        { "vis-artnet-out",    "Uscite Palco & Luci",         "Art-Net / DMX Out",         "Art-Net DMX", "Invio pacchetti Art-Net DMX512 a fari e dimmer da palco (porta 6454)", MiMOLookAndFeel::familyVisual, false, false, {} }
    };

    effectCatalog.clear();

    // Effetti Audio: gamma coerente Viola / Indaco / Lavanda (zero verdi/rossi/blu input)
    // Volume è SEMPRE la prima manopola esposta a sinistra!
    const juce::Colour colFxFilterDark = juce::Colour(0xFF6D28D9); // Viola Profondo (Filtri)
    const juce::Colour colFxFilterMid  = juce::Colour(0xFF7C3AED); // Viola Intenso (Ladder / Formant)
    const juce::Colour colFxDrive      = juce::Colour(0xFF9333EA); // Ametista (Dinamica & Saturazione)
    const juce::Colour colFxMod        = juce::Colour(0xFF7E6CE8); // Indaco-Viola (Pitch / Chorus / Phaser)
    const juce::Colour colFxSpace      = juce::Colour(0xFF8B5CF6); // Viola Base (Delay & Glitch)
    const juce::Colour colFxReverb     = juce::Colour(0xFFA78BFA); // Lavanda (FDN Reverb)

    {
        CatalogItem filtro;
        filtro.id = "fx-filtro-svf";
        filtro.category = "Tono & Filtri";
        filtro.name = "ZDF State Variable Filter";
        filtro.engine = "Faust";
        filtro.hint = "12dB/oct Zero-Delay Feedback Resonant Filter";
        filtro.colour = colFxFilterDark;
        filtro.isEffect = true;
        filtro.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", juce::CharPointer_UTF8("Controlla il Volume principale (1° knob) e il bilanciamento Dry/Wet"), colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true } } },
            { "b1", "Filtro SVF ZDF 12dB", "Taglia le frequenze sopra il Cutoff con risonanza analogica", colFxFilterDark, false, { 550.0f, 155.0f },
              { { "cutoff",    "Cutoff",    20.0f, 18000.0f, 1800.0f, 1800.0f, " Hz", true },
                { "res",       "Risonanza", 0.1f, 10.0f, 1.4f, 1.4f, "", true },
                { "mode",      "Modo",      0.0f, 2.0f, 0.0f, 0.0f, "", true },
                { "mod_wheel", "Mod Wheel", 0.0f, 100.0f, 0.0f, 0.0f, " %", true } } }
        };
        effectCatalog.push_back(filtro);
    }

    {
        CatalogItem moog;
        moog.id = "fx-moog-ladder";
        moog.category = "Tono & Filtri";
        moog.name = "Transistor Ladder Filter 24dB";
        moog.engine = "Faust";
        moog.hint = "Vintage 4-Pole 24dB Moog Ladder with Transistor Drive";
        moog.colour = colFxFilterMid;
        moog.isEffect = true;
        moog.templateBlocks = {
            { "b0", "Uscita, Drive & Mix", juce::CharPointer_UTF8("Regola il Volume (1° knob), la saturazione e il Mix"), colFxDrive, false, { 250.0f, 155.0f },
              { { "vol",   "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "drive", "Drive",  0.0f, 24.0f, 6.0f, 6.0f, " dB", true },
                { "mix",   "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true } } },
            { "b1", "Moog Ladder 4-Poli", "Filtro passa-basso 24dB/oct con stadi a transistor tanh", colFxFilterMid, false, { 560.0f, 155.0f },
              { { "cutoff",    "Cutoff",    20.0f, 18000.0f, 1200.0f, 1200.0f, " Hz", true },
                { "res",       "Risonanza", 0.0f, 100.0f, 45.0f, 45.0f, " %", true },
                { "mod_wheel", "Mod Wheel", 0.0f, 100.0f, 0.0f, 0.0f, " %", true } } }
        };
        effectCatalog.push_back(moog);
    }

    {
        CatalogItem comp;
        comp.id = "fx-compressor";
        comp.category = "Dinamica, Calore & Voce";
        comp.name = "Compressor & Sidechain";
        comp.engine = "DSP";
        comp.hint = "Studio Dynamics Compressor with Soft Knee, Auto-Makeup & Sidechain";
        comp.colour = colFxDrive.darker(0.10f);
        comp.isEffect = true;
        comp.templateBlocks = {
            { "b0", "Compressore & Sidechain", "Controllo dinamica con ingresso Sidechain (audio:sidechain)", colFxDrive, false, { 250.0f, 155.0f },
              { { "vol",     "Volume",   0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "thresh",  "Soglia", -48.0f, 0.0f,  -18.0f, -18.0f, " dB", true },
                { "ratio",   "Ratio",    1.0f, 12.0f,  4.0f,   4.0f,  ":1", true },
                { "mix",     "Mix",      0.0f, 100.0f, 100.0f, 100.0f, " %", true },
                { "attack",  "Attacco",  0.5f, 80.0f,  10.0f,  10.0f, " ms", true },
                { "release", "Rilascio", 20.0f, 600.0f, 140.0f, 140.0f, " ms", true },
                { "knee",    "Knee",     0.0f, 18.0f,  6.0f,   6.0f,  " dB", true },
                { "makeup",  "Makeup",   0.0f, 18.0f,  0.0f,   0.0f,  " dB", true } } }
        };
        effectCatalog.push_back(comp);
    }

    {
        CatalogItem sat;
        sat.id = "fx-saturazione-soft";
        sat.category = "Dinamica, Calore & Voce";
        sat.name = "Tape Saturator & Overdrive";
        sat.engine = "Faust";
        sat.hint = "Warm Triode Tube & Tape Saturation";
        sat.colour = colFxDrive;
        sat.isEffect = true;
        sat.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", juce::CharPointer_UTF8("Controlla il Volume d'uscita (1° knob) e il Mix parallelo"), colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true } } },
            { "b1", "Saturatore a Nastro", "Aggiunge armoniche calde tramite distorsione morbida cubica", colFxDrive, false, { 550.0f, 155.0f },
              { { "drive", "Drive", 0.0f, 36.0f, 12.0f, 12.0f, " dB", true },
                { "tone",  "Tono",  400.0f, 16000.0f, 6500.0f, 6500.0f, " Hz", true } } }
        };
        effectCatalog.push_back(sat);
    }

    {
        CatalogItem bc;
        bc.id = "fx-bitcrush";
        bc.category = "Dinamica, Calore & Voce";
        bc.name = "Vintage Lofi Bitcrusher";
        bc.engine = "Bespoke";
        bc.hint = "Digital Resolution & Downsample Degradation";
        bc.colour = colFxDrive.brighter(0.08f);
        bc.isEffect = true;
        bc.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", juce::CharPointer_UTF8("Controlla il Volume d'uscita (1° knob) e il Mix Dry/Wet"), colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true } } },
            { "b1", "Crush & Downsample", juce::CharPointer_UTF8("Riduce la profondità in bit e la frequenza di campionamento"), colFxDrive, false, { 550.0f, 155.0f },
              { { "crush",      "Crush",      0.0f, 100.0f, 35.0f, 35.0f, " %", true },
                { "downsample", "Downsample", 0.0f, 100.0f, 15.0f, 15.0f, " %", true } } }
        };
        effectCatalog.push_back(bc);
    }

    {
        CatalogItem at;
        at.id = "fx-autotune";
        at.category = "Dinamica, Calore & Voce";
        at.name = "Vocal Auto-Pitch Correction";
        at.engine = "DSP";
        at.hint = "Real-Time Autotalent Scale Quantization & Hard-Tune";
        at.colour = juce::Colour(0xFF8B5CF6);
        at.isEffect = true;
        at.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", juce::CharPointer_UTF8("Controlla il Volume principale (1° knob) e il Mix Dry/Wet"), colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true } } },
            { "b1", "Intonazione Vocale", juce::CharPointer_UTF8("Velocità di correzione snap e quantizzazione su scala modale"), colFxDrive, false, { 550.0f, 155.0f },
              { { "speed", juce::CharPointer_UTF8("Velocità"), 0.0f, 100.0f, 85.0f, 85.0f, " %", true },
                { "scale", "Scala",    0.0f, 5.0f, 0.0f, 0.0f, "", true } } }
        };
        effectCatalog.push_back(at);
    }

    {
        CatalogItem shuf;
        shuf.id = "fx-shuffler";
        shuf.category = "Movimento & Glitch";
        shuf.name = "Buffer Shuffler & Beat Repeat";
        shuf.engine = "DSP";
        shuf.hint = "Bespoke Glitch Stutter, Slicing & Probabilistic Repeat";
        shuf.colour = juce::Colour(0xFFA855F7);
        shuf.isEffect = true;
        shuf.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", juce::CharPointer_UTF8("Regola il Volume principale (1° knob) e il bilanciamento Dry/Wet"), colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true } } },
            { "b1", "Stutter & Griglia", juce::CharPointer_UTF8("Divisione temporale (1/4..1/32), ripetizioni e probabilità"), colFxSpace, false, { 550.0f, 155.0f },
              { { "grid",    "Griglia", 0.0f, 3.0f, 2.0f, 2.0f, "", true },
                { "repeats", "Ripetiz.",1.0f, 8.0f, 4.0f, 4.0f, " x", true },
                { "chance",  "Probab.", 0.0f, 100.0f, 40.0f, 40.0f, " %", true } } }
        };
        effectCatalog.push_back(shuf);
    }

    {
        CatalogItem chorus;
        chorus.id = "fx-chorus-bbd";
        chorus.category = "Movimento & Glitch";
        chorus.name = "BBD Stereo Ensemble Chorus";
        chorus.engine = "Faust";
        chorus.hint = "Bucket-Brigade Analog Chorus with Dual LFO";
        chorus.colour = colFxMod;
        chorus.isEffect = true;
        chorus.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", juce::CharPointer_UTF8("Controlla il Volume principale (1° knob) e la profondità Mix"), colFxSpace, false, { 250.0f, 155.0f },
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
        delay.category = "Spazio & Eco";
        delay.name = "Tape Echo & Ping-Pong Delay";
        delay.engine = "Faust";
        delay.hint = "Vintage Analogue Tape Delay with Flutter & Tone";
        delay.colour = colFxSpace;
        delay.isEffect = true;
        delay.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", juce::CharPointer_UTF8("Controlla il Volume principale (1° knob) e il livello dell'eco"), colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 35.0f, 35.0f, " %", true } } },
            { "b1", "Linea di Ritardo Nastro", "Ripete il suono nel tempo con filtro passa-basso nel feedback", colFxSpace, false, { 550.0f, 155.0f },
              { { "time", "Tempo",    20.0f, 1200.0f, 380.0f, 380.0f, " ms", true },
                { "fb",   "Feedback", 0.0f, 95.0f, 45.0f, 45.0f, " %", true } } }
        };
        effectCatalog.push_back(delay);
    }

    {
        CatalogItem ir;
        ir.id = "fx-ir-convolver";
        ir.category = "Spazio & Eco";
        ir.name = "Space / IR Convolver";
        ir.engine = "JUCE Convolution";
        ir.hint = "Riverbero a convoluzione su cartelle IR .wav + Scope Lock";
        ir.colour = colFxReverb;
        ir.isEffect = true;
        effectCatalog.push_back(ir);
    }

    {
        CatalogItem rev;
        rev.id = "fx-riverbero-fdn";
        rev.category = "Spazio & Eco";
        rev.name = "Lush FDN Reverb";
        rev.engine = "Faust";
        rev.hint = "High-Density Feedback Delay Network Reverb";
        rev.colour = colFxReverb;
        rev.isEffect = true;
        rev.templateBlocks = {
            { "b0", "Stadio Uscita & Mix", juce::CharPointer_UTF8("Controlla il Volume principale (1° knob) e la quantità di riverbero"), colFxMod, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 35.0f, 35.0f, " %", true } } },
            { "b1", "Rete Diffusione FDN", "Simula le riflessioni acustiche di una stanza o cattedrale", colFxReverb, false, { 550.0f, 155.0f },
              { { "room", "Stanza",   0.0f, 100.0f, 75.0f, 75.0f, " %", true },
                { "damp", "Smorzam.", 0.0f, 100.0f, 40.0f, 40.0f, " %", true } } }
        };
        effectCatalog.push_back(rev);
    }

    {
        CatalogItem ms20;
        ms20.id = "fx-ms20-acid";
        ms20.category = "Tono & Filtri";
        ms20.name = "MS-20 Sallen-Key Acid Filter";
        ms20.engine = "DSP";
        ms20.hint = "Dual HP+LP Sallen-Key Filter with Asymmetric Diode Clip";
        ms20.colour = colFxFilterDark.brighter(0.06f);
        ms20.isEffect = true;
        ms20.templateBlocks = {
            { "b0", "MS-20 Acid", "Filtro aggressivo a diodi auto-oscillante", colFxFilterDark, false, { 250.0f, 155.0f },
              { { "vol",       "Volume",    0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix",       "Mix",       0.0f, 100.0f, 100.0f, 100.0f, " %", true },
                { "cutoff_lp", "Cutoff LP", 40.0f, 18000.0f, 2200.0f, 2200.0f, " Hz", true },
                { "cutoff_hp", "Cutoff HP", 20.0f, 4000.0f, 80.0f, 80.0f, " Hz", true },
                { "res",       "Peak/Res",  0.0f, 100.0f, 55.0f, 55.0f, " %", true },
                { "drive",     "Diode Drv", 0.0f, 24.0f, 8.0f, 8.0f, " dB", true },
                { "mod_wheel", "Mod Wheel", 0.0f, 100.0f, 0.0f, 0.0f, " %", true } } }
        };
        effectCatalog.push_back(ms20);
    }

    {
        CatalogItem formant;
        formant.id = "fx-formant-vowel";
        formant.category = "Tono & Filtri";
        formant.name = "Formant Vocal Vowel Filter";
        formant.engine = "DSP";
        formant.hint = "3-Band Parallel Vocal Formant Morph (A-E-I-O-U)";
        formant.colour = colFxFilterMid.brighter(0.08f);
        formant.isEffect = true;
        formant.templateBlocks = {
            { "b0", "Formant Vowel", "Trasforma il segnale in vocali cantate A-E-I-O-U", colFxFilterMid, false, { 250.0f, 155.0f },
              { { "vol",       "Volume",    0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix",       "Mix",       0.0f, 100.0f, 100.0f, 100.0f, " %", true },
                { "vowel",     "Vocale",    0.0f, 100.0f, 25.0f, 25.0f, " %", true },
                { "shift",     "Shift",    -12.0f, 12.0f, 0.0f, 0.0f, " st", true },
                { "res",       "Ris. Q",    2.0f, 25.0f, 10.0f, 10.0f, "", true },
                { "drive",     "Drive",     0.0f, 18.0f, 4.0f, 4.0f, " dB", true },
                { "mod_wheel", "Mod Wheel", 0.0f, 100.0f, 0.0f, 0.0f, " %", true } } }
        };
        effectCatalog.push_back(formant);
    }

    {
        CatalogItem comb;
        comb.id = "fx-comb-resonator";
        comb.category = "Spazio & Eco";
        comb.name = "Tuned Modal Comb Resonator";
        comb.engine = "DSP";
        comb.hint = "Rings-Style Tuned Waveguide & Metallic/String Resonator";
        comb.colour = colFxSpace.darker(0.08f);
        comb.isEffect = true;
        comb.templateBlocks = {
            { "b0", "Comb Resonator", "Risonatore modale accordato per corde e tubi", colFxSpace, false, { 250.0f, 155.0f },
              { { "vol",       "Volume",    0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix",       "Mix",       0.0f, 100.0f, 75.0f, 75.0f, " %", true },
                { "pitch",     "Pitch",     55.0f, 880.0f, 110.0f, 110.0f, " Hz", true },
                { "decay",     "Decay",     0.0f, 99.0f, 82.0f, 82.0f, " %", true },
                { "damp",      "Damping",   0.0f, 100.0f, 35.0f, 35.0f, " %", true },
                { "structure", "Structure", 0.0f, 100.0f, 25.0f, 25.0f, " %", true },
                { "mod_wheel", "Mod Wheel", 0.0f, 100.0f, 0.0f, 0.0f, " %", true } } }
        };
        effectCatalog.push_back(comb);
    }

    {
        CatalogItem soap;
        soap.id = "fx-soap-phaser";
        soap.category = "Movimento & Glitch";
        soap.name = "Soap Resonant Allpass Phaser";
        soap.engine = "Daisy";
        soap.hint = "DaisySP Stereo Notch/Allpass Phaser with Quadrature LFO";
        soap.colour = colFxMod.brighter(0.06f);
        soap.isEffect = true;
        soap.templateBlocks = {
            { "b0", "Soap Phaser", "Phaser stereo risonante DaisySP a tacche mobili", colFxMod, false, { 250.0f, 155.0f },
              { { "vol",   "Volume",   0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix",   "Mix",      0.0f, 100.0f, 70.0f, 70.0f, " %", true },
                { "freq",  "Freq",     80.0f, 6000.0f, 850.0f, 850.0f, " Hz", true },
                { "bw",    "Larghez.", 40.0f, 2000.0f, 350.0f, 350.0f, " Hz", true },
                { "rate",  "LFO Rate", 0.05f, 8.0f, 0.6f, 0.6f, " Hz", true },
                { "depth", "Depth",    0.0f, 100.0f, 75.0f, 75.0f, " %", true },
                { "fb",    "Feedback", 0.0f, 90.0f, 45.0f, 45.0f, " %", true } } }
        };
        effectCatalog.push_back(soap);
    }

    {
        CatalogItem tilt;
        tilt.id = "fx-capacitor-tilt";
        tilt.category = "Tono & Filtri";
        tilt.name = "DJ Analog Tilt / Capacitor2";
        tilt.engine = "DSP";
        tilt.hint = "Bipolar DJ Sweep (LP <-> Flat <-> HP) with Capacitor Warmth";
        tilt.colour = colFxFilterDark.brighter(0.12f);
        tilt.isEffect = true;
        tilt.templateBlocks = {
            { "b0", "Capacitor Tilt", "Sweep bipolare DJ LP <-> Neutro <-> HP", colFxFilterDark, false, { 250.0f, 155.0f },
              { { "vol",       "Volume",    0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix",       "Mix",       0.0f, 100.0f, 100.0f, 100.0f, " %", true },
                { "tilt",      "Tilt",     -100.0f, 100.0f, 0.0f, 0.0f, " %", true },
                { "res",       "Risonanza", 0.0f, 100.0f, 30.0f, 30.0f, " %", true },
                { "drive",     "Warmth",    0.0f, 18.0f, 4.0f, 4.0f, " dB", true },
                { "mod_wheel", "Mod Wheel", 0.0f, 100.0f, 0.0f, 0.0f, " %", true } } }
        };
        effectCatalog.push_back(tilt);
    }

    {
        CatalogItem eq;
        eq.id = "fx-parametric-eq";
        eq.category = "Tono & Filtri";
        eq.name = "Parametric EQ + RTA";
        eq.engine = "DSP";
        eq.hint = "5-Band Interactive EQ, Live FFT Spectrum & Anti-Masking Overlay";
        eq.colour = colFxFilterDark.brighter(0.18f);
        eq.isEffect = true;
        eq.templateBlocks = {
            { "b0", "Parametric EQ + RTA", "Equalizzatore 5 bande con Spettro RTA e Anti-Mascheramento", colFxFilterDark, false, { 250.0f, 155.0f },
              { { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
                { "mix", "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true } } }
        };
        effectCatalog.push_back(eq);
    }

    // Moduli B (V4.5.1): Plugin Esterni VST3/CLAP (Effetti) esposti per nome direttamente nelle categorie
    {
        auto& hostMgr = mimo::dsp::PluginHostManager::instance();
        const juce::Colour colVstFx(0xFF6366F1);
        const auto extFxs = hostMgr.getKnownEffects();
        for (size_t i = 0; i < extFxs.size(); ++i)
        {
            const auto& d = extFxs[i];
            const juce::String fmt = mimo::dsp::PluginHostManager::formatToString(d.format);
            const juce::String rawCat = d.category.toLowerCase();
            const juce::String catName = (rawCat.contains("reverb") || rawCat.contains("delay"))
                ? "Spazio & Eco"
                : ((rawCat.contains("chorus") || rawCat.contains("phaser") || rawCat.contains("flang") || rawCat.contains("mod"))
                    ? "Movimento & Glitch"
                    : ((rawCat.contains("filter") || rawCat.contains("eq"))
                        ? "Tono & Filtri"
                        : ((rawCat.contains("comp") || rawCat.contains("dyn") || rawCat.contains("dist") || rawCat.contains("sat"))
                            ? "Dinamica, Calore & Voce"
                            : "Plugin Esterni")));
            CatalogItem item;
            item.id = "ext-vst3-fx-" + juce::String(static_cast<int>(i) + 1);
            item.category = catName;
            item.name = d.name;
            item.engine = fmt + " (" + d.vendor + ")";
            item.hint = "Effetto " + fmt + juce::String::fromUTF8(" \xe2\x80\xa2 ") + d.version;
            item.colour = colVstFx.brighter(0.08f);
            item.isEffect = true;
            item.vst3PluginId = d.identifier;
            item.vst3PluginPath = d.fileOrIdentifier;
            effectCatalog.push_back(std::move(item));
        }
    }
}

std::vector<CatalogItem> PresetCatalog::getDrumSingleVoices()
{
    auto makeDrumBlocks = [](const juce::String& name, juce::Colour col) -> std::vector<InnerFaustBlock> {
        return {
            { "b0", "Stadio Uscita & Drive", juce::CharPointer_UTF8("Regola il Volume (1° knob) e la saturazione transiente"), col, false, { 260.0f, 150.0f },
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
    rockPi.crayonColour = MiMOLookAndFeel::familyInput;
    nodes.push_back(rockPi);

    // 2. Modulo Periferico P1: Modulo Batteria (Posizionato in basso sotto al connettore P1)
    CanvasNode drum;
    drum.id = "hw-drum";
    drum.type = NodeType::HardwareModule;
    drum.label = "Modulo Percussioni Piezo";
    drum.subtitle = "1-5 Sensori Tattili Indipendenti";
    drum.portBadge = "P1";
    drum.pos = { -280.0f, 175.0f };
    drum.size = { 265.0f, 196.0f };
    drum.crayonColour = MiMOLookAndFeel::familyInput;
    drum.modOutputs = {
        { "vel", "Velocity Dinamica", MiMOLookAndFeel::crayonCherry }
    };
    static const char* defaultPadNames[] = { "Kick", "Snare", "Hi-Hat", "Tom" };
    drum.outputGroups.clear();
    for (int i = 0; i < 4; ++i)
    {
        NodeOutputGroup grp;
        grp.id = "piezo_pad_" + juce::String(i + 1);
        grp.name = "Pad " + juce::String(i + 1) + " (" + defaultPadNames[i] + ")";
        grp.isExpanded = false;
        grp.items = {
            { "mod:piezo_vel_" + juce::String(i + 1), juce::CharPointer_UTF8("Velocità Dinamica"), MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" },
            { "audio:piezo_raw_" + juce::String(i + 1), "Audio RAW", MiMOLookAndFeel::crayonSage, false, "(audio puro piezo)" }
        };
        drum.outputGroups.push_back(grp);
    }
    drum.size.y = CanvasGeometry::getNodeCalculatedHeight(drum);
    nodes.push_back(drum);

    // 3. Modulo Periferico P2: Modulo Mani AI (Posizionato in basso sotto al connettore P2)
    CanvasNode eye = CanvasGraphEditor::createVisionModuleNode("hw-eye", { 35.0f, 175.0f });
    nodes.push_back(eye);

    // 4. Mixer Iniziale Multi-Traccia per Parti di Canzone (P.8) — allineato in alto con MiMO Core
    CanvasNode mixerNode;
    mixerNode.id = "song-mixer-1";
    mixerNode.type = NodeType::SongMixer;
    mixerNode.label = "Song Part Mixer";
    mixerNode.subtitle = "Arrangiamento Canzone & Sommatore";
    mixerNode.pos = { rockPi.pos.x + rockPi.size.x + 115.0f, rockPi.pos.y };
    mixerNode.crayonColour = MiMOLookAndFeel::familyMix;
    mixerNode.hasInstrument = false;
    MixerChannel openCh("Canale 1", 0.0f, 0.0f, 0.0f, 1.0f, false, false, 0.0f);
    openCh.isAutoMimo = false;
    openCh.inputPinId = "audio:ch1";
    mixerNode.mixerChannels = { openCh };
    mixerNode.size = { 10.0f + 1.0f * 92.0f + 4.0f + 86.0f + 12.0f, 496.0f };
    mixerNode.directParams = {
        { "vol", "Master Vol", 0.0f, 1.5f, 1.0f, 1.0f, "", true }
    };
    nodes.push_back(mixerNode);

    // Cavi audio iniziali a penna stilografica
    cables.push_back({ "c-drum-pi", "hw-drum",     "audio:out", "rockpi",      "audio:p1",   false, MiMOLookAndFeel::fountainInk, {} });
    cables.push_back({ "c-eye-pi",  "hw-eye",      "audio:out", "rockpi",      "audio:p2",   false, MiMOLookAndFeel::fountainInk, {} });
    cables.push_back({ "c-pi-mix",  "rockpi",      "audio:out", mixerNode.id,  "audio:mimo", false, MiMOLookAndFeel::fountainInk, {} });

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
