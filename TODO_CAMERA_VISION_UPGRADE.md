# TODO — Upgrade Architetturale Analisi Videocamera & Soluzione Definitiva Anti-Scambio Mani (`MiMO Eye V3`)

> **Obiettivo:** Portare l'analisi videocamera di MiMO (`MiMO Eye`) al livello dei migliori software real-time sul mercato (TouchDesigner GPU, Ultraleap, Aerodrums, tracker AR/VR a `60–120+ FPS`), eliminando **al 100% lo scambio di identità tra Mano DX e Mano SX**, sbloccando i **60 FPS reali anti-blur** dalle webcam Windows, sfruttando la **vera geometria 3D metrica** e spostando l'inferenza sulla **GPU (`ONNX Runtime DirectML / TensorRT` + `RTMPose/RTMW WholeBody`)** fino all'integrazione nativa C++ in `MiMOHub.exe`.
>
> **Regole d'Oro:**
> - **Vincolo *Strangler Fig*:** ogni blocco è incrementale, lascia `MiMO Hub.exe` compilabile in `Release` con exit code `0` e non rompe alcuna patch esistente.
> - **Licenze Commercial-Safe (`AGENTS.md` & [`THIRD_PARTY_CREDITS.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/THIRD_PARTY_CREDITS.md)):** usare **esclusivamente** tecnologie con licenze permissive (`MIT`, `Apache-2.0`, `BSD`, API native Windows Win32/MediaFoundation/DirectX 12). **Vietato** integrare codice o pesi con licenze virali o non-commerciali (`AGPL-3.0` come Ultralytics YOLOv8/v11, `GPL`, o checkpoint addestrati su dataset accademici NC come MPII/Human3.6M — per `RTMPose/RTMW` usare solo checkpoint `Apache-2.0` addestrati su dataset commercial-safe come `COCO` / `COCO-WholeBody`). Ogni nuova libreria aggiunta va registrata in [`THIRD_PARTY_CREDITS.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/THIRD_PARTY_CREDITS.md).

---

## 🔴 BLOCCO 0 (PRIORITÀ ASSOLUTA P0) — Architettura "Zero-Swap Blindato" a 5 Livelli (Fine Definitiva dello Scambio Mani `DX ↔ SX`)

### Diagnosi Esatta dei 6 Bug Attuali nel Codice che Causano lo Scambio Mani

1. **Bug del "Furto da Slot Inattivo" (`spatial_pen = 0.0`) su 2 mani:**
   In [`mediapipe_worker.py`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L655-L718) (`pair_cost`), quando `Mano DX` è già agganciata e sta controllando un parametro ma `Mano SX` è inattiva (`s_l.active == False`) ed entra nell'inquadratura, `s_l` ha **`spatial_pen = 0.0`**. Basta **1 singolo frame** in cui MediaPipe sbaglia l'etichetta sulla mano `DX` ruotata/chiusa (`anat_pen = +0.60` su `DX`, `0.0` su `SX`) perché lo slot `SX` "rubi" la mano `DX` già bloccata (`costo 0.0 < 0.64`) e sposti di colpo `DX` sull'altra mano appena entrata.
2. **Bug della "Mano Ferma sul Parametro" durante un Incrocio (`vel_pen` spento se `speed < 0.15`):**
   In [`mediapipe_worker.py`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L670), la penalità direzionale `vel_pen` si attiva **solo se `sl.kf.speed() > 0.15` e `dot < -0.25`**. Quando il musicista **tiene una mano ferma a mezz'aria** per mantenere fisso un filtro/nota mentre l'altra mano le passa vicino, `vel_pen` vale `0.0`, le due distanze spaziali sono quasi identiche (`~0.05`) e `anat_pen` (`0.65`, 4 volte più forte!) scambia istantaneamente `DX` e `SX` al primo flicker di occlusione — dopodiché il lock su mano singola le mantiene **scambiate in modo permanente**.
3. **Bug della "3ª Mano Fantasma" causato da `num_hands=4` fisso:**
   In [`mediapipe_worker.py`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L721-L745) e [`mediapipe_worker.py#L2816`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L2816), tenere `num_hands=4` fisso genera occasionali detection duplicate/fantasma (`len(raw_dets) >= 3`). Quel ramo **filtra `cand_pool` prima per `native_side` (`rights`/`lefts`) ignorando il lock spaziale**, distruggendo l'assegnazione in 1 solo frame.
4. **Amnesia al Centro Schermo dopo soli `150 ms`:**
   In [`mediapipe_worker.py`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L625-L651) e [`mediapipe_worker.py#L810-L815`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L810-L815), `max_ghost_hold_s` è `0.15s` (appena **2–3 frame** su webcam a 15–20 FPS!) e `exit_pos` viene salvato **solo vicino al bordo esterno dell'8–10% (`_is_near_edge`)**. Se una mano va in motion-blur per `200 ms` **al centro dello schermo**, MIMO dimentica tutto: al frame successivo, se la mano è a pugno/di taglio (dove il classificatore 2D MediaPipe sbaglia spesso con `score > 0.85`) o si trova `>8%` oltre la linea del naso (`dx_offset`), viene riassegnata alla mano opposta.
5. **Ancora Anatomica Braccio–Polso (`Pose`) Spenta proprio quando si usa `hw-eye`:**
   In [`HardwareManager.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Devices/HardwareManager.cpp#L431-L438), `needBody` è `false` se non c'è un nodo `hw-body` sul canvas! Quindi `_pose_wrist_anchor` in `HandSlotTracker` riceve sempre `pose_out = {"detected": False}` proprio quando l'utente suona con il modulo Mani `hw-eye`.
6. **Filtro `Solo DX` / `Solo SX` (`handFilterMode`) non trasmesso al Worker AI:**
   In [`MiMOEyeServer.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Networking/MiMOEyeServer.cpp#L1137-L1157), `handFilterMode` scarta i dati solo lato C++ *dopo* che Python ha già classificato male la mano come `"Left"`, causando l'improvviso congelamento/morte del parametro invece di vincolare a monte il tracker su 1 mano.

### Task Esecutivi del Blocco 0 (5 Livelli di Difesa)

- [x] **0.1. NMS Geometrico Anti-Duplicato + Matcher Bipartito Unificato (Hungarian `2×M`) con *Active Parameter Shield*** `[@HARDWARE @LOGIC]`
  - **File:** [`mediapipe_worker.py`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py) (`HandSlotTracker._assign_raw`).
  - **NMS 2D/Scala su Detection Raw:** prima del matching, scartare detection duplicate sovrapposte sulla stessa mano fisica (`dist_palmi < 0.48 * min(scale_a, scale_b)` e distanza polsi `< 0.45 * scale`), tenendo quella con `score * (0.5 + 0.5 * clarity)` maggiore.
  - **Unificazione `N = 1, 2, 3, 4`:** eliminare i 3 rami separati (`len==1`, `len==2`, `>=3`) e usare un'unica matrice di costo `2 × M` con barriera di proprietà (*Ownership Shield*):
    - Uno slot inattivo ha un **costo base di attivazione positivo (`+1.35`)**, MAI `0.0`: uno slot inattivo non può **mai** battere il costo spaziale (`0.03..0.35`) di uno slot già attivo e agganciato sulla propria mano.
    - Quando uno slot è consolidato (`locked_frames >= 3`), il peso della chiralità neurale grezza di MediaPipe (`anat_pen`) viene **azzerato (`0.0`)** all'interno del gate cinematico (vero *Zero-Swap Lock* attivo anche con 2, 3 o 4 mani in scena).
    - Penalità di continuità scala (`|scale - sl.hand_scale| / sl.hand_scale`) + continuità posizionale funzionante **anche a velocità zero (`speed < 0.15`)** per proteggere la mano tenuta ferma su un valore musicale.

- [x] **0.2. *Crossover Shield* (Occlusione Mano-su-Mano `450 ms`) & *Center Dropout Memory* (`1.5 s` su Tutto il Frame)** `[@HARDWARE @LOGIC]`
  - **File:** [`mediapipe_worker.py`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py) (`HandSlot`, `HandSlotTracker.update`).
  - **Stato `CROSSOVER_GUARD`:** quando `DX` e `SX` sono entrambe attive e si avvicinano sotto `1.05 * avg_hand_scale`, congelare al 100% qualsiasi ri-etichettatura; se una delle due mani sparisce dietro l'altra (occlusione totale), estendere il *Coasting Kalman* da `150 ms` a **`450 ms`** con smorzamento morbido della velocità (`v *= exp(-6 * dt)`), così il parametro controllato **resta fermo sul valore musicale corrente** (come un fader lasciato in posizione) anziché cadere a `0.5` o saltare sull'altra mano. All'uscita dall'incrocio, associare usando `posizione predetta + vettore quantità di moto pre-incrocio + vettore avambraccio`.
  - **Memoria Spaziale In-Frame (`Center Dropout Memory 1.5s`):** salvare `last_known_pos`, `last_scale` e `last_t` per **qualsiasi** perdita di tracking (anche al centro dello schermo, non solo `_is_near_edge`). Se una mano riappare entro `1.5 s` vicino all'ultima posizione di `DX` (e lontano da `SX`), riagganciarla deterministicamente a `DX` anche se nel primo frame sfocato MediaPipe dichiara `"Left"`.

- [x] **0.3. Ancoraggio Anatomico Sempre Attivo (`Spalla → Gomito → Polso → Mano`) + Chiralità Geometrica 3D (`hand_world_landmarks`)** `[@HARDWARE @LOGIC]`
  - **File:** [`HardwareManager.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Devices/HardwareManager.cpp#L431-L438), [`mediapipe_worker.py`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py).
  - **Upper-Body Kinematic Anchor:** mantenere attivo un ancoraggio leggero spalle-gomiti-polsi anche quando sul canvas c'è solo `hw-eye` (a costo zero su GPU con Maxine RTX / ONNX DirectML, oppure su CPU a cadenza ridotta `12–15 Hz` senza impattare i 60 FPS delle mani).
  - **Allineamento Vettoriale Avambraccio–Mano (risolve anche braccia incrociate a X):** oltre alla distanza `Polso Pose ↔ Landmark 0 Mano`, calcolare il coseno direttore tra il vettore avambraccio $\vec{f} = \text{Polso} - \text{Gomito}$ e l'asse della mano $\vec{h} = \text{MiddleMCP}(9) - \text{Wrist}(0)$: anche quando i due polsi si incrociano nello stesso punto `(x, y)` davanti al petto, l'avambraccio destro punta lungo la diagonale della mano destra e quello sinistro lungo la diagonale opposta.
  - **Verifica Enantiomorfica 3D su `hand_world_landmarks`:** calcolare la normale 3D del palmo $\vec{n} = (\vec{w}_5 - \vec{w}_0) \times (\vec{w}_{17} - \vec{w}_0)$ e la posizione laterale/assiale del pollice ($\vec{w}_2, \vec{w}_4$). Quando la mano è di taglio o chiusa a pugno (`palm_clarity < 0.30`), forzare **`chirality_trust = 0.0`** così un punteggio neurale errato sul pugno non può mai forzare il lato sbagliato.

- [x] **0.4. *Anti-Teleport Parameter Guard* lato C++ (`CanvasAnimation.cpp` & `MiMOEyeServer.cpp`)** `[@AUDIO @HUB @LOGIC]`
  - **File:** [`CanvasAnimation.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/CanvasAnimation.cpp#L148-L210), [`MiMOEyeServer.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Networking/MiMOEyeServer.cpp).
  - **Filtro Anti-Salto Fisicamente Impossibile:** una mano umana reale non può teletrasportarsi di `> 35%` della larghezza schermo in `16 ms` (`> 20 screen-widths/s`). Se un valore `palmX / palmY` su uno slot attivo subisce una discontinuità istantanea oltre la soglia fisica in 1 singolo frame, applicare `2` frame di conferma prima di accettare una nuova origine lontana + **Slew Limiter musicale (`~20–25 ms`)** per impedire scalini o "botte" su filtri, pitch Theremin e riverberi.

- [x] **0.5. Controlli Musicali Anti-Scambio per il Performer (*Auto-Pin Lock*, Modalità *Zone Palco SX|DX* & Tasto `⇄ Swap Ora`)** `[@HUB @COMMS @HARDWARE]`
  - **File:** [`MiMOEyeServer.h`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Networking/MiMOEyeServer.h), [`MiMOEyeServer.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Networking/MiMOEyeServer.cpp), [`MiMOEyeDrawer.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/MiMOEyeDrawer.cpp), [`HardwareManager.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Devices/HardwareManager.cpp).
  - **Passaggio `handFilterMode` + `wiredHandsMask` in Shared Memory:** inviare nell'header `SHM` se l'utente è in `Solo DX`, `Solo SX` oppure ha cavi collegati sul Canvas **solo** ai pin `DX` (o solo `SX`). Se solo `DX` è richiesto/cablato e c'è 1 mano in scena (o `Solo DX` è esplicito), il worker gira con `num_hands=1` o forza l'aggancio allo slot attivo senza mai lasciar "morire" il controllo nello slot inutilizzato.
  - **Modalità `Zone Palco (SX | DX — Stile Theremin)` selezionabile in 1 click:** affiancare a `Anatomica Blindata` (default) la modalità spaziale `Zone Palco`: metà sinistra = `SX`, metà destra = `DX` con zona d'isteresi centrale `±4%` (una mano già agganciata può sconfinare leggermente oltre il centro senza scambiarsi). Ideale per live al buio o con due parametri indipendenti (es. Pitch a DX, Filtro a SX) con **0.00% matematico di scambio**.
  - **Tasto Rapido Live `⇄ Scambia DX/SX` (target `>= 44×44 px` nel Full Monitor + scorciatoia tastiera):** inverte istantaneamente la proprietà dei due slot agganciati in `< 1 ms` senza dover abbassare le mani.

---

## ⚡ BLOCCO 1 — Boost Immediato sul Motore Attuale (Taglio 50–65% Latenza, Vero 3D Metrico & Fix RTX)

- [x] **1.1. Fix Bug `Auto RTX` su `NvidiaMaxinePoseEngine` + Upgrade a `pose_landmarker_full.task`** `[@HARDWARE @COMMS]`
  - **Problema attuale:** in [`mediapipe_worker.py`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L3282) `use_maxine_pose = (backend_mode == 1) and has_maxine` ignora `backend_mode == 0` (`Auto RTX/GPU` in [`MiMOEyeServer.h`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Networking/MiMOEyeServer.h#L433)), lasciando spenta la RTX 3060 in modalità Auto! Inoltre `detect_pose` ([`mediapipe_worker.py#L2716`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L2716)) estrae solo `1` persona ignorando `n_boxes > 1`.
  - **Azione:** attivare Maxine automaticamente quando `backend_mode in (0, 1)` e `has_maxine == True`, estrarre tutte le `min(n_boxes, 3)` persone dai buffer `34 * 8` di Maxine, e sostituire il fallback CPU `pose_landmarker_lite.task` con `pose_landmarker_full.task` (`Apache-2.0`) per eliminare il tremolio su polsi e gomiti.

- [x] **1.2. Eliminazione del *Detector Thrashing* (`num_hands` e `num_poses` Dinamici)** `[@HARDWARE @LOGIC]`
  - **Problema attuale:** [`AdaptiveHandVideoDetector`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L2816) fissa `num_hands=4` e [`AdaptivePoseVideoDetector`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L2848) fissa `num_poses=2`. Quando 1 musicista suona con 2 mani (`2 < 4`), MediaPipe riesegue il pesante `PalmDetector` SSD full-frame **ad ogni singolo fotogramma**, triplicando la latenza CPU (`~6 ms → ~20 ms`) e facendo vibrare i landmark.
  - **Azione:** passare via flag `SHM` la modalità `socialMultiPersonActive` (`hw-gest-social` presente in canvas): usare `num_hands=1` (in `Solo DX`/`Solo SX`), `num_hands=2` (performer standard) e `num_hands=4` / `num_poses=2` **solo** quando `hw-gest-social` è attivo sul canvas.

- [x] **1.3. Passaggio alla Vera Geometria 3D Metrica (`hand_world_landmarks` nel Frame Locale del Palmo)** `[@HARDWARE @LOGIC]`
  - **Problema attuale:** [`_compute_hand_geometry`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L880-L925) e `classify_hand_poses` usano i landmark 2D proiettati (`hand_landmarks`) con moltiplicatori empirici su `z` (`* 0.4`, `zw=0.28`), che collassano per scorcio prospettico appena le dita puntano verso l'obiettivo.
  - **Azione:** usare `h_res.hand_world_landmarks` (coordinate 3D reali in metri fornite da MediaPipe) ruotate nella base ortonormale 3D locale del palmo ($\hat{e}_y = \text{norm}(\vec{w}_9 - \vec{w}_0)$, $\hat{e}_z = \text{norm}((\vec{w}_5 - \vec{w}_0) \times (\vec{w}_{17} - \vec{w}_0))$, $\hat{e}_x = \hat{e}_y \times \hat{e}_z$) per calcolare angoli articolari veri delle 5 dita, distanza 3D reale in centimetri dei 4 pinch (soglia fisica `~2.2 cm` on / `~3.2 cm` off), `tilt` 3D (Roll/Pitch/Yaw del palmo) e pose mano invarianti al 100% alla prospettiva. Mantenere `hand_landmarks` 2D solo per la posizione `(palmX, palmY)` nello schermo e per il disegno dello scheletro in overlay.

- [x] **1.4. Posa Rigida 3D della Testa via Matrice `4×4` PnP (`output_facial_transformation_matrixes=True`)** `[@HARDWARE @LOGIC]`
  - **Problema attuale:** [`create_face_detector`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L2889) disabilita `output_facial_transformation_matrixes` e [`extract_face_metrics`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L1185-L1187) stima il `head_pitch` da `chin_span`, cosicché aprire la bocca per cantare altera `head_pitch`.
  - **Azione:** abilitare `output_facial_transformation_matrixes=True` ed estrarre gli angoli di Eulero rigidi `(Roll, Pitch, Yaw)` direttamente dalla matrice di rotazione `3×3` del cranio (100% indipendenti da bocca, sorriso e sopracciglia).

- [x] **1.5. Fisica Reale d'Impatto per Percussioni Aeree (*Deceleration Zero-Crossing*) & Gesti "1-Shot" (`$P` / Cosine Embedding)** `[@LOGIC @AUDIO @HUB]`
  - **Colpi aerei a tempo musicale (stile *Aerodrums*):** `[x]` *(implementato in `GestureEngine.update` con decelerazione balistica `ay < -3.2` / arresto)* — in [`GestureEngine`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe/mediapipe_worker.py#L1745-L1755), sostituire la soglia a metà corsa `vy > 0.62` con un rilevatore balistico d'impatto: (1) armamento su velocità di discesa `vy > v_arm`, (2) **scatto sull'istante di frenata brusca (`ay = d(vy)/dt < -a_impact` o inversione di velocità sul piano virtuale)**, assegnando la `Velocity` MIDI proporzionale a `max(vy)` misurato nei `60 ms` precedenti l'impatto.
  - **Apprendimento Gesto Utente "1-Shot" (`MIT`/`BSD`):** permettere in Vision Studio di catturare una posa 3D del palmo (vettore normalizzato `21×3` nel frame del palmo → similarità coseno) o una traiettoria breve (`$P Point-Cloud Recognizer`) con un tasto *"Impara Gesto (2s)"* mappabile a un pin trigger custom.

---

## 🎥 BLOCCO 2 — Cattura Hardware Nativa Windows `60 FPS` Anti-Blur (`MediaFoundation` + UVC Fast-Shutter) & Dual-Stream Preview HD

- [x] **2.1. Nuovo Backend C++ `MimoMfCameraCapture` (`IMFSourceReader` Windows Media Foundation)** `[@HARDWARE]`
  - **Problema attuale:** [`juce_CameraDevice_windows.h`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/build/_deps/juce-src/modules/juce_video/native/juce_CameraDevice_windows.h#L523-L563) usa il vecchio DirectShow `SmartTee` (*Preview* pin con latenza di coda) e sceglie solo per `width * height`, agganciando `YUY2` non compresso a **10–15 FPS (max 30 FPS)** invece di `MJPG 60 FPS`.
  - **Azione:** creare `Source/Devices/MimoMfCameraCapture.h / .cpp` (API nativa Win32 `mfplat.lib`, `mfreadwrite.lib`, `mfuuid.lib`, licenza OS nativa, con fallback su `juce::CameraDevice` per massima compatibilità):
    - Enumerare tutti gli `IMFMediaType` nativi della webcam/Camo e classificarli con funzione di punteggio esplicita: **priorità `60 FPS` (`>= 50 FPS`) → formato `MFVideoFormat_NV12` / `MFVideoFormat_MJPG` → risoluzione `1280×720` o `640×480` → `30 FPS MJPG/NV12` → `YUY2` solo come ultima risorsa**.
    - Lettura a bassissima latenza (`MF_LOW_LATENCY = TRUE`) con timestamp hardware `LONGLONG llTimeStamp` (unità `100 ns`) passato fino al filtro di Kalman.

- [x] **2.2. Controllo Hardware Otturatore UVC (*Fast-Shutter Anti-Motion-Blur*)** `[@HARDWARE @HUB]`
  - **Problema attuale:** al chiuso o sul palco, il driver UVC attiva `Auto-Exposure Priority` (*Compensazione Luce Bassa*), portando l'otturatore a `1/15s` (`66 ms`): dimezza gli FPS reali a 15 e trasforma ogni gesto veloce in una scia sfocata illeggibile dall'AI.
  - **Azione:** interrogare `IAMCameraControl` e `IAMVideoProcAmp` sul `IMFMediaSource` della webcam:
    - Disattivare automaticamente `KSPROPERTY_CAMERACONTROL_AUTO_EXPOSURE_PRIORITY` (`0` = mantieni FPS costanti anche con poca luce).
    - Aggiungere nel pannello *Luce & Ottica AI* ([`MiMOEyeDrawer.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/MiMOEyeDrawer.cpp)) lo switch **`⚡ Otturatore Rapido Anti-Scia (Fast Shutter)`** che blocca l'esposizione hardware su `-6 / -5` (`~8–16 ms`) alzando automaticamente `IAMVideoProcAmp` Gain + il Gamma/CLAHE LUT del pre-processore AI.

- [x] **2.3. Architettura *Dual-Stream* (Preview HD Nativa Nitida vs Buffer AI Leggero)** `[@HUB @HARDWARE]`
  - **Problema attuale:** [`HardwareManager::processWebcamImage`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Devices/HardwareManager.cpp#L23-L55) riduce subito l'immagine a `480p`/`640p` con `Graphics::lowResamplingQuality` e mostra quella copia sgranata anche nel monitor Fullscreen e nei moduli Visual.
  - **Azione:** mantenere il frame nativo HD (`1280×720` o `1920×1080` da Camo/Webcam) per il rendering UI / Full Monitor / `VisualCameraInput` (con upload texture OpenGL/SIMD fluido) e generare in parallelo via downsample SIMD/box-filter veloce il buffer `640×360` / `640×480` RGB destinato alla Shared Memory AI.

---

## 🔄 BLOCCO 3 — Trasporto Binario `Seqlock` Zero-JSON, Tracking Ibrido Optical Flow (`PyrLK`) & Interpolazione 60–144 Hz / Audio-Rate

- [x] **3.1. Protocollo Binario Fisso `MimoVisionBinaryPacket` (`Seqlock`, Zero-JSON, Zero Allocazioni)** `[@COMMS @HARDWARE]`
  - **Problema attuale:** ad ogni frame Python serializza ~15–20 KB di JSON (`json.dumps`) e C++ esegue `juce::JSON::parse` ([`MiMOEyeServer.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Networking/MiMOEyeServer.cpp#L1089)) facendo centinaia di allocazioni heap al secondo; in ingresso [`pushVideoFrameForAnalysis`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Networking/MiMOEyeServer.cpp#L755-L767) copia i pixel con un doppio `for` scalare C++.
  - **Azione:**
    - Definire una `struct` binaria allineata (`#pragma pack(push, 1)` in C++ ↔ `ctypes.Structure` / `struct.pack_into` in Python, `magic = "MIRB"`, `~1.6 KB` fissi) in `MiMO_Vision_ResSHM` protetta da **Seqlock atomico** (`seq` dispari durante scrittura, pari a fine scrittura): tempo di lettura C++ `< 0.002 ms`, **zero `juce::JSON::parse`, zero allocazioni heap**. Mantenere il JSON solo come fallback diagnostico/HTTP legacy.
    - Sostituire il doppio ciclo `for` in `pushVideoFrameForAnalysis` con conversione SIMD/riga contigua (`BGRX/RGB24 → RGB24` in `< 0.15 ms`).

- [x] **3.2. Fusione Ibrida *Neural Keypoints + Sub-Pixel Optical Flow* (`cv2.calcOpticalFlowPyrLK`)** `[@HARDWARE @LOGIC]`
  - **Tecnologia (stile *Ultraleap* / *Apple Vision*, OpenCV `Apache-2.0`):** affiancare ai 21 landmark neurali un tracker piramidale sparso di **Lucas-Kanade (`calcOpticalFlowPyrLK`, finestra `15×15`, 2 livelli piramidali, `< 0.3 ms`)** sui 5 polpastrelli (`4, 8, 12, 16, 20`) e sul nodo centrale del palmo:
    - Nei micro-movimenti lenti (vibrato continuo Theremin/Filtro) usa lo spostamento ottico sub-pixel reale (zero jitter di quantizzazione della rete neurale senza dover indurire il filtro passa-basso).
    - Negli scatti veloci mantiene agganciata la punta delle dita anche se la rete neurale perde confidenza per 1–2 frame.

- [x] **3.3. Interpolazione Sub-Frame Timestamp-Synced (UI 60–144 Hz + Motore Audio 48 kHz)** `[@AUDIO @HUB]`
  - **Problema attuale:** [`MainComponent.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/MainComponent.cpp#L506-L536) legge i valori grezzi dell'ultimo pacchetto arrivato in modo asincrono rispetto al refresh monitor (e aggiorna i nodi visual solo ogni `frameCounter % 3`, ~20 FPS), creando micro-gradini visivi e sonori.
  - **Azione:**
    - Includere nel pacchetto binario posizione + vettore velocità istantanea `(x, y, z, vx, vy, vz)` + `captureTimestampUs`.
    - Nel loop UI (`60–120 Hz`), valutare l'**interpolazione/estrapolazione cinematica Hermite clampata (`max +16 ms`)** al timestamp esatto del VSync e portare il repaint dello scheletro/nodi visual attivi a **60 FPS pieni**.
    - Nel callback DSP (`AudioEngine`), applicare **One-Pole Audio-Rate Smoother (`5–8 ms` tau)** sui parametri continui pilotati dalla camera per zero zipper-noise su filtri e oscillatori.

---

## 🚀 BLOCCO 4 — Motore GPU Universale Next-Gen (`ONNX Runtime DirectML / TensorRT` + `RTMW WholeBody` & C++ Nativo In-Process)

- [x] **4.1. Backend GPU Universale Windows con `ONNX Runtime` (`DirectML` + `CUDA/TensorRT`, Licenza `MIT`)** `[@HARDWARE @DEVOPS]`
  - **Perché cambia tutto:** su Windows il pacchetto Python `mediapipe` non supporta la GPU per Hands e Face. Con **`ONNX Runtime` + `DmlExecutionProvider` (DirectX 12)** sfruttiamo nativamente **qualsiasi GPU Windows** (NVIDIA RTX 3060, AMD Radeon, Intel Arc/Iris) senza richiedere 3 GB di toolkit CUDA agli utenti finali, scendendo da `18–25 ms` CPU a **`2.5–4.5 ms` GPU (`>120 FPS`)** e liberando la CPU per l'audio VST3/DSP.
  - **Espansione Maxine RTX opzionale:** dove sono presenti le DLL NVIDIA Maxine AR, abilitare anche `nvARLandmarkDetection` / `nvARExpressionEstimation` per Face 3D su Tensor Cores in `< 1.5 ms`.

- [x] **4.2. Modello Unificato `RTMW / RTMPose WholeBody` (`Apache-2.0`, 133 Keypoint Simultanei Corpo + Mani + Volto)** `[@HARDWARE @LOGIC @DATA]`
  - **Tecnologia (`OpenMMLab RTMPose / rtmlib`, `Apache-2.0`):** eseguire su ONNX Runtime GPU il modello **WholeBody a 133 keypoint** (checkpoint commercial-safe addestrati su COCO-WholeBody) + modelli ONNX `hand_landmark_full` ad alta risoluzione:
    - Predice in **un'unica rete neurale coerente** Busto, Braccia, Polsi, **21×2 Landmark Mani** e Volto.
    - **Impatto sullo scambio mani:** poiché i 21 punti della Mano Destra e della Mano Sinistra nascono direttamente come estensione topologica del braccio destro e del braccio sinistro nella stessa mappa SimCC, **lo scambio `DX ↔ SX` viene eliminato alla radice nel tensore stesso della rete**.

- [x] **4.3. Migrazione Finale 100% C++ Nativa dentro `MiMOHub.exe` (Zero Python Esterno)** `[@HARDWARE @AUDIO @DEVOPS]`
  - **File:** [`CMakeLists.txt`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/CMakeLists.txt#L8) (`MIMO_ENABLE_ONNX = ON`), nuovo modulo `Source/Vision/MimoNativeOnnxVisionEngine.h / .cpp`.
  - **Azione:** collegare direttamente la C/C++ API ufficiale di `onnxruntime-win-x64-gpu / directml` (`MIT`) dentro un thread C++ real-time dedicato di `MiMOHub.exe` che legge direttamente i frame da `MimoMfCameraCapture` in memoria condivisa in-process (o texture D3D12 diretta sulla GPU):
    - **Zero `python.exe` esterno**, zero `eye_env`, zero IPC tra processi, avvio istantaneo in **`< 120 ms`**, nessun processo orfano e pacchetto installer singolo ultra-pulito per la distribuzione commerciale di MiMO.

---

## 🎨 BLOCCO 5 — UX, Diagnostica Onesta & Separazione *Setup vs Performance Mode* (`UX_SYSTEM.md` — Profilo B)

- [x] **5.1. Semaforo Hardware Intelligente ("Cosa succede + Perché + 1-Click Fix")** `[@HUB]`
  - **File:** [`MiMOEyeDrawer.cpp`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/MiMOEyeDrawer.cpp).
  - Rilevare e comunicare in linguaggio umano (zero gergo oscuro, secondo `UX_SYSTEM.md` Livello 0.8) i veri freni hardware:
    - Se FPS reali camera `< 24` con luminanza bassa: mostrare banner inline non bloccante *"⚠️ La webcam sta rallentando a 15 FPS per l'esposizione automatica al buio → [⚡ Attiva 60 FPS Fast-Shutter]"*.
    - Mostrare pillola chiara di accelerazione e sicurezza: `⚡ GPU DirectML/RTX (3.4 ms • 60 FPS)` + badge `🔒 Lock DX/SX Blindato` (con colore + icona + testo, contrasto `>= 4.5:1`).

- [x] **5.2. Ergonomia Live *Performance Mode* vs *Setup Mode* & Crediti Licenze** `[@HUB @DATA]`
  - In *Performance Mode* (card su Canvas e Monitor Espanso Live): controlli grandi **`>= 44×44 px`** con distanza `>= 8–12 px` (`⇄ Scambia DX/SX`, `🔒 Zona Theremin | Anatomico`, `⚡ Fast-Shutter`, `Freeze/Hold`), **zero dialog bloccanti** durante l'esecuzione musicale.
  - Aggiornare [`THIRD_PARTY_CREDITS.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/THIRD_PARTY_CREDITS.md) con le attribuzioni esatte (`ONNX Runtime — MIT`, `MediaPipe Models — Apache-2.0`, `RTMPose/rtmlib — Apache-2.0`).

---

## 📅 Ordine Consigliato di Implementazione (5 Sprint Incrementali)

1. **Sprint 1 (Emergenza Musicale — 1 giorno):** **Blocco 0** (*Zero-Swap Blindato a 5 livelli* + Modalità *Zone Palco Theremin* + *Anti-Teleport Guard*) + **Blocco 1.1–1.4** (Fix `Auto RTX`, `num_hands` dinamico, `hand_world_landmarks` 3D metrici, Matrice `4×4` Viso). Risolve **subito** gli scambi di mano e dimezza la latenza senza ancora cambiare stack.
2. **Sprint 2 (Hardware 60 FPS & Nitidezza HD):** **Blocco 2** (`MimoMfCameraCapture` MediaFoundation `MJPG/NV12 60 FPS` + UVC Fast-Shutter anti-blur + Preview HD nativa) + **Blocco 5.1** (Diagnostica intelligente).
3. **Sprint 3 (Fluidità Analogica Zero-Lag):** **Blocco 3** (Pacchetto binario `Seqlock` zero-JSON + Optical Flow `PyrLK` sub-pixel sui polpastrelli + Interpolazione Hermite UI 60 FPS / Slew Audio 48 kHz) + **Blocco 1.5** (Fisica d'impatto percussiva & 1-Shot Gesture).
4. **Sprint 4 (Salto su GPU Universale >120 FPS):** **Blocco 4.1–4.2** (`ONNX Runtime DirectML / TensorRT` + `RTMW WholeBody 133-Keypoints`).
5. **Sprint 5 (Consolidamento Prodotto Standalone):** **Blocco 4.3 & 5.2** (Motore Vision 100% C++ nativo dentro `MiMOHub.exe` senza Python esterno + audit finale licenze e UX Live).

---

## ✅ Criteri di Verifica Oggettivi (Benchmark Pre / Post)

| Test di Accettazione | Stato Attuale | Obiettivo Post-Upgrade |
| :--- | :--- | :--- |
| **Test Anti-Swap Mani (3 min continui):** Mano DX ferma su filtro, Mano SX che passa davanti/dietro 20 volte, pugni chiusi, rotazione palmo/dorso, uscita e rientro al centro schermo | Scambi frequenti & spike improvvisi su filtro/pitch | **`0` scambi `DX ↔ SX` e `0` spike di parametro** |
| **Framerate Cattura Webcam** (anche stanza poco illuminata con *Fast-Shutter*) | `15–30 FPS YUY2` + scia motion blur | **`60 FPS` stabili `MJPG/NV12`**, nitidezza alta |
| **Latenza Inferenza End-to-End** | `~20–35 ms` CPU + `juce::JSON::parse` | **`< 4.5 ms` GPU + `< 0.005 ms` Seqlock binario** |
| **Invarianza 3D Pinch / Flessione** (frontale vs profilo 60° vs verso obiettivo) | Variazione elevata per scorcio 2D | Variazione distanza metrica 3D **`< 8%`**, zero falsi trigger |
