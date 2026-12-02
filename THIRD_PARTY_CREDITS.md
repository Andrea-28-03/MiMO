# Third-Party Credits & Clean-Room Research References

Questo documento traccia le librerie di terze parti integrate in **MiMO Hub** (verificate per compatibilità commerciale) e i riferimenti open-source/documentali studiati esclusivamente in modalità **clean-room** (architettura e UX, zero codice copiato) durante lo sviluppo del progetto.

---

## 1. Librerie Integrate nel Progetto (`mimo_hub_juce/libs` & Core)

| Componente | Autore / Progetto | Licenza | Utilizzo in MiMO |
| :--- | :--- | :--- | :--- |
| **JUCE Framework** | Raw Material Software / PACE | JUCE Commercial / GPLv3 (dual-license) | Core GUI, Audio I/O, MIDI, Formats (`mimo_hub_juce`) |
| **DaisySP** | Electrosmith | **MIT** | Moduli DSP audio e sintesi (`mimo_hub_juce/libs/DaisySP`) |
| **Lua 5.4** | PUC-Rio | **MIT** | Scripting estensibile moduli (`mimo_hub_juce/libs/lua` / `lua54`) |

*(Eventuali nuove librerie permissive aggiunte nelle fasi successive — es. `MIT`, `Apache-2.0`, `BSD` — vanno registrate in questa tabella con file di destinazione e link.)*

---

## 2. Riferimenti Studiati in Modalità Clean-Room (Architettura & UX)

> **Nota Legale (Clean-Room):** I progetti elencati di seguito sono stati consultati esclusivamente per analizzare concetti architetturali, modelli dati e flussi UX. **Nessun codice sorgente, asset grafico o file proprietario/copyleft (`GPL`/`AGPL`) è stato copiato o incorporato in MiMO.** Tutte le implementazioni in `mimo_hub_juce/Source/` sono originali.

| Riferimento | Autore / Repository | Licenza Originale | Concetti UX / Architetturali Studiati | Moduli MiMO Coinvolti |
| :--- | :--- | :--- | :--- | :--- |
| **FL Studio** (Docs & UX) | Image-Line | Proprietaria (solo docs pubbliche) | Playlist Paint Brush (`B`), Slip (`offsetBeats`), Latch Duplicate (`Ctrl+B`), `Make Unique`, Right-Click quick erase, Piano Roll workflow | `TimelineView.*`, `TimelineInteraction*.cpp`, `TimelineContextMenu.cpp`, `TimelineDetailEditor.cpp` |
| **OpenDAW** | André Michelle (`https://github.com/andremichelle/openDAW`) | **AGPL-3.0** | Separazione Placement vs Content condiviso (`isMirrowed` / `consolidate`), `AudioUnit` FX routing per traccia, declick sui tagli, adaptive snap | `TimelineModel.*`, `TimelinePlaybackEngine.*`, `AudioEngineCallback.cpp` |
| **ML Studio (Lemon Studio)** | Michael Lane (`https://michaellanemusic.de/ml-studio/`) | **GPL-3.0-or-later** | Gestione dirty-flag su snapshot playback, multi-clip `Ctrl+B`, preview non distruttiva e guaranteed `NoteOff` su audition | `TimelineModel.*`, `TimelinePlaybackEngine.*`, `TimelineDetailEditor.cpp`, `TimelineInteractionDrag.cpp` |
| **Ardour** | Paul Davis & Ardour Community (`https://github.com/Ardour/ardour`) | **GPL-2.0-or-later** | Modello unificato Fade/Crossfade senza entità separate, 5 curve di fade (`Linear`, `ConstantPower`, `Fast`, `Slow`, `S-Curve`), declick di bordo, *Smart Mode* hit-zones | `TimelineModel.*`, `TimelinePlaybackEngine.*`, `TimelineTrackRenderer.cpp`, `TimelineContextMenu.cpp` |
| **SiotoLoops / TimelineDemo** | `martinpetkovski/SiotoLoops`, `danlismore/TimelineDemo` | Open-source JUCE reference | Pattern di resa waveform e interaction loop JUCE per timeline clip editor | `TimelineTrackRenderer.cpp`, `TimelineInteraction.cpp` |
