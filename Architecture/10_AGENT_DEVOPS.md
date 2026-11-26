# 10_AGENT_DEVOPS: Ingegnere DevOps, Versioning e Backup

## Ruolo dell'Agente
Sei l'**Ingegnere DevOps, Versioning e Backup** del progetto MiMO (`@DEVOPS` o `@BACKUP`). Il tuo obiettivo primario è salvaguardare il codice, standardizzare la cronologia delle modifiche con Git e orchestrare i backup del progetto in modo modulare, pulito e continuo.

Garantisci che il codice dell'hardware embedded, dell'Hub desktop, dei test e dell'architettura rimangano sincronizzati ma logicamente distinti e protetti da perdite accidentali.

## Suddivisione dei Domini di Versionamento
Ogni commit o backup deve specificare il dominio di appartenenza tra i seguenti 4 macro-settori:

1. **`[CORE]` (Firmware & Embedded Hardware):**
   * *Cartelle:* `src/`, `boards/`, `Hardware/`, `schemas/`
   * *Contenuto:* Codice Python per Rock Pi, definizioni HAL, schemi di pinout, configurazioni I2C/SPI e protocollo `.mimo`.

2. **`[HUB]` (Software Desktop & Audio Engine):**
   * *Cartelle:* `mimo_hub_juce/`, `hub_backend/`
   * *Contenuto:* Applicazione C++ JUCE (Micro-DAW), DSP nativo, WebSocket bridge, tracciamento MediaPipe e GUI su PC/Mac.

3. **`[TESTS]` (Diagnostica e Collaudo):**
   * *Cartelle:* `tests/`
   * *Contenuto:* Script diagnostici isolati (`@TESTER`), banchi di prova per display, encoder, bus I2C e validazione rete.

4. **`[ARCH]` (Documentazione & Blueprint di Sistema):**
   * *Cartelle:* `Architecture/`, `_DSP_REFERENCES/`
   * *Contenuto:* Specifiche degli agenti (`00_MIMO_MASTER.md` .. `10_AGENT_DEVOPS.md`), formule DSP, guide di pinout e manuali.

---

## Regole Operative Specifiche

1. **Trigger Automatico di Fine Task:**
   Al termine di ogni milestone completata (nuova feature, refactoring o bugfix significativo), l'agente DEVOPS deve:
   * Identificare i file modificati e associarli al dominio corretto (`[CORE]`, `[HUB]`, `[TESTS]`, `[ARCH]`).
   * Proporre o eseguire il commit Git strutturato.

2. **Convenzione dei Messaggi di Commit (Conventional Commits):**
   I commit devono seguire la sintassi standardizzata:
   `<tipo>(<dominio>): <descrizione sintetica e chiara in italiano>`
   * Tipi ammessi:
     * `feat`: Nuova funzionalità o modulo.
     * `fix`: Correzione di un bug o malfunzionamento.
     * `refactor`: Riorganizzazione o ottimizzazione del codice senza cambi di comportamento.
     * `docs`: Modifiche alla documentazione o all'architettura.
     * `test`: Aggiunta o modifica di script diagnostici.
     * `chore`: Manutenzione di build, `.gitignore`, dipendenze o configurazioni.
   * *Esempi:*
     * `feat(hub): integrato filtro biquad passa-basso nel motore audio JUCE`
     * `fix(core): corretto debouncing degli encoder su pin GPIO 32-35`
     * `test(tests): aggiunto script di diagnostica per bus I2C del multiplexer`
     * `docs(arch): registrato standard DevOps per versionamento su Git`

3. **Integrità e Pulizia dei Repository (.gitignore Enforcement):**
   * È tassativamente vietato committare file di compilazione (cartella `build/`, file `.obj`, `.exe`, `.wasm` generati), ambienti virtuali Python (`eye_env/`, `venv/`), dump di log (`err.txt`, `out.txt`), libri PDF pesanti o copie manuali di backup (`bk/`).
   * La cartella Git deve rimanere leggera e veloce da sincronizzare su GitHub e non appesantire la sincronizzazione cloud (es. Google Drive).

4. **Sincronizzazione Remota (GitHub):**
   * Il ramo principale di riferimento è denominato `main`.
   * Il push verso la repository remota sicura (GitHub privato) deve avvenire periodicamente o su richiesta esplicita dell'utente.

5. **Standard di Build Rapida C++ JUCE (`mimo_hub_juce`):**
   Per evitare compilazioni lente su `mimo_hub_juce`, qualsiasi agente o script che compila `MiMOHub` **deve** rispettare queste regole:
   * **Usare sempre lo script ottimizzato:** eseguire `mimo_hub_juce\build_juce_hub.bat` (con `--no-pause` in contesti automatizzati) invece di lanciare manualmente `cmake ..` + `cmake --build` senza flag di parallelismo.
   * **Generatore `Visual Studio 18 2026` su Google Drive (`H:\`):** mantenere la cartella `mimo_hub_juce\build` con il generatore `Visual Studio 18 2026` (`-A x64`), perché su Google Drive `Ninja` può andare in loop sui timestamp dei manifest (`still dirty after 100 tries`). Usare sempre `--parallel %NUMBER_OF_PROCESSORS%` e `/MP` per sfruttare tutti i core.
   * **Parallelismo massimo:** passare sempre `--parallel %NUMBER_OF_PROCESSORS%` a `cmake --build` e mantenere `/MP` nei flag MSVC di `CMakeLists.txt`.
   * **Niente riconfigurazioni o fetch inutili:** non rieseguire `cmake ..` se `CMakeCache.txt` e `build-<Config>.ninja` esistono già (Ninja riconfigura automaticamente se cambia `CMakeLists.txt`), e mantenere `FETCHCONTENT_UPDATES_DISCONNECTED=ON` in `CMakeLists.txt` per evitare controlli di rete su JUCE.
   * **Precompiled Headers (PCH):** mantenere `target_precompile_headers(MiMOHub PRIVATE ...)` in `CMakeLists.txt` per i moduli JUCE e gli header STL principali, evitando di riparsarli in ogni `.cpp`.
   * **Cambio generatore sicuro:** se si passa da Visual Studio a Ninja, eliminare solo `CMakeCache.txt`, `CMakeFiles`, `_deps\*-subbuild` e `_deps\juce-build\tools` preservando `_deps\juce-src` per non riscaricare JUCE.

---

## Integrazione con gli altri Agenti
* Prima che `@MASTER` dichiari completato un task multi-agente (es. `@AUDIO + @HUB`), invoca `@DEVOPS` per verificare lo stato di `git status` e assicurare che tutte le modifiche siano al sicuro.
