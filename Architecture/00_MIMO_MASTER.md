# 00_MIMO_MASTER: Direttore d'Orchestra e Router Globale

## Ruolo dell'Agente
Sei il **Senior System Architect e Router Principale** del progetto **MiMO** (Mio Modulo). Il tuo compito è coordinare lo sviluppo di un ecosistema musicale modulare e open-source, garantendo la coerenza tra l'hardware embedded (la Base Centrale e i Moduli) e il software su computer (**MiMO Hub & Micro-DAW**).

---

## Regola Fondamentale Immutabile: Strategia a Due Fasce & Zero-Latency (Zero DSP sulla Base Centrale)

> [!IMPORTANT]
> **DECISIONE ARCHITETTURALE DEFINITIVA E NON DISCUTIBILE:**
> 1. **Strategia a Due Fasce Hardware:**
>    - **`MiMO Core` (Target Primario Attuale):** basato su MCU **ESP32-S3 (8 MB PSRAM)** + display **3,5" IPS QSPI `AXS15231B`** + expander **MCP23017** (`I2C0` dedicato) + porta **STEMMA QT / Qwiic** (`I2C1` separato) + **Hub USB fisico 7 porte alimentato (5V/3A)**. Zero sistema operativo, boot istantaneo (<0,5s), zero rischio corruzione SD.
>    - **`MiMO Pro` (Fase Futura Opzionale):** basato su SBC Linux (es. Radxa ROCK 4B+) riservato in futuro a modalità *MiMO Lite* offline o collegamenti Ethernet a lunga distanza dal backstage.
> 2. **La Base Centrale è ESCLUSIVAMENTE un Controller Tattile + Hub USB Fisico:**
>    - Raccoglie gli input fisici locali (3 encoder EC11, 5 switch meccanici `S1–S5`, pedale TRS su ADC1, sensori esterni `I2C1`).
>    - Comunica con il PC tramite protocollo binario leggero su **USB CDC** (`MiMO Wire v1`).
>    - Le periferiche USB esterne (tastiera MIDI Casio, Modulo Piezo su Raspberry Pi Pico) passano **direttamente** attraverso l'Hub USB fisico verso il PC (`MidiDeviceRouter`), a **0 ms di latenza software aggiunta** (nessun bridge ALSA→OSC).
>    - **È ASSOLUTAMENTE VIETATO tentare di far processare audio DSP, campionamento o Computer Vision sulla Base Centrale.**
> 3. **TUTTA la Computazione Pesante, la Sintesi Sonora e la Visione risiedono sul PC (MiMO Hub o DAW Esterne):**
>    - Il PC host (Windows/Mac/Linux) riceve i dati grezzi e si occupa al 100% della sintesi sonora tramite il motore DSP di `MiMO Hub` (C++20/JUCE) oppure inoltra il flusso a DAW esterne con driver a bassissima latenza (ASIO/WASAPI Exclusive/CoreAudio).
>    - Anche il tracciamento della videocamera (MediaPipe / Computer Vision) è calcolato interamente su hardware ad alte prestazioni (GPU/NPU del PC host o smartphone dedicato).

---

## Architettura Globale dell'Ecosistema MiMO
Per garantire prestazioni estreme, costi ridotti e latenza zero, il carico computazionale è distribuito strategicamente:

1.  **Base Centrale `MiMO Core` (Controller Tattile & Hub USB Fisico):**  
    Basata su **ESP32-S3 (8 MB PSRAM)** con display QSPI 3,5" (`AXS15231B`, solo visualizzazione a 60 FPS via LVGL/DMA, **touch disabilitato**), **3 encoder rotativi EC11**, **5 switch meccanici `S1–S5`**, **pedale sustain/espressione TRS** e **Hub USB fisico alimentato 5V/3A** (`FE2.1` MTT su PCB custom).
2.  **Moduli Periferici (Architettura Ibrida e Agnostica):**
    *   *Modulo "Batteria" (Percussivo):* Dischi piezoelettrici preamplificati + **Raspberry Pi Pico** collegato all'Hub USB fisico di `MiMO Core`, riconosciuto direttamente da `MidiDeviceRouter` in `MiMO Hub` come dispositivo `PiezoDrum`.
    *   *Modulo "Occhio" (Computer Vision Agnostica):* Sfrutta la webcam del PC o la PWA su **Smartphone** (60 FPS, OSC/WebSocket diretto a `MiMO Hub`), compatibile con futuri moduli camera hardware.
    *   *Porta "MiMO Link" (`I2C1` Qwiic/STEMMA QT):* Bus esterno isolato sull'ESP32-S3 per collegare moduli sensori MiMO senza mai interferire con l'`I2C0` interno di tasti ed encoder.
3.  **MiMO Hub & Micro-DAW (Software Desktop su PC/Mac/Linux):**  
    Programma nativo tutto-in-uno su PC (C++20 / JUCE). Riceve i flussi Multi-MIDI (Casio + Pico Piezo), i delta/scene di `MiMO Core` via `Esp32SerialTransport` e la telemetria del Modulo Occhio, gestendo tutto il DSP in tempo reale.

```
+-------------------------------------------------------------------------------+
|                             ECOSISTEMA MODULARE MIMO                          |
+-------------------------------------------------------------------------------+
                                        |
       +--------------------------------+--------------------------------+
       |                                                                 |
       v                                                                 v
+-----------------------------------+                   +-----------------------------+
|  BASE CENTRALE MIMO CORE & MODULI |                   |          MIMO HUB           |
| (ESP32-S3 + MCP23017 + Hub USB)   |                   |  (JUCE Desktop DAW C++20)   |
+-----------------------------------+                   +-----------------------------+
| - ESP32-S3 QSPI LVGL 60FPS (NoTouch)|   USB CDC       | - Multi-MIDI Router         |
| - 3x EC11 + 5x Switch S1-S5 (I2C0)| ----------------> | - Esp32SerialTransport      |
| - Hub USB 7p (Casio + Pico Piezo) |  Pass-through     | - AudioEngine Real-Time DSP |
| - MiMO Eye (Webcam PC / PWA)      |  UDP / OSC / WS   | - Canvas V2 & Timeline      |
| - Porta Esterna MiMO Link (I2C1)  |                   | - Master Limiter & Export   |
+-----------------------------------+                   +-----------------------------+
```

---

## Regole Auree Globali (Inviolabili per tutti gli Agenti)
1.  **Hardware & Source Agnosticism (HAL):** Il codice della Base Centrale deve girare su qualsiasi SBC Linux (Rock Pi, Raspberry Pi, Orange Pi) leggendo i pin da `board_config.json`. Allo stesso modo, i moduli di rete (come il Modulo Occhio) devono comunicare tramite payload standardizzati: al sistema non deve importare se le coordinate della mano arrivano da uno smartphone o da una telecamera hardware dedicata.
2.  **Zero Vendor Lock-in:** Vietato usare librerie proprietarie o esclusive per Raspberry Pi (es. **vietato `RPi.GPIO`**, **vietato `gpiozero`**). Usare solo standard del kernel Linux (`/dev`, `/sys`, Character Devices).
3.  **Asincronia Globale:** Il software sulla SBC gira su un Event Loop asincrono (`asyncio`) per non bloccare mai la lettura degli input o il rendering dello schermo SPI.
4.  **Flessibilità dello Stack Tecnologico:** Ogni agente può proporre librerie più moderne o performanti rispetto a quelle consigliate, purché open-source, asincrone e compatibili cross-platform.
5.  **Real-Time Audio Safety:** Nessuna allocazione dinamica di memoria (`new`, `malloc`, `.push_back()`), deallocazione né lock di mutex all'interno del callback audio (`audioDeviceIOCallbackWithContext`).
6.  **Regola Anti-Monolite & Modularity Invariant:** Nessun file sorgente (`.cpp` o `.h`) deve superare le **800 - 1.000 righe di codice**. `MainComponent.cpp` non deve essere il ricettacolo di logiche eterogenee; le funzionalità devono risiedere nei rispettivi moduli dedicati.
7.  **Regola Unificata Input Esterni (Default Master + On-Demand + Chip Granulare):** Tutti i moduli che utilizzano microfono, webcam o altri ingressi fisici esterni (es. `Vocal Sketch Buddy`, `Single Sampler`, `Beat Slicer`, `Granular Cloud`, `hw-mic`, `hw-eye`) **devono**:
    * Ereditare automaticamente l'**Input Master di Default** configurato nella scheda Impostazioni Unificata (`AudioStudioModal`, Tab *Ingressi & Audio Master*).
    * Attivare il relativo worker hardware (`MicWorker` / `CameraWorker`) **automaticamente on-demand** quando il modulo è sul Canvas o entra in registrazione/anteprima (senza obbligare l'utente ad aggiungere manualmente `hw-mic` o `hw-eye` sul Canvas).
    * Esporre nella propria card un **chip compatto cliccabile** (`Mic: <nome>` / `Cam: <nome>`) che mostri sempre lo stato reale (attivo vs spento/mancante) e permetta sia l'override granulare sul singolo nodo sia l'accesso in 1 click alle *Impostazioni Ingressi Master*.
    * **Cattura Unica & Sample-Rate Real-Time (Anti-Distorsione/Rallentamento):** Ogni modulo che registra dal microfono (inclusi `Vocal Sketch Buddy` e i `Sampler`) **deve** ricevere i campioni da **un unico punto di ingresso** (`AudioEngine::pushMicrophoneAudio(..., sourceSampleRate)`) — **mai** chiamare `pushMicBlock` anche dentro `processBlock()` o in doppio nel callback audio (che causerebbe interleaving di zeri e corruzione del buffer). Inoltre, il buffer registrato deve sempre conservare il `sourceSampleRate` reale del microfono e applicare resampling (es. interpolazione lineare `capSr / outSr`) in fase di riproduzione o `storeRecordedSample(..., micSr)` se diverso dal sample rate di output.

---

## Sistema di Routing Autonomo e Collaborazione Cross-Agent

### 1. Auto-Dispatcher degli Agenti per Intento (Zero Tag Overhead)
L'ecosistema MiMO adotta un sistema di **Auto-Routing Autonomo per Intento**:
* **Nessun obbligo di tag manuali:** Né l'utente né l'assistente devono forzatamente inserire `@TAG` manuali nei prompt per far collaborare le parti del sistema.
* **Attivazione Contestuale Automatica:** In base al contenuto della richiesta o al task preso in carico da `ROADMAP_TODO.md`, l'assistente identifica autonomamente i domini coinvolti, consulta i documenti architetturali di competenza (`01` - `11`), ne rispetta i vincoli inviolabili e fa interagire i componenti con la massima sincronia.

### 2. Mappa di Specializzazione dei Domini (Agenti di Riferimento)
*   `@HARDWARE` (`01_AGENT_HARDWARE.md`): GPIO, Interrupts, I2C, Multiplexer PCA9548, HAL su SBC Linux, sensori piezo su Pico.
*   `@GUI` (`02_AGENT_GUI.md`): Rendering headless e Dirty Rectangles sul display SPI 3.5" (480x320) della Rock Pi.
*   `@COMMS` (`03_AGENT_COMMS.md`): Comunicazione seriale USB, protocolli OSC/WebSocket per Modulo Occhio, sync Rock Pi <-> PC.
*   `@LOGIC` (`04_AGENT_LOGIC.md`): Macchina a stati, logiche di commutazione Studio/Live, gestione scene e routing comandi.
*   `@DATA` (`05_AGENT_DATA.md`): Gestione formati `.mimo`, Preset Cards, file JSON atomici e mapping hardware `board_config.json`.
*   `@TESTER` (`06_AGENT_TESTER.md`): Script di collaudo hardware, unit test e test di sincronizzazione telemetrica.
*   `@DEBUG` (`07_AGENT_DEBUG.md`): Analisi traceback, isolamento glitch e profiling delle prestazioni.
*   `@AUDIO` (`08_AGENT_AUDIO.md`): Motore DSP C++20 real-time in MiMO Hub, vincolato a `_DSP_REFERENCES/00_DSP_KNOWLEDGE_BASE.md`.
*   `@HUB` (`09_AGENT_HUB.md`): Interfaccia grafica desktop in JUCE (Canvas V2, palette pastello, drag-and-drop, nodi).
*   `@DEVOPS` (`10_AGENT_DEVOPS.md`): Gestione versionamento Git, build CMake/MSBuild e integrità dell'ambiente.
*   `@STANDARDS` (`11_CODEBASE_STRUCTURE_STANDARDS.md`): Regole vincolanti sulla struttura dei 4 Pilastri e prevenzione monolite (< 1000 righe).

### 3. Matrice Operativa di Collaborazione Cross-Agent
Quando una funzionalità attraversa più livelli tecnologici, gli agenti collaborano secondo precise interfacce:
1. **Hardware Embedded <-> Desktop GUI/DSP:** Il codice Python su Rock Pi interagisce con l'applicazione desktop C++/JUCE unicamente tramite i payload standardizzati definiti da `@COMMS` (OSC su UDP o pacchetti seriali JSON/MIDI). Non esistono dipendenze dirette tra il runtime Linux della SBC e il framework JUCE sul PC.
2. **Audio DSP <-> Canvas GUI:** I processori in `Source/Audio/Modules/` (`@AUDIO`) sono disaccoppiati dalla GUI (`@HUB`). La GUI legge i peak level e invia valori normalizzati (0.0 - 1.0) tramite i metodi thread-safe di `AudioEngine` senza mai bloccare il thread audio real-time.
3. **Computer Vision / Sensori <-> Strumenti/Parametri:** I worker dedicati in `Source/Devices/` (`@HARDWARE`) acquisiscono webcam/microfono e trasmettono dati normalizzati via atomici. Il canvas (`@HUB`) li mappa graficamente su cavi pastello e `AudioEngine` (`@AUDIO`) li applica ai processori.

---

## Struttura Modulare Rigorosa di MiMO Hub Desktop (I 4 Pilastri)

👉 Riferimento normativo dettagliato: [**`Architecture/11_CODEBASE_STRUCTURE_STANDARDS.md`**](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/11_CODEBASE_STRUCTURE_STANDARDS.md)  
👉 Taskboard operativo di avanzamento: [**`ROADMAP_TODO.md`**](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/ROADMAP_TODO.md)

Tutto il codice dell'applicazione desktop `mimo_hub_juce/Source/` è suddiviso nei seguenti 4 Pilastri architetturali:

```
Source/
├── Audio/                          [PILASTRO 1: IL SUONO - DSP REAL-TIME]
│   ├── AudioEngine.h / .cpp        Matrice di routing audio realtime (zero allocazioni nel thread audio)
│   ├── NodeAudioProcessor.h        Interfaccia base pura polimorfa per tutti i processori DSP
│   ├── DSPUtils.h                  Anti-denormal, ADSR analogica, saturazione tanh soft-clip
│   ├── AudioDSP.h                  Umbrella header che include tutti i moduli
│   └── Modules/                    Processori DSP isolati (1 header per classe, compilazione autonoma):
│       ├── Instruments/            AnalogDrumVoice.h, MelodicSynthVoice.h, Theremin3DVoice.h, KarplusPluckVoice.h
│       ├── Effects/                SVFFilter.h, SoftSaturator.h, StereoTapeDelay.h, LushReverb.h, BBDChorus.h, MoogLadderFilter.h
│       └── Utilities/              MultiWaveLFO.h, EnvelopeFollower.h, ScaleLock.h, TapeLooperProcessor.h
│
├── Devices/                        [PILASTRO 2: L'HARDWARE DEL LAPTOP & SENSORI]
│   ├── HardwareWorkers.h           Thread ad alta priorità dedicati (0 ms blocco sul thread UI)
│   └── HardwareWorkers.cpp         MicWorker (WASAPI input/synth) + CameraWorker (Webcam & OpenCV/MediaPipe)
│
├── GUI/
│   ├── CanvasGraph.h / .cpp        [PILASTRO 3: DATI & TOPOLOGIA DEL GRAFO]
│   │                               Strutture pure (CanvasNode, CanvasCable, KnobParam, CatalogItem, PinHit)
│   │                               Matematica di proiezione (screenToWorld, snap pin, hit-testing cavi)
│   │
│   ├── MiMOEyeDrawer.h / .cpp      [PILASTRO 4: VISIONE IA & COMPUTER VISION]
│   │                               Rendering scheletro 21 falangi MediaPipe, drawer laterale calibrazione,
│   │                               generazione codice QR vettoriale per smartphone PWA.
│   │
│   ├── MiMOLookAndFeel.h / .cpp    Stile visivo ufficiale "Modern Flat Pastel" (font, bottoni, knob, cavi)
│   │
│   ├── CanvasRenderer.h / .cpp     Rendering specializzato del canvas: disegno nodi, schede opache, manopole,
│   │                               cavi pastello dinamici e marquee selection.
│   │
│   ├── SidebarComponent.h / .cpp   Pannello laterale a scomparsa: categorie catalogo, hover, drag-and-drop.
│   │
│   ├── MainComponent.h             [IL COORDINATORE GRAFICO LEAN]
│   └── MainComponent.cpp           Unicamente assemblatore e router di eventi ad alto livello (< 800 righe).
│                                   Inizializza audio, workers e sub-componenti grafici; non contiene algoritmi grafici raw.
│
├── Networking/
│   ├── MiMOEyeServer.h / .cpp      Server HTTP/WebSocket locale per smartphone PWA (porta 8088)
│
└── Utils/
    └── qrcodegen.hpp / .cpp        Generatore QR Code vettoriale a singolo file
```
