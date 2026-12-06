# 12_MIMO_V4_MASTER_VISION: Costituzione Architetturale & UX di MiMO Hub (V4)

> **Stato del Documento:** Specifica Ufficiale di Riferimento ("Costituzione" MiMO V4)  
> **Principio Guida:** Unire la potenza real-time nativa (`C++20 / JUCE`), la progettazione visuale guidata (`🛠 DESIGN`), la semplicità per il principiante e la profondità per il musicista professionista.  
> **Riferimenti Collegati:** [00_MIMO_MASTER.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/00_MIMO_MASTER.md) · [11_CODEBASE_STRUCTURE_STANDARDS.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/11_CODEBASE_STRUCTURE_STANDARDS.md)

---

## 1. Principio di Migrazione Sicura ("Zero-Rotture / Strangler Fig")

Qualsiasi evoluzione verso l'architettura V4 **non deve mai demolire** la GUI o il motore audio già funzionanti in `MiMO Hub.exe`.

* **Divieto di Big Bang Refactor:** nessuna riscrittura totale simultanea che renda l'applicazione incompilabile o inutilizzabile tra una sessione e l'altra.
* **Migrazione Incrementale:**
  1. Si costruiscono prima le fondamenta neutre (`theme.json`, `Library Manager`, lettore `.mimomod`) affiancandole al codice esistente.
  2. I nuovi moduli (Sampler, Visual, Plugin Community/AI) nascono direttamente sul nuovo schema data-driven.
  3. I moduli legacy cablati a mano in `CanvasNodeRenderer.cpp` e `AudioEngine.h` vengono migrati uno alla volta sul nuovo sistema solo dopo verifica e compilazione `Release` con esito 0.
  4. A ogni singola fase, `MiMO Hub.exe` deve aprirsi, suonare ed essere testabile dal vivo.

---

## 2. Architettura Globale a 3 Binari + Console Hardware `MiMO Core` (ESP32-S3)

Per garantire zero latenza audio anche in presenza di webcam AI, shader video o interfacce complesse, il sistema gira su **3 binari di esecuzione disaccoppiati**, coordinati con la Base Centrale hardware **`MiMO Core`** (e predisposto per la futura fascia `MiMO Pro`):

```mermaid
flowchart TB
    subgraph HW ["🎛️ BASE CENTRALE MIMO CORE (ESP32-S3 + MCP23017 + Hub USB)"]
        Core["Console Live Pulita (Zero Touch)<br/>Display QSPI 3.5&quot; LVGL 60FPS • 3 Encoder EC11 • 5 Switch S1-S5 • Pedale TRS"]
        HubUSB["Hub USB Fisico Alimentato 5V/3A (FE2.1 MTT)<br/>Pass-through diretto Casio MIDI + Pico Piezo"]
    end

    subgraph PC ["💻 PC HOST NASCOSTO / LONTANO DAL PALCO (MiMO Hub C++20 / JUCE)"]
        direction LR
        B1["🔊 BINARIO 1: AUDIO REAL-TIME (48 kHz)<br/>Priorità massima • Zero allocazioni / zero lock<br/>C++ Core • DaisySP • SF2 • Sampler • VST3/CLAP • Cmajor JIT"]
        B2["🎨 BINARIO 2: GUI, STUDIO & DESIGN (60 FPS)<br/>Canvas a Nodi • Multi-MIDI Router • HardwareConsoleController<br/>Tab DESIGN • Library Manager • Lua Logica / Sequencer"]
        B3["🎬 BINARIO 3: VISUAL & LUCI (GPU 60 FPS + Rete)<br/>Webcam FX • Shader ISF/GLSL • Stage Projector Out<br/>Controllo Luci WLED / Art-Net DMX"]
    end

    Core <-->|"USB CDC Binario (MiMO Wire v1)<br/>(3 Encoder / 5 Switch / Diff LVGL)"| B2
    HubUSB -->|"USB MIDI Diretto (0 ms bridge)<br/>Casio + Pico Piezo"| B2
    Core -.->|"Modalità DAW Esterna"| DAW["🎹 Ableton / Logic / Bitwig / Reaper"]
    B2 <-->|"Code lock-free & std::atomic"| B1
    B1 -.->|"Solo telemetria atomica<br/>(Peak, Beat, Pitch, Gate)"| B3
    B2 -->|"Preset, routing & scene visual"| B3
```

### Ruolo della Console Hardware ai Live
* **Regola di Palco:** sul palco o sulla scrivania restano **solo la Base Centrale `MiMO Core` e i moduli fisici** (puliti, leggibili al "Test dei 3 metri", zero distrazioni, zero touch); il PC portatile resta sotto il tavolo a 2–3 metri e gestisce tutta la potenza di calcolo (MediaPipe, audio multi-traccia, VST3, proiezioni).
* **Ponte Unico a 4–8 Macro:** qualsiasi modulo — nativo, Sampler, Lua, Cmajor o VST3 esterno — dichiara fino a 8 controlli principali (*Macro* tramite chiave `console_macros`, retrocompatibile con `rockpi_macros`). Il display QSPI della Base Centrale mostra i parametri in tempo reale con i colori famiglia V4, controllabili fisicamente con i 3 encoder EC11.
* **Fascia Futura `MiMO Pro` (Offline / Backstage):** in una fase successiva sarà possibile affiancare una variante basata su SBC Linux (Rock Pi 4 Plus) per eseguire in standalone i moduli leggeri C++/DaisySP/SF2/Sampler/Lua senza PC.

---

## 3. Sistema Colore Funzionale Ufficiale (Legenda & 4 Regole Ferree)

I colori non sono decorazione arbitraria: comunicano **il ruolo del modulo nel flusso del segnale** e **lo stato operativo** in meno di 2 secondi, nel rispetto del contrasto WCAG 2.2 AA (`>= 4.5:1` testo, `>= 3:1` controlli/pin).

### Le 6 Famiglie Ortogonali

| Famiglia | Colore Base (Light / Dark) | Forma Pin Inviolabile | Ruolo nel Flusso | Esempi di Moduli |
| :--- | :--- | :---: | :--- | :--- |
| **1. Input & Sensori** | 🔵 **Ciano / Blu Elettrico**<br/>`#0EA5E9` / `#38BDF8` | `▲` **Triangolo** *(CV / Modulazione)* | **Il mondo fisico che entra** | Webcam/Occhio 3D, Piezo Drum, Microfono, Tastiera MIDI, Controller MIDI |
| **2. Strumenti** | 🔴 **Corallo / Rosso Caldo**<br/>`#E05A47` / `#F27464` | `⬟` **Pentagono** *(Note)* / `●` **Cerchio** *(Audio Out)* | **Chi genera il suono** | Synth VA/Karplus, Sound Bank SF2, VST3/CLAP Strumenti, **Sotto-sezione Sampler & Audio** |
| **3. Effetti Audio** | 🟣 **Viola / Indaco**<br/>`#8B5CF6` / `#A78BFA` | `●` **Cerchio** *(Audio In/Out)* | **Chi trasforma il suono** | Filtri ZDF/Ladder/MS20, Delay, Riverberi, IR Convolver, VST3/CLAP Effetti |
| **4. Tempo & Buddy** | 🟡 **Ocra / Ambra**<br/>`#D99B26` / `#F4B942` | `■` **Quadrato** *(Sync)* / `◆` **Rombo** *(Trigger)* | **Chi dirige ritmo, tempo e armonia** | Master BPM, Master Steps, Sequencer, Grids, Marbles, Stochas, Parsimonious, MIDI Player |
| **5. Mix & Uscita** | 🟢 **Verde Salvia / Smeraldo**<br/>`#2E9E6B` / `#4ADE80` | `●` **Cerchio** *(Audio Master)* | **Dove si unisce ed esce il suono** | Song Part Mixer, Sub-Master, Tape Looper, Master Out |
| **6. Visual & Luci** | 🩷 **Magenta / Rosa Neon**<br/>`#EC4899` / `#F472B6` | `⬡` **Esagono** *(Video / DMX / LED)* | **Ciò che illumina e si proietta** | Camera/Video In, Shader ISF/GLSL, Visual Folder Deck, Stage Projector Out, WLED, Art-Net DMX |

### Le 4 Regole Ferree del Colore
1. **Card Neutra, Colore come Segnale:** il corpo della card resta neutro (`paperCard` carta calda in Light, antracite studio in Dark). Il colore di famiglia compare solo su header/accento superiore, pin, cavi e arco attivo delle manopole, evitando l'effetto "arcobaleno caotico".
2. **Tinta = Famiglia · Saturazione/Luminosità = Stato:**
   * *Saturazione piena:* modulo attivo, selezionato o segnale che pulsa dal vivo.
   * *Tinta attenuata (15–20% opacità):* sfondi dei Gruppi (`Ctrl+G`) e sottocartelle della libreria.
   * *Desaturato / Grigio attenuato:* modulo in **Mute / Bypass** (`M`) o hardware scollegato.
3. **Colori Riservati agli Allarmi (mai decorativi):** Rosso Segnaletico (`#DC2626`) + icona `!` solo per clipping, errori script, plugin/sample mancanti; contorno ad alto contrasto solo per selezione e focus tastiera (`:focus-visible`).
4. **Doppia Codifica Inviolabile (Colore + Forma):** il cavo eredita tinta e semantica del pin sorgente (Ciano = modulazione sensori, Ambra = tempo/trigger, Corallo/Viola/Verde = audio, Magenta = video/luci), mentre la **forma geometrica del pin (`▲ ● ◆ ■ ⬟ ⬡`)** resta obbligatoria per accessibilità daltonica e temi custom.

---

## 4. Formato Universale `.mimomod` & `.mimopack` (Passaporto Unico Data-Driven)

Ogni modulo — nativo, Sampler, Lua, Cmajor, Visual o Bridge VST3 — parla la stessa lingua attraverso un **Passaporto Unico** che alimenta contemporaneamente Canvas `STUDIO`, Tab `🛠 DESIGN`, Community, Display Rock Pi 3.5" e generazione assistita da AI.

### Struttura del Pacchetto `.mimomod` (Cartella o Archivio ZIP)
```text
mio-modulo.mimomod/
├── manifest.json       # Identità, famiglia, motore, porte I/O, parametri (Base/Esperto), Macro Rock Pi
├── layout.json         # Disposizione su griglia 8px dei mattoncini UI + spiegazioni didattiche
├── engine.*            # Opzionale: script.lua | dsp.cmajor | shader.fs | config vst3/sf2
└── assets/             # Opzionale (Fase B): icone .svg, texture 9-slice, thumbnail
```

Il formato distributivo **`*.mimopack`** incapsula uno o più `.mimomod`, eventuali sample/IR/MIDI referenziati (in modo *self-contained*), preset, scene/Polaroid o `theme.json` per la condivisione 1-click in Community.

### Esempio Compatto di `manifest.json`
```json
{
  "schema_version": "4.0",
  "id": "mod.fx.warm-echo",
  "name": "Eco a Nastro Caldo",
  "family": "effect",
  "engine": "cmajor_dsp",
  "entry": "engine.cmajor",
  "summary": "Delay stereo vintage con oscillazione morbida e taglio acuti",
  "ports": {
    "inputs": [
      { "id": "audio:in", "kind": "audio" },
      { "id": "sync:bpm", "kind": "sync" }
    ],
    "outputs": [
      { "id": "audio:out", "kind": "audio" }
    ]
  },
  "parameters": [
    {
      "key": "time", "label": "Tempo", "tier": "basic", "control": "knob",
      "min": 20, "max": 2000, "default": 360, "unit": "ms", "curve": "exp",
      "modulatable": true, "description": "Ritardo tra le ripetizioni dell'eco."
    },
    {
      "key": "feedback", "label": "Ripetizioni", "tier": "basic", "control": "knob",
      "min": 0, "max": 95, "default": 42, "unit": "%", "curve": "linear",
      "modulatable": true, "description": "Quante volte il suono rimbalza prima di svanire."
    },
    {
      "key": "mix", "label": "Mix", "tier": "basic", "control": "slider",
      "min": 0, "max": 100, "default": 35, "unit": "%", "curve": "linear",
      "modulatable": true, "description": "Bilanciamento tra suono originale ed eco."
    },
    {
      "key": "wow", "label": "Instabilità Nastro", "tier": "expert", "control": "knob",
      "min": 0, "max": 100, "default": 15, "unit": "%", "curve": "linear",
      "modulatable": true, "description": "Piccole variazioni analogiche di intonazione."
    }
  ],
  "console_macros": ["time", "feedback", "mix", "wow"]
}
```

### I 5 Motori Supportati sotto lo Stesso Guscio
1. `native_cpp`: DSP core ad altissime prestazioni (`DaisySP`, `SVFFilter`, `SoundFont`, `Sampler`, `Convolver`).
2. `vst3_clap_bridge`: plugin esterni professionali di terze parti.
3. `lua_script`: logica MIDI, sequencer, Buddy generativi, automazioni luci (sandbox `Lua 5.4` senza `os`/`io`).
4. `cmajor_dsp`: linguaggio audio open-source compilato JIT in memoria a velocità C++ nativa — ideale per consentire a utenti e AI di creare nuovi synth/effetti da un semplice file di testo senza compilatori esterni né rischi di crash.
5. `isf_glsl_shader`: effetti video e grafiche reattive GPU in formato standard aperto *Interactive Shader Format* (ISF / GLSL).

### Flusso Plugin Esterni (VST3 / CLAP): "Guscio MiMO + Finestra Nativa + Tocca e Collega"
* **Niente scatole tecniche *"VST3 Bridge"*:** i plugin scansionati sul PC appaiono **direttamente per nome** nelle categorie della libreria (`🔴 Strumenti` / `🟣 Effetti`) con badge discreto `VST3`/`CLAP`.
* **Sul Canvas:** il drop crea un **Guscio MiMO** pulito con stile coerente, bypass, VU-meter e **4–8 Macro** con i relativi pin `▲` collegabili a webcam/piezo/LFO.
* **Finestra Originale a 1 Click:** cliccando `Apri Controlli` (o doppio click sul titolo) si apre la **GUI originale del plugin**, identica a come il musicista la usa su Ableton/Logic (zero comandi da rimparare).
* **Auto-Mapping "Tocca e Collega":** premendo `+ Collega parametro` sulla card e muovendo qualsiasi manopola nella finestra originale, il parametro compare istantaneamente come Macro sulla card MiMO (e sulla Rock Pi).

---

## 5. Le 4 Tab & Specifica della 4ª Tab `🛠 DESIGN`

L'interfaccia desktop è organizzata in **4 Tab principali**:
1. **`STUDIO`** — Costruzione delle patch, collegamento cavi, sperimentazione.
2. **`LIVE`** — Console performance ad alto contrasto, cambio Scene rapido (`1–5`), target `>= 44×44px`, zero dialog intrusivi.
3. **`COMMUNITY`** — Negozio aperto e ricerca su librerie locali e database gratuiti online.
4. **`🛠 DESIGN`** — Banco di progettazione visuale per il creatore (visibile in sviluppo; per gli utenti finali nascosta di default e attivabile da *Impostazioni → Modalità Creatore*).

### Anatomia a 3 Colonne della Tab `🛠 DESIGN`
* **Colonna Sinistra (Libreria & Mattoncini):**
  * Apertura di **qualsiasi modulo esistente** per ispezionarne layout e spiegazione di ogni controllo.
  * Creazione **Nuovo Modulo** da template di famiglia.
  * Tavolozza dei **Mattoncini Standard**: `Manopola`, `Slider`, `Toggle/Switch`, `Selettore Tendina`, `Schermo LCD numerico`, `Waveform/Onda`, `Pad Batteria`, `VU-Meter`, `Contenitore Gruppo`.
* **Colonna Centrale (Banco a Griglia Vincolata):**
  * **Guard-Rail anti-bruttezza:** griglia rigida (`step 8px`), larghezze/altezze a moduli (`1U–4U`), spaziature minime garantite (`>= 8px`, target `>= 32px` desktop / `>= 44px` live), intestazione fissa obbligatoria (LED Bypass + Titolo + Badge Famiglia).
  * **Switch Anteprima Multi-Vista:** *Vista Studio (Base)* · *Vista Espansa (Base + Esperto)* · *Anteprima Display Rock Pi 3.5" (480×320)*.
  * **Tasto `▶ Prova Suono Live`:** testa manopole e audio del modulo in tempo reale mentre lo si progetta.
* **Colonna Destra (Inspector, Spiegazioni & Ponte AI/File):**
  * Proprietà del controllo selezionato (Chiave, Etichetta, Unità, Min/Max, Curva, `Base/Esperto`, Slot Macro Rock Pi).
  * Campo **`Spiegazione Funzionale`** (cosa fa per l'utente finale e istruzione per l'AI).
  * **Automazioni Intelligenti:** aggiungere una manopola genera automaticamente pin `▲ mod:<key>`, doppio-click reset e voce `manifest.json`; cambiare famiglia aggiorna colore, porte I/O standard e mix Dry/Wet; marcare come ritmico aggancia `■ sync:bpm`.
  * **Azioni Dirette:**
    * `💾 Salva nei File del Progetto`: aggiorna direttamente `layout.json` e `manifest.json` (riflesso subito in `STUDIO`).
    * `🤖 Copia Specifica per AI`: copia negli appunti un prompt strutturato (*layout disegnato + spiegazioni utente + regole MiMO `Lua/Cmajor/ISF`*) da incollare in Antigravity o in qualsiasi altra AI per generare o estendere il motore.

---

## 6. Suite Sampling, Moduli Paralleli & "Recinto sulla Rotella" (Scope Lock)

Tutti i moduli di sampling appartengono alla famiglia **🔴 Strumenti** (sottocartella dedicata **`🎙️ Sampler & Audio`**) per preservare l'ortogonalità dei 6 colori sul canvas.

### I 5 Moduli Sample Audio
1. **`Single Sampler` ("Trascina & Suona"):** si crea automaticamente trascinando un file `.wav/.mp3/.flac/.ogg` sul canvas vuoto. Commutabile tra `Colpo` (One-Shot) e `Melodia` (Pitched polifonico), con maniglie `Start`/`End` su waveform, `Intonazione`, `Decay`, `Reverse`, `Loop` e tasto rapido **`● REC`** integrato (campiona subito da microfono o ingresso audio).
2. **`Folder Sampler` (Cartelle & Sottocartelle):** punta a una cartella gerarchica (es. `Samples/Batterie/Kick/`). Offre menu a tendina categoria + **rotella `Sample` modulabile (`▲`)** con pre-caricamento RAM in background (cambio istantaneo lock-free a zero scricchiolii).
3. **`Beat Slicer`:** taglia automaticamente i transienti di un loop in 4–16 fette sincronizzate al BPM (`■`), mappabili a piezo/webcam/sequencer (con `● REC` rapido).
4. **`Granular Cloud`:** trasforma qualsiasi breve audio in nuvole sonore/ambient pilotabili da `Posizione`, `Densità`, `Dimensione Grano` e `Freeze` — accoppiamento nativo con le coordinate 3D della mano davanti alla webcam (con `● REC` rapido).
5. **`Sample Pad Rack`:** rack compatto a 4–8 pad drag-and-drop con pitch, volume e pin trigger (`◆`) dedicati per ciascun pad (pensato per i 5 sensori Piezo).

### I 4 Moduli Paralleli (Stessa Ergonomia "Cartella + Tendina + Rotella")
* **`MIDI Groove & Chord Player` (`🟡 Tempo & Buddy`):** sfoglia cartelle di pattern `.mid` (accordi, ritmi, bassline) e cambia frase musicale con la rotella in sync BPM (`■`).
* **`Space / IR Convolver` (`🟣 Effetti`):** riverbero a convoluzione (`juce::dsp::Convolution`) su cartelle di *Impulse Response* reali (chiese, stanze, molle, casse vintage).
* **`Wavetable Morph Synth` (`🔴 Strumenti`):** synth polifonico che carica cartelle di wavetable `.wav` con manopola `Morph` modulabile da webcam.
* **`Visual & Clip Folder Deck` (`🩷 Visual & Luci`):** deck per cartelle di video `.mp4`, GIF, immagini e shader `.fs` commutabili da rotella o trigger di batteria.

### Regola Universale "Recinto sulla Rotella" (*Scope Lock*)
Su tutti i moduli basati su libreria (`Folder Sampler`, `Sound Bank`, `MIDI Player`, `IR Convolver`, `Visual Deck`), l'utente può bloccare la rotella su:
* una specifica **Cartella / Sottocartella**,
* un **Tag** (es. `#KickCaldo`, `#Ambient`), oppure
* una **Playlist Preferiti `⭐`** (es. suoni di un brano specifico).

L'escursione `0% → 100%` della rotella (via mouse, mano davanti alla webcam o encoder Rock Pi) si ri-mappa **esclusivamente sugli elementi dentro quel recinto**, evitando cambi timbrici fuori controllo durante i live.

---

## 7. Gestore Cartelle Globale (`Library Manager`) & Community Zero-Server

### Gestore Cartelle Globale
* **Onboarding Guidato al Primo Avvio:** rileva le cartelle di sistema standard (es. `Common Files\VST3`) e crea una gerarchia ordinata in `Documenti\MiMO\` (`Samples/`, `SoundFonts/`, `MIDI/`, `ImpulseResponses/`, `Visuals/`, `Community/`, `Themes/`), permettendo all'utente di confermare in 1 click o aggiungere percorsi custom.
* **Pannello `Impostazioni → 📁 Librerie & Cartelle`:** aggiunta/rimozione di **più cartelle per tipologia** (incluse unità esterne/USB) e riscansione indicizzata.
* **Auto-Smistamento Download:** ogni elemento scaricato dalla Community legge i propri Tag/Categoria e viene salvato automaticamente nella sottocartella corretta (es. `Samples/Drums/Snare/`), risultando subito visibile nel menu a tendina del modulo corrispondente.
* **Resilienza dei File:** stato esplicito `File Mancante → [Ricollega]` se un file locale viene spostato; impacchettamento automatico dei sample usati quando si esporta una patch `.mimopack`.

### Community a Costo Server Zero (7 Categorie + 4 Fonti Gratuite Legali)
La Tab `COMMUNITY` adotta **7 categorie simmetriche**:
1. 🔴 **Strumenti** · 2. 🟣 **Effetti** · 3. 🟡 **Tempo & Buddy** · 4. 🎙️ **Sample & Kit** · 5. 🩷 **Visual & Luci** · 6. 📸 **Patch & Scene** · 7. 🎨 **Temi & Skin**.

**4 Fonti/API aperte collegabili senza costi di server proprietario:**
1. **Freesound.org API (CC0):** ricerca live con tag, BPM, tonalità, pre-ascolto immediato e download filtrato esclusivamente su licenze commercial-safe (`CC0`).
2. **Registro Open su GitHub (`index.json` + Releases):** catalogo decentralizzato (modello *ReaPack / Obsidian*) per `.mimomod`, `.mimopack`, script Lua/Cmajor, Patch e Temi.
3. **Libreria ISF (Interactive Shader Format — MIT):** shader video standard aperti che dichiarano già i propri parametri JSON, importabili con manopole pronte.
4. **OpenAIR / EchoThief (IR) & Directory Curata Open-Source (VST3/CLAP/SF2):** raccolta guidata di strumenti/effetti gratuiti e legali (es. *Surge XT*, *Vital*, *Dexed*, *Dragonfly Reverb*, SoundFont CC0).

> **Nota Tecnica VCV Rack:** i binari compilati della *VCV Rack Library* dipendono dall'ABI interna di VCV Rack (e includono molti moduli proprietari/GPL) e non possono essere eseguiti direttamente in MiMO; se ne adotta il modello di distribuzione aperta per i formati nativi MiMO (`.mimomod` / `Cmajor` / `Lua` / `ISF`).

**Degradazione Elegante sulle Patch Condivise:** se una Patch della Community usa un plugin commerciale non presente sul PC dell'utente, MiMO segnala il nome mancante e propone una sostituzione automatica con un modulo equivalente nativo/open-source senza mai fallire silenziosamente.

---

## 8. Theme Engine a 2 Fasi (Personalizzazione senza Contraddizioni)

Per conciliare la personalizzazione identitaria degli utenti (*"spirito del primo Internet"*) con la leggibilità professionale e la velocità di sviluppo:

* **FASE A — Subito (Token Semantici in `theme.json`):**
  * Estrazione di tutti i colori, raggi, spessori e font da `MiMOLookAndFeel` in un file `theme.json` (mantenendo come preset di default l'aspetto attuale arricchito dai 6 colori funzionali).
  * **Guard-Rail anti-contraddizione:** ogni tema deve mantenere **6 tinte distinguibili** per le 6 famiglie (vietato collassarle in un colore unico), il testo ricalcola automaticamente il contrasto `>= 4.5:1` sullo sfondo scelto e le forme dei pin restano invariabili.
* **FASE B — Dopo i Test Tecnici (Asset Pack Disegnati a Mano):**
  * Estensione dello stesso `theme.json` con cartella `assets/` per manopole, icone e simboli **SVG vettoriali** (nitidi a qualsiasi zoom), cornici/texture **9-Slice** in cache grafica (ridimensionamento senza stiramenti né cali sotto i 60 FPS) e sticker personalizzati sul canvas.

---

## 9. Roadmap Operativa Incrementale (Fasi V4.1 → V4.6)

| Fase | Obiettivo Principale | Deliverable & Verifica Concreta (Zero Rotture) |
| :--- | :--- | :--- |
| **V4.1** | **Theme Engine Fase A + Colori Funzionali + `Library Manager`** | Lettura palette da `theme.json` (6 Famiglie Colore + Light/Dark); schermata *Impostazioni → Librerie & Cartelle*; legenda colore accessibile. |
| **V4.2** | **Schema `.mimomod` + Kit Mattoncini UI (Auto-Renderer)** | Parser `manifest.json` / `layout.json` e renderer unificato affiancato ai nodi esistenti; inizio snellimento modulare di `AudioEngine.h` e `CanvasNodeRenderer.cpp` (< 1000 righe). |
| **V4.3** | **4ª Tab `🛠 DESIGN`** | Editor a 3 colonne su griglia `8px`, automazioni pin/famiglia, switch anteprima (Studio / Espansa / Rock Pi 3.5"), `💾 Salva su file` e `🤖 Copia Specifica per AI`. |
| **V4.4** | **Suite Sampling & Moduli Paralleli + Scope Lock** | `Single Sampler` (drop diretto su canvas + `● REC`), `Folder Sampler` (tendina + rotella lock-free), `Sample Pad Rack`, `Beat Slicer`, `Granular Cloud`, `MIDI Player`, `IR Convolver` + Recinto sulla Rotella. |
| **V4.5** | **Plugin Esterni Fluidi + Community 7 Categorie + `Cmajor` JIT** | VST3/CLAP diretti in libreria → Guscio MiMO → Finestra Nativa → *Tocca e Collega*; integrazione Freesound CC0 API, Registro GitHub, Auto-smistamento download e prototipo `Cmajor` JIT. |
| **V4.6** | **🩷 Binario 3 Visual/Luci + Ponte Rock Pi + Theme Fase B** | `Stage Projector Out`, `Visual Folder Deck` + Shader ISF/GLSL, uscite `WLED` / `Art-Net DMX`; sync 4–8 Macro su Rock Pi 3.5"; supporto Asset Pack SVG/9-slice disegnati a mano. |
