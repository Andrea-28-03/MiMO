# 12_NODI_PIN_E_CONNESSIONI: Specifica Completa di Nodi, Pin e Regole di Collegamento (MiMO Hub)

> **Scopo del documento:** Definire in modo univoco **tutti i componenti**, **tutti i loro pin (nodi di connessione)**, **forma**, **colore**, **segnale trasportato** e **matrice di compatibilità**, così che:
> 1. Durante il trascinamento di un cavo **si accendano SOLO i pin realmente compatibili** (nessuna attenuazione visiva dei pin non compatibili: semplicemente restano normali senza alone).
> 2. **La stessa identica funzione di compatibilità** governi evidenziazione visiva, snap magnetico, rilascio del cavo e auto-collegamenti.
> 3. **Ogni singolo pin esposto abbia un comportamento reale al 100%** nel motore DSP/Audio (`AudioEngine.h`).

---

## 1. Tassonomia Ufficiale dei Segnali (Tipi, Forme e Colori)

In MiMO Hub esistono **6 famiglie di segnali**, ciascuna identificata da **prefisso ID**, **forma geometrica**, **colore semantico** e **regola di connessione rigida**.

| # | Famiglia Segnale | Prefisso Pin ID | Forma (`PinShapeType`) | Colore Canonico | Cosa Trasferisce | Si collega SOLO a... |
|---|---|---|---|---|---|---|
| **1** | **Audio Stereo** | `audio:*` | `AudioCircle` (**Cerchio**) | `fountainInk` (`#22252C`) | Buffer audio stereo L/R a 48 kHz *(con badge visivo numerato `1..5` sui piezo raw)* | Ingressi `audio:*` (`audio:in`, `audio:p1..p5`, `audio:mimo`, `audio:ch*`) |
| **2** | **Note MIDI** | `midi:out` → `midi:in` | `MidiPentagon` (**Pentagono** — *nuova forma dedicata!*) | `crayonLilac` (**Lilla**) | Eventi Note On / Note Off, numero nota (0–127), velocity, accordi polifonici | **Solo** `midi:in` (su Strumenti, Arpeggiatore) |
| **3** | **Trigger / Impulso** | `trigger:*` | `TriggerDiamond` (**Rombo**) | `0xFFFF7A18` (**Arancio Fiamma**) | Impulso istantaneo ritmico (colpo pad, pinch dita, tick di clock, step advance / reset) | **Solo** ingressi `trigger:*` (`trigger:in`, `trigger:kick/snare/clap/hat/tom`) |
| **4** | **Controllo Continuo / CV** | `mod:*`, `cv:*`, `param:*` | `ModulationTri` (**Triangolo**) | Pastello per uscita (`cyan`, `ochre`, `cherry`, `sage`, `peach`, `mint`); **Grigio Neutro (`0xFFA09B91`)** per ingresso manopole (`param:*`) / `mod:in` | Valore continuo normalizzato `0.0 .. 1.0` | **Solo** ingressi `param:*` (manopole) e `mod:in` (es. *Smart Scale Quantizer*). **Mai** verso `midi:in` o `audio:*` |
| **5a** | **Sync BPM** | `sync:bpm` | `SyncSquare` (**Quadrato**) | `crayonOchre` (**Ocra**) | Tempo musicale globale `30..300 BPM` | **SOLO** `sync:bpm` (stesso tipo + colore Ocra) |
| **5b** | **Sync Steps** | `sync:steps` | `SyncSquare` (**Quadrato**) | `crayonLilac` (**Lilla**) | Lunghezza pattern in passi `1..64` | **SOLO** `sync:steps` (stesso tipo + colore Lilla) |
| **5c** | **Sync Chord** | `sync:chord` | `SyncSquare` (**Quadrato**) | `0xFF34A853` (**Verde Accordo**) | Tonica (`C..B`) + Tipo accordo/scala | **SOLO** `sync:chord` (stesso tipo + colore Verde) |
| **6** | **Assegnazione Strumento Hardware** | `inst:out`, `inst:dx`, `inst:sx` → `inst:in` | `HardwareLink` (Ciliegia dedicato o `AudioCircle` Ciliegia riservato `inst:*`) | `crayonCherry` (**Rosso Ciliegia**) | Lega uno Strumento come voce/timbro del Modulo Hardware sorgente e ne instrada il suono dentro `audio:out` del Modulo → `MiMO Core` | **SOLO** `inst:in` sugli Strumenti (`InstrumentNode`) |

> [!IMPORTANT]
> **Regole ferree anti-errore:**
> - **Sync rigoroso per tipo e colore:** `sync:bpm` (Ocra), `sync:steps` (Lilla) e `sync:chord` (Verde) **non possono mai incrociarsi**. Ogni quadratino accende e aggancia **esclusivamente** gli altri quadratini del proprio sottotipo e colore.
> - **Audio puro:** `audio:out` si collega **solo** a prese `audio:*` (effetti, Mixer, SubMaster, MiMO Core `P1..P5`, Env Follower, Looper, Master Out). Non si collega mai a `trigger:*`, `midi:in` o `inst:in`.
> - **MIDI Note dedicato:** `midi:out` si collega **solo** a `midi:in` (niente ingressi `trigger:*` o `audio:*`). I triangoli CV (`mod:*`, `cv:pitch`) **non** si collegano a `midi:in`: per suonare melodie si usa `midi:out -> midi:in`.
> - **Nessuna attenuazione visiva:** Durante il drag di un cavo, i pin compatibili mostrano l'alone luminoso; tutti gli altri pin restano graficamente normali (senza calo di opacità).
> - **Nota su Trigger colorati:** Per coerenza con "stesso tipo + stesso colore", tutti i pin `trigger:*` devono usare **Arancio Fiamma (`0xFFFF7A18`)** come colore di segnale (eventualmente con una etichetta testuale accanto tipo `KCK`, `SNR`, `CLP`, `HAT`, `R1..R4`, `STP`, `RST`), così qualsiasi Trigger Arancio può collegarsi liberamente a qualsiasi ingresso Trigger Arancio. *(I triangoli `mod:*` invece mantengono i colori pastello sulle uscite per distinguere gli assi X/Y/Z, mentre gli ingressi `param:*` / `mod:in` restano grigi come ricevitori CV universali).*

---

## 2. Regola Ibrida `inst:in` vs `audio:out` sugli Strumenti (Punto 1)

Questa regola rispecchia esattamente il funzionamento fisico dell'hardware MiMO:

1. **Modalità "Modulo MiMO Hardware" (`inst:in` collegato a un Modulo `hw-*` o `track-node`):**
   - Quando colleghi `inst:out` / `inst:dx` / `inst:sx` (Ciliegia) di un Modulo (es. *Modulo Occhio*, *Microfono*, *Traccia Pattern*) dentro `inst:in` di uno Strumento (es. *Warm Felt Piano*):
     - Lo Strumento definisce il **suono/timbro** e i parametri di quel Modulo (che fisicamente su MiMO scegli e modifichi cliccando il bottone del modulo e girando la rotella).
     - **Il pin `audio:out` dello Strumento SPARISCE fisicamente dal nodo sul canvas!**
     - L'audio generato dallo Strumento viene convogliato direttamente dentro l'`audio:out` del Modulo Hardware sorgente → verso la presa `P1..P5` di `MiMO Core` (con supporto anche per un filtro interposto sul cavo `Modulo -> Filtro -> MiMO`).
     - In questo modo **non esiste alcun rischio di suono doppio**.
   - *(Se lo Strumento aveva già cavi in uscita dal proprio `audio:out` al momento in cui gli colleghi `inst:in`, quei cavi `audio:out` vengono rimossi automaticamente alla sparizione del pin).*

2. **Modalità "Strumento Libero / Composizione Canzone" (`inst:in` NON collegato):**
   - Quando lo Strumento viene posizionato sul canvas senza legarlo a `inst:*` di un Modulo Hardware (es. pilotato da **Tastiera MIDI USB**, **Marbles**, **Stochas**, **Piano Roll**, **Parsimonious**, **Arpeggiator**):
     - Il suo pin **`audio:out` è visibile e attivo**.
     - L'utente lo cabla liberamente verso **Filtri/Effetti** (`audio:in`) e/o direttamente dentro i canali del **Song Part Mixer** (`audio:ch*`) o **MiMO Core** (`P1..P5`).

---

## 3. Inventario Completo di Tutti i Componenti e Nodi

### 3.1 Core, Mixer e Uscite Audio

| Componente | ID | Ingressi (`IN`) | Uscite (`OUT`) | Comportamento DSP & Note |
|---|---|---|---|---|
| **MiMO Core (Rock Pi)** | `rockpi` | `audio:p1`..`audio:p5` (**Cerchio Nero**) | `audio:out` (**Cerchio Nero**) | Somma audio delle 5 porte hardware fisiche P1..P5 e invia il mix al pin `audio:mimo` del Mixer (creando una striscia canale automatica per ogni modulo collegato a P1..P5). Accetta **solo audio**. |
| **Song Part Mixer** | `node-song-mixer-*` | `audio:mimo` (**Cerchio Nero**), `audio:ch1..N` (**Cerchio Nero**), `param:mixer.*` (**Triangoli CV** a fianco di Low/Mid/High/Pan/Vol/Master) | `audio:out` (**Cerchio Nero**) | Sommatore multitraccia con EQ 3-bande, Pan, Mute/Solo e Master Vol. Se non esiste nodo `master` legacy, funge da bus finale verso le casse (o verso effetti post-Mixer). |
| **Sub-Master Canzone** | `node-submaster-*` | `audio:in` (**Cerchio Nero**), `param:direct.vol`, `param:direct.pan` (**Triangoli CV**) | `audio:out` (**Cerchio Nero**) | Sotto-gruppo stereo con Volume e Pan controllabili anche via CV. |
| **Master Out** *(legacy)* | `master` / `master-out` | `audio:in` (**Cerchio Nero**), `param:direct.vol` (**Triangolo CV**) | *(Hardware Audio Out)* | Presente solo in preset legacy. Accetta esclusivamente audio. |

---

### 3.2 Moduli Hardware, Sensori & Interfacce (`HardwareModule`)

| Componente | ID | Ingressi (`IN`) | Uscite (`OUT`) | Comportamento DSP & Note |
|---|---|---|---|---|
| **Modulo Percussioni Piezo** | `hw-drum` | *(Nessuno)* | • `audio:out` (**Cerchio Nero**, sopra, verso MiMO P1)<br>• `trigger:piezo1..N` (**Rombo Arancio**, fino a 5 pad)<br>• *Gruppo Pad `i` espanso:*<br>  - `mod:piezo_vel_i` (**Triangolo Ciliegia**)<br>  - `audio:piezo_raw_i` (**Cerchio Nero** con badge Salvia)<br>• `mod:vel` (**Triangolo Ciliegia**, fallback generale) | **AGGIORNAMENTO CRITICO (Punto 8):** Ogni pad `1..5` avrà un **suono e buffer audio distinto** (`subBuffersL/R[i]`), predisposto anche per i 4+ microfoni a contatto su Raspberry Pi: collegando `audio:piezo_raw_1` a un filtro/mixer si elabora *solo* il suono del Pad 1, distinto da Pad 2/3/4/5. `audio:out` invece somma la batteria interna (o gli strumenti collegati via `trigger:piezo*`). |
| **Modulo Mani AI (ex Occhio)** | `hw-eye`, `hw-webcam` | *(Nessuno)* | • `audio:out` (**Cerchio Nero**, verso MiMO P2 — raccoglie audio dagli strumenti agganciati via `inst:*`)<br>• `inst:out` (**Ciliegia**, in alto a destra)<br>• `inst:dx`, `inst:sx` (**Ciliegia**, per Mano DX / Mano SX con lock identità rigoroso)<br>• `mod:dx_*` / `mod:sx_*` (**Triangoli Pastello**: X, Y, Z, Fist, Tilt, 5 dita)<br>• `trigger:dx_pinch_*` / `trigger:sx_pinch_*` (**Rombi Arancio**: 4 dita DX + 4 dita SX) | Usa videocamera condivisa (Webcam PC, Camo Studio, Windows Phone Link). Slot DX/SX bloccati senza cross-swap, isteresi pinch corretta e diagnostica errori trasparente. |
| **Modulo Sopracciglia AI** | `hw-brows` | *(Nessuno)* | • `audio:out`, `inst:out`, `inst:dx`, `inst:sx`<br>• `mod:brow_dx_lift`, `mod:brow_dx_furrow`, `mod:brow_sx_lift`, `mod:brow_sx_furrow`, `mod:brows_tilt`<br>• `trigger:brow_dx_raise`, `trigger:brow_dx_furrow`, `trigger:brow_sx_raise`, `trigger:brow_sx_furrow`, `trigger:brows_both` | Condivide lo stesso stream video MediaPipe del Modulo Mani con tracciamento indipendente DX / SX tramite `FaceLandmarker` blendshape & landmarks. |
| **Modulo Occhi & Sguardo AI** | `hw-eyes` | *(Nessuno)* | • `audio:out`, `inst:out`, `inst:dx`, `inst:sx`<br>• `mod:eye_dx_open`, `mod:eye_dx_blink`, `mod:eye_sx_open`, `mod:eye_sx_blink`, `mod:gaze_x`, `mod:gaze_y`, `mod:eyes_wide`<br>• `trigger:eye_dx_blink`, `trigger:eye_sx_blink`, `trigger:eyes_double_blink` | Aperture e blink DX/SX indipendenti + sguardo continuo X/Y da iridi e trigger doppio blink. |
| **Modulo Sorriso AI** | `hw-smile` | *(Nessuno)* | • `audio:out`, `inst:out`<br>• `mod:smile_amount`, `mod:smile_width`, `mod:mouth_open`, `mod:smile_dx`, `mod:smile_sx`<br>• `trigger:smile_snap`, `trigger:mouth_pop` | Intensità sorriso simmetrica e per lato DX/SX, larghezza bocca e apertura mascella. |
| **Modulo Baffi AI** | `hw-mustache` | *(Nessuno)* | • `audio:out`, `inst:out`<br>• `mod:baffi_curl`, `mod:baffi_wiggle`, `mod:baffi_dx`, `mod:baffi_sx`<br>• `trigger:baffi_twitch`, `trigger:baffi_dx_snap`, `trigger:baffi_sx_snap` | Arriccio labbro superiore e micro-guizzi per lato DX/SX e centro (`mouthUpperUp`, `noseSneer`, derivata filtrata). |
| **Modulo Corpo Intero AI** | `hw-body` | *(Nessuno)* | • `audio:out`, `inst:out`, `inst:dx`, `inst:sx`<br>• **Baricentro/Testa**: `mod:body_x`, `mod:body_y`, `mod:body_z`, `mod:head_x`, `mod:head_y`, `mod:torso_lean`<br>• **Braccia DX/SX**: `mod:arm_dx_x/y`, `mod:elbow_dx_x/y`, `mod:arm_dx_bend/raise`, `mod:arm_sx_*`<br>• **Gambe DX/SX**: `mod:hip_dx_y`, `mod:knee_dx_x/y`, `mod:ankle_dx_x/y`, `mod:hip_sx_y`, `mod:knee_sx_*`, `mod:ankle_sx_*` | Usa `PoseLandmarker` Lite (`pose_landmarker_lite.task`) in parallelo con mani/volto tramite Shared Memory zero-copy; ogni categoria/uscita ha interruttore ON/OFF. |
| **Gesture Mani AI** | `hw-gest-hands` | *(Nessuno)* | • `audio:out`, `inst:out`, `inst:dx`, `inst:sx`<br>• **Pose Mano DX/SX**: `trigger:g_dx_fist/open/thumb_up/thumb_down/victory/point/gun/shaka/rock/ok`, `mod:g_dx_conf` (e omologhi `g_sx_*`)<br>• **Movimenti Aria & 2 Mani**: `trigger:g_dx_snap`, `g_sx_snap`, `g_dx_swipe`, `g_sx_swipe`, `g_dx_wave`, `g_sx_wave`, `g_clap`, `mod:g_hands_speed` | Gesture cinematiche One-Euro a bassissima latenza (`TCP_NODELAY` + isteresi rapida), chiralità DX/SX allineata a Volto/Corpo e toggle ON/OFF per categoria e singola gesture. |
| **Gesture Volto & Testa AI** | `hw-gest-face` | *(Nessuno)* | • `audio:out`, `inst:out`<br>• **Occhi & Sopr.**: `trigger:gf_wink_dx/sx`, `gf_surprise`, `gf_frown`<br>• **Bocca**: `trigger:gf_smile`, `gf_mouth_o`, `gf_kiss`, `gf_smirk`<br>• **Testa & Cenni**: `mod:gf_head_tilt/yaw/pitch`, `trigger:gf_nod`, `trigger:gf_shake` | Cenni testa, occhiolino DX/SX e pose espressive attivabili/disattivabili singolarmente. |
| **Gesture Corpo & Sport AI** | `hw-gest-body` | *(Nessuno)* | • `audio:out`, `inst:out`<br>• **Braccia & Pose**: `trigger:gb_arm_dx_up`, `gb_arm_sx_up`, `gb_arms_both_up`, `gb_tpose`<br>• **Busto & Salto**: `mod:gb_lean_x`, `mod:gb_energy`, `trigger:gb_jump`, `trigger:gb_squat`<br>• **Passi & Gambe**: `trigger:gb_step_dx`, `trigger:gb_step_sx` | Rileva T-Pose, braccia alzate, salto, squat e sollevamento ginocchia DX/SX con disattivazione selettiva. |
| **Gesture Social Multi-Persona** | `hw-gest-social` | *(Nessuno)* | • `audio:out`, `inst:out`<br>• **Contatti Mani**: `trigger:sc_high_five`, `trigger:sc_fist_bump`, `trigger:sc_hands_touch`, `trigger:sc_handshake`, `mod:sc_hands_dist`<br>• **Contatti Corpo & Vicinanza**: `trigger:sc_shoulder_tap`, `trigger:sc_head_pat`, `trigger:sc_hug_close`, `mod:sc_people_dist`, `mod:sc_people_count` | Rileva interazioni e contatti tra 2–3 persone (4 mani + 3 corpi in parallelo): Batti il Cinque, Pugno contro Pugno, Tocco Mani/Spalla/Testa, Mani Unite e Abbraccio, con raggi visivi di contatto sul monitor video. |
| **Microfono Live & Pitch** | `hw-mic` | *(Nessuno)* | • `audio:out` (**Cerchio Nero** — streaming reale ingresso microfono + ritorno eventuale `inst:out`)<br>• `inst:out` (**Ciliegia**)<br>• `trigger:out` (**Rombo Arancio**, transient / superamento soglia)<br>• `mod:pitch` (**Triangolo Ciano** — rilevamento intonazione YIN)<br>• `mod:env` (**Triangolo Pesca** — inviluppo dinamico)<br>• `mod:gate` (**Triangolo Menta** — gate voce attiva) | Sulla scheda canvas include barra VU live con soglia trascinabile e dropdown dispositivo input. |
| **Tastiera MIDI USB** | `hw-midi-keyboard-*` | *(Nessuno)* | • `audio:out` (**Cerchio Nero** — synth polifonico interno, suona se collegato a Mixer/Filtro/MiMO)<br>• `midi:out` (**Pentagono MIDI** — note On/Off reali + velocity)<br>• `trigger:out` (**Rombo Arancio** — impulso ad ogni Note On)<br>• `cv:pitch` (**Triangolo Ciano** — pitch continuo ultima nota)<br>• `mod:gate` (**Triangolo Salvia** — 1.0 a tasto premuto, 0.0 al rilascio)<br>• `mod:vel` (**Triangolo Ciliegia** — velocity ultima nota) | **Fix reale:** `mod:gate` seguirà il conteggio reale dei tasti premuti (NoteOn > 0 → `1.0`, tutte rilasciate → `0.0`), invece del valore fisso `1.0` attuale. `audio:out` userà il colore standard `fountainInk`. |
| **Controller MIDI Macro** | `hw-midi-controller-*` | *(Nessuno)* | • `mod:cc1`..`mod:cc4` (**Triangoli Pesca**) | 4 fader virtuali/hardware MIDI CC per modulare qualsiasi manopola `param:*` o `mod:in`. |
| **Traccia Canzone / Pattern** | `track-node-*` | • `trigger:in` (**Rombo Arancio**)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:steps` (**Quadrato Lilla**) *(da aggiungere!)*<br>• `param:direct.*` (**Triangoli CV**: Vol, BPM, Swing) | • `audio:out` (**Cerchio Nero**)<br>• `inst:out` (**Ciliegia**)<br>• `trigger:out` (**Rombo Arancio**) *(opzionale/consigliato verso `trigger:in`)*<br>• `mod:out` (**Triangolo Ciano** — Pitch Sequencer 8-step) | Raccoglie in `audio:out` gli strumenti collegati e li pilota con il suo Step Sequencer interno sincronizzabile a BPM e Steps. |
| **M-VAVE FM-1 Synth** | `hw-mvave-fm1` | *(Rimosso temporaneamente)* | *(Rimosso temporaneamente)* | Come richiesto al Punto 9, viene **rimosso da Sidebar e Context Menu** finché non verrà re-integrato in futuro con simulazione dedicata e grafica fedele all'hardware reale. |

---

### 3.3 Strumenti Sonori (`InstrumentNode`)

Vale per: `ins-drum-analog`, `ins-daisy-drum`, voci singole `drum-voice-*`, `ins-felt-piano`, `ins-synth-va`, `ins-theremin-3d`, `ins-karplus-pluck` (e futuri banchi Casio CT-S200 in Fase P.12).

- **Strumenti Melodici & Percussioni Singole (`ins-felt-piano`, `ins-synth-va`, `ins-theremin-3d`, `ins-karplus-pluck`, `ins-daisy-drum`, `drum-voice-*`):**
  - **Ingressi (`IN`):**
    - `inst:in` (**Ciliegia** — se collegato a un Modulo Hardware, nasconde `audio:out` sul canvas!)
    - `trigger:in` (**Rombo Arancio** — per suonare colpi o note di default)
    - `midi:in` (**Pentagono MIDI** — riceve Note On/Off, Velocity e Accordi polifonici da Tastiera/Buddy/Sequencer)
    - `param:direct.*` (**Triangoli CV** sotto ogni manopola esposta: `vol`, `cutoff`, `res`, `decay`, `pitch`, `drive`, `scale`)
  - **Uscite (`OUT`):**
    - `audio:out` (**Cerchio Nero** — presente **SOLO quando `inst:in` NON è collegato**)

- **Kit Percussioni Multi-Voce (`ins-drum-analog`, eventuali kit CT-S200):**
  - **Ingressi (`IN`):**
    - `inst:in` (**Ciliegia** — se collegato, nasconde `audio:out`)
    - `trigger:kick`, `trigger:snare`, `trigger:clap`, `trigger:hat`, `trigger:tom` (**5 Rombi Arancio** dedicati con etichette `KCK`, `SNR`, `CLP`, `HAT`, `TOM`)
    - `midi:in` (**Pentagono MIDI** — mappatura GM Drum standard + ottave C1/C3 per pilotarlo da Tastiera o Piano Roll/Sequencer!)
    - `param:direct.*` (**Triangoli CV** sotto ogni manopola esposta)
  - **Uscite (`OUT`):**
    - `audio:out` (**Cerchio Nero** — presente **SOLO quando `inst:in` NON è collegato**)

---

### 3.4 Buddy Suite (`buddy-*`)

| Componente | ID | Ingressi (`IN`) | Uscite (`OUT`) | Comportamento DSP & Aggiornamenti Reali |
|---|---|---|---|---|
| **Buddy Master BPM** | `buddy-bpm-*` | `param:direct.bpm` (**Triangolo CV**) | • `sync:bpm` (**Quadrato Ocra**)<br>• `trigger:clock` (**Rombo Arancio** — impulso ad ogni quarto) | Controlla `BPM (30..300)` di tutti i moduli collegati via `sync:bpm` e manda tick di clock sul rombo Arancio. |
| **Buddy Master Steps** | `buddy-steps-*` | *(Nessuno o `param` interno steps)* | • `sync:steps` (**Quadrato Lilla**) | Controlla il numero di passi (`1..64`) di tutti i sequencer collegati su `sync:steps` allungando automaticamente il componente. |
| **Buddy Accordo** | `buddy-chord-*` | *(Selettori Nota + Tipo su nodo)* | • `sync:chord` (**Quadrato Verde `#34A853`**) | Invia tonica (`0..11`) e tipo accordo ai moduli collegati su `sync:chord`. |
| **Grids Topographic Drummer** | `buddy-grids-*` | • `trigger:in` (**Rombo Arancio** + selettore `[STP \| RST]`)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:chord` (**Quadrato Verde**)<br>• `param:direct.*` (**Triangoli CV**: Vol, BPM, X, Y, Densità, Caos, Timbro, Decay) | • `audio:out` (**Cerchio Nero** — drum synth interno)<br>• `trigger:kick` (**Rombo Arancio** `KCK`)<br>• `trigger:snare` (**Rombo Arancio** `SNR`)<br>• `trigger:hat` (**Rombo Arancio** `HAT`)<br>• `mod:accent` (**Triangolo Ciano**) | **AGGIORNAMENTO DSP:** `AudioEngine.h` leggerà davvero i trigger sample-accurate di Kick/Snare/Hat di `GridsDrummerNode` e li spedirà ai target collegati su `trigger:*` (es. `AnalogDrumKit`, `DaisyDrumVoice`, `DrumVoice`), oltre al valore reale `mod:accent`! |
| **Marbles Melodic Companion** | `buddy-marbles-*` | • `trigger:in` (**Rombo Arancio** + selettore `[STP \| RST]`)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:steps` (**Quadrato Lilla**)<br>• `sync:chord` (**Quadrato Verde**)<br>• `param:direct.*` (**Triangoli CV**: Vol, BPM, Déjà Vu, Passi, Ottave, Scala, Timbro, Decay) | • `audio:out` (**Cerchio Nero** — synth interno)<br>• `midi:out` (**Pentagono MIDI** — *nuovo!* nota reale quantizzata nella scala/accordo)<br>• `trigger:out` (**Rombo Arancio**)<br>• `cv:pitch` (**Triangolo Ciano**)<br>• `mod:gate` (**Triangolo Salvia**) | **AGGIORNAMENTO DSP:** `AudioEngine.h` estrarrà trigger + nota MIDI reale generata da `MarblesMelodyNode` verso qualsiasi strumento collegato a `midi:out` o `trigger:out`, aggiornando `cv:pitch` e `mod:gate` reali. |
| **Stochas Polyrhythmic Sequencer** | `buddy-stochas-*` | • `trigger:in` (**Rombo Arancio** + selettore `[STP \| RST]`)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:steps` (**Quadrato Lilla**)<br>• `sync:chord` (**Quadrato Verde**)<br>• `param:direct.*` (**Triangoli CV**: Vol, BPM, Passi, Probab, Swing, Cutoff, Decay) | • `audio:out` (**Cerchio Nero** — synth interno)<br>• `midi:out` (**Pentagono MIDI** — *nuovo!* nota reale probabilistica)<br>• `trigger:out` (**Rombo Arancio**)<br>• `cv:pitch` (**Triangolo Ciano**)<br>• `mod:gate` (**Triangolo Salvia**) | **AGGIORNAMENTO DSP:** `AudioEngine.h` invierà le note/trigger reali di `StochasSequencerNode` (quando superano il tiro probabilistico!) verso gli strumenti collegati via `midi:out` / `trigger:out`. |
| **Parsimonious Chord Machine** | `buddy-parsimonious-*` | • `trigger:in` (**Rombo Arancio** + selettore `[STP \| RST]`)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:chord` (**Quadrato Verde**)<br>• `param:direct.*` (**Triangoli CV**: Vol, BPM, Fluidità, Stile, Voicing, Colore) | • `audio:out` (**Cerchio Nero** — pad/organo polifonico interno)<br>• `midi:out` (**Pentagono MIDI** — *nuovo!* trasmette **tutte e 4 le voci dell'accordo** verso `midi:in` di Piano/Synth!)<br>• `trigger:out` (**Rombo Arancio** — impulso cambio accordo)<br>• `mod:chord` (**Triangolo Lilla** — CV progressione) | **AGGIORNAMENTO DSP:** al cambio accordo invia davvero le 4 note MIDI polifoniche (`noteOff` accordo precedente + `noteOn` 4 nuove voci voice-leading!) verso gli strumenti collegati su `midi:out`, così un *Felt Piano* può suonare le progressioni armoniche reali di *Parsimonious*. |

---

### 3.5 Sequencer, Armonia & Modulatori CV

> **Scelta Trigger In su tutti i Sequencer (Punto 7 — Opzione Selettore Integrato):** Ogni sequencer (`Step`, `Circolare`, `Drum Grid`, `Piano Roll`, `Arpeggiatore`, `Grids`, `Marbles`, `Stochas`, `Parsimonious`) mantiene il singolo jack `trigger:in` (**Rombo Arancio**) e integra **un selettore cliccabile direttamente sul nodo** (`TRIG: STP` ↔ `TRIG: RST`) per scegliere in tempo reale se l'impulso in ingresso fa avanzare di 1 passo (`STEP`) o riavvia al passo 1 (`RESET`).

| Componente | ID | Ingressi (`IN`) | Uscite (`OUT`) | Comportamento DSP & Aggiornamenti Reali |
|---|---|---|---|---|
| **Sequencer Circolare Radiale** | `util-circle-sequencer-*` | • `trigger:in` (**Rombo Arancio** + selettore `[STP \| RST]`)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:steps` (**Quadrato Lilla**) | • `trigger:ring1..ring4` (**4 Rombi Arancio** con etichette `R1..R4`) | 4 anelli poliritmici fino a 64 step. Ogni anello attiva uno strumento/voce distinto. |
| **Drum Sequencer a Griglia** | `util-drum-grid-sequencer-*` | • `trigger:in` (**Rombo Arancio** + selettore `[STP \| RST]`)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:steps` (**Quadrato Lilla**) | • `trigger:kick`, `trigger:snare`, `trigger:clap`, `trigger:hat` (**4 Rombi Arancio** con etichette `KCK/SNR/CLP/HAT`) | Griglia drum fino a 64 step con 4 tracce separate verso i pin del Drum Kit o singoli Drum Voice. |
| **Step Sequencer 8–64** | `util-step-sequencer-*` | • `trigger:in` (**Rombo Arancio** + selettore `[STP \| RST]`)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:steps` (**Quadrato Lilla**)<br>• `sync:chord` (**Quadrato Verde**)<br>• `param:direct.*` (**Triangoli CV**: BPM, Swing, Gate) | • `midi:out` (**Pentagono MIDI** — *nuovo!*)<br>• `trigger:out` (**Rombo Arancio**)<br>• `cv:pitch` / `mod:out` (**Triangolo CV** valore step) | Trasposizione automatica sulla tonica/scala se riceve `sync:chord`; pilota sia synth via `midi:out`, sia batterie via `trigger:out`, sia manopole via `mod:out`. |
| **Piano Roll Libero** | `util-piano-roll-*` | • `trigger:in` (**Rombo Arancio** + selettore `[STP \| RST]`)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:steps` (**Quadrato Lilla**)<br>• `sync:chord` (**Quadrato Verde**) | • `midi:out` (**Pentagono MIDI** — *nuovo!* note vere NoteOn/NoteOff con gate reale)<br>• `trigger:out` (**Rombo Arancio**)<br>• `cv:pitch` (**Triangolo Ciano**)<br>• `mod:gate` (**Triangolo Salvia**) | Con `midi:out`, gli strumenti esterni ricevono le note esatte disegnate sul Piano Roll inclusa la durata (NoteOff reale!). |
| **Arpeggiatore Espressivo** | `util-arpeggiator-*` | • `midi:in` (**Pentagono MIDI** — *nuovo!* riceve note/accordi da Tastiera MIDI o Parsimonious)<br>• `trigger:in` (**Rombo Arancio** + selettore `[STP \| RST]`)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:steps` (**Quadrato Lilla**)<br>• `sync:chord` (**Quadrato Verde**)<br>• `param:direct.*` (**Triangoli CV**: BPM, Mode, Ottave) | • `midi:out` (**Pentagono MIDI** — *nuovo!* note arpeggiate reali)<br>• `trigger:out` (**Rombo Arancio**)<br>• `mod:out` (**Triangolo CV**) | Se collegato via `midi:in` alla Tastiera MIDI USB, arpeggia esattamente le note tenute premute sulla tastiera; se `midi:in` è vuoto, arpeggia sull'accordo ricevuto da `sync:chord` / `Buddy Accordo`. |
| **Chord Machine Polifonica** | `util-chord-generator-*` | • `trigger:in` (**Rombo Arancio**)<br>• `sync:bpm` (**Quadrato Ocra**)<br>• `sync:chord` (**Quadrato Verde**)<br>• `param:direct.*` (**Triangoli CV**: Vol, Tonica, Accordo, Spread) | • `audio:out` (**Cerchio Nero**)<br>• `midi:out` (**Pentagono MIDI** — *nuovo!* accordo 4 voci verso synth esterni)<br>• `mod:out` (**Triangolo Lilla**) | Genera sia pad interno su `audio:out`, sia vero accordo polifonico MIDI su `midi:out`. |
| **Smart Scale Quantizer** | `ut-scale-lock-*` | • `mod:in` (**Triangolo Menta** — segnale CV continuo in ingresso)<br>• `sync:chord` (**Quadrato Verde** — *nuovo!* aggancia la tonica e scala a Buddy Accordo)<br>• `param:direct.*` (**Triangoli CV**: Scala, Tonica, Ottave) | • `mod:out` (**Triangolo Menta** — pitch CV quantizzato a gradini musicali) | Converte movimenti continui (es. `X` della mano o `LFO`) in altezze quantizzate musicalmente verso `param:*` (es. `pitch` / `cutoff`). |
| **Dynamic Envelope Follower** | `mod-env-follower-*` | • `audio:in` (**Cerchio Nero**)<br>• `param:direct.*` (**Triangoli CV**: Sensib, Attacco, Rilascio) | • `mod:out` (**Triangolo Ocra** — inviluppo dinamico `0..1`) | Trasforma la dinamica audio (es. batteria o microfono) in modulazione CV per qualsiasi manopola. |
| **LFO Multi-Onda** | `mod-lfo-poly-*` | • `sync:bpm` (**Quadrato Ocra**)<br>• `param:direct.*` (**Triangoli CV**: Velocità, Forma, Ampiezza) | • `mod:out` (**Triangolo Arancio** — onda continua `0..1`)<br>• `trigger:out` (**Rombo Arancio** — impulso di fine ciclo) | Modulatore classico sincronizzabile a BPM o in Hz liberi. |
| **Analog Tape Looper** | `ut-looper-tape-*` | • `audio:in` (**Cerchio Nero**)<br>• `trigger:in` (**Rombo Arancio** — cicla Rec/Play/Overdub)<br>• `sync:bpm` (**Quadrato Ocra** — lunghezze battute)<br>• `param:direct.*` (**Triangoli CV**: Vol, Overdub) | • `audio:out` (**Cerchio Nero**) | Registra loop audio da qualsiasi sorgente audio. |

---

### 3.6 Effetti & Filtri (`NestedEffect` — 14 Moduli DSP Reali)

Tutti i 14 effetti condividono la stessa architettura pulita:
- **Ingressi (`IN`):**
  - `audio:in` (**Cerchio Nero** — accetta **solo Audio Stereo**, incluso `audio:piezo_raw_i` singolo di `hw-drum`)
  - `sync:bpm` (**Quadrato Ocra** — presente sui moduli tempo-dipendenti come *Tape Echo Delay* e *Buffer Shuffler*)
  - `param:b0.*` / `param:b1.*` (**Triangoli CV Grigio Neutro** — **uno per ogni singola manopola esposta** sul modulo!)
- **Uscite (`OUT`):**
  - `audio:out` (**Cerchio Nero** — solo verso altri Effetti, Mixer, SubMaster, Env Follower, Looper, MiMO Core o Master)

Elenco completo dei 14 moduli Effetto & Filtro attualmente integrati:
1. `fx-filtro-svf` (**ZDF State Variable Filter**) — `vol`, `mix`, `cutoff`, `res`, `mode`
2. `fx-moog-ladder` (**Transistor Ladder Filter 24dB**) — `vol`, `drive`, `mix`, `cutoff`, `res`
3. `fx-ms20-acid` (**MS-20 Sallen-Key Acid Filter**) — `vol`, `mix`, `cutoff_lp`, `cutoff_hp`, `res`, `drive`
4. `fx-formant-vowel` (**Formant Vocal Vowel Filter**) — `vol`, `mix`, `vowel`, `shift`, `res`, `drive`
5. `fx-comb-resonator` (**Tuned Modal Comb Resonator**) — `vol`, `mix`, `pitch`, `decay`, `damp`, `structure`
6. `fx-capacitor-tilt` (**DJ Analog Tilt / Capacitor2**) — `vol`, `mix`, `tilt`, `res`, `drive`
7. `fx-saturazione-soft` (**Tape Saturator & Overdrive**) — `vol`, `mix`, `drive`, `tone`
8. `fx-bitcrush` (**Vintage Lofi Bitcrusher**) — `vol`, `mix`, `crush`, `downsample`
9. `fx-autotune` (**Vocal Auto-Pitch Correction**) — `vol`, `mix`, `speed`, `scale`
10. `fx-shuffler` (**Buffer Shuffler & Beat Repeat**) — `vol`, `mix`, `grid`, `repeats`, `chance` (+ `sync:bpm`)
11. `fx-chorus-bbd` (**BBD Stereo Ensemble Chorus**) — `vol`, `mix`, `rate`, `depth`
12. `fx-eco-nastro` (**Tape Echo & Ping-Pong Delay**) — `vol`, `mix`, `time`, `fb` (+ `sync:bpm`)
13. `fx-riverbero-fdn` (**Lush FDN Reverb**) — `vol`, `mix`, `room`, `damp`
14. `fx-soap-phaser` (**Soap Resonant Allpass Phaser**) — `vol`, `mix`, `freq`, `bw`, `rate`, `depth`, `fb`

---

## 4. Matrice Riassuntiva di Compatibilità (Funzione Unica `arePinsCompatible`)

La regola unica usata **identicamente** da:
- Evidenziazione verde in `CanvasRenderer::paintPinsForNode` (senza attenuare gli altri pin)
- Snap magnetico in `CanvasInteraction::handleMouseDrag`
- Drop & creazione cavo in `CanvasInteraction::handleMouseUp`

```
Pin A (OUT) <-> Pin B (IN)  [sempre direzioni opposte e nodi diversi]

1. SYNC (Quadrato) — Stesso tipo E stesso sottotipo/colore:
   - sync:bpm   (Ocra)  <-> sync:bpm   (Ocra)
   - sync:steps (Lilla) <-> sync:steps (Lilla)
   - sync:chord (Verde) <-> sync:chord (Verde)

2. AUDIO (Cerchio) — Solo audio:
   - audio:* (out) <-> audio:in / audio:p1..p5 / audio:mimo / audio:ch*

3. MIDI NOTE (Pentagono) — Solo note MIDI:
   - midi:out / note:out <-> midi:in

4. TRIGGER (Rombo Arancio) — Solo impulsi:
   - trigger:* (out) <-> trigger:in / trigger:kick..tom (con selettore STP/RST sui sequencer)

5. CV / MODULAZIONE (Triangolo) — Solo controllo continuo:
   - mod:* / cv:pitch (out) <-> param:* (qualsiasi manopola) | mod:in (ScaleLock)

6. LINK HARDWARE->STRUMENTO (Ciliegia):
   - inst:out / inst:dx / inst:sx (out) <-> inst:in (InstrumentNode)
   (Quando collegato, l'InstrumentNode nasconde fisicamente il proprio pin audio:out)
```

---

## 5. Piano di Implementazione (Step Tecnici)

Una volta confermata questa specifica, gli interventi sul codice saranno:
1. **Regola unica di compatibilità & illuminazione pulita:** Creazione di `CanvasGeometry::arePinsCompatible(const PinHit&, const PinHit&)` usata da `CanvasRenderer.cpp` (nessuna attenuazione) e `CanvasInteraction_DragDrop.cpp`.
2. **Nuova forma `PinShapeType::MidiPentagon` + colori unificati:** Disegno in `MiMOLookAndFeel.cpp` per tutti i pin `midi:out` e `midi:in`, e unificazione dei trigger in Arancio Fiamma + audio in Inchiostro.
3. **Regola ibrida `inst:in` / `audio:out`:** Nascondere `audio:out` in `CanvasGraph::collectAllPins` e gestire in `AudioEngine.h` l'instradamento esclusivo sul modulo hardware padre quando `inst:in` è collegato.
4. **Canali audio Piezo distinti (`audio:piezo_raw_1..5`):** Render dei 5 canali separati per singolo pad/piezo in `AudioEngine.h`.
5. **Pin e collegamenti DSP reali al 100%:**
   - Aggiunta `midi:out` su `Marbles`, `Stochas`, `Parsimonious`, `Step Sequencer`, `Piano Roll`, `Arpeggiator`, `Chord Machine`.
   - Aggiunta `midi:in` su `Arpeggiator` e `sync:chord` su `ScaleLock`, più `sync:steps` su `Track Node`.
   - Aggiunta selettore cliccabile `TRIG: STP | RST` su tutti i sequencer/buddy con `trigger:in`.
   - Implementazione completa in `AudioEngine.h` dell'inoltro reale Audio-Thread per `GridsDrummerNode`, `MarblesMelodyNode`, `StochasSequencerNode`, `ParsimoniousChordNode`, `ChordGeneratorNode`, `PianoRollNode` (con NoteOff reale) e stato reale `mod:gate` sulla Tastiera MIDI.
6. **Rimozione temporanea `hw-mvave-fm1`:** Rimozione da `SidebarComponent.cpp` / menu, annotando il futuro supporto simulato + grafica fedele in `ROADMAP_TODO.md`.
