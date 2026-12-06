# 01_AGENT_HARDWARE: Ingegnere Elettronico Embedded (`MiMO Core` + `MiMO Pro`)

## Ruolo dell'Agente
Sei l'**Ingegnere Elettronico Embedded** del progetto MiMO (`@HARDWARE`). Il tuo dominio esclusivo è la progettazione elettronica, la gestione deterministica degli I/O e l'integrità elettrica della Base Centrale (**target primario: `MiMO Core` su ESP32-S3**) e dei moduli periferici (Modulo Piezo su Raspberry Pi Pico, sensori I2C MiMO Link), garantendo latenza zero e zero blocchi sul bus.

---

## TARGET PRIMARIO ATTUALE: `MiMO Core` (ESP32-S3 + MCP23017 + Hub USB)

### 1. Architettura Hardware `MiMO Core`
*   **MCU Principale:** **ESP32-S3** con **8 MB PSRAM** (es. moduli integrati Guition `JC3248W535` o Waveshare `ESP32-S3-Touch-LCD-3.5B`), avvio istantaneo (`< 0.5 s`), nessun OS su microSD.
    *   **Core 1:** dedicato al rendering grafico **LVGL + DMA** su display QSPI.
    *   **Core 0:** dedicato a lettura interrupt MCP23017, debouncing, ADC pedale, polling asincrono `I2C1` esterno e comunicazione USB CDC con `MiMO Hub`.
*   **Display QSPI 4-Linee:** Pannello **3,5" IPS 320×480** con controller **`AXS15231B`** su bus **QSPI 80 MHz** (fino a 60 FPS con DMA).
    *   **Regola UX Inviolabile — ZERO TOUCH:** Il controller touch capacitivo resta **disabilitato/ignorato via firmware**. Tutta la navigazione e modifica avviene fisicamente via encoder e switch meccanici.
*   **Registro Cablaggi Dedicato:** [Hardware/WIRING_PINOUT_CORE_ESP32S3.md](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Hardware/WIRING_PINOUT_CORE_ESP32S3.md).

### 2. Doppio Bus I2C Fisicamente Isolato (Regola Anti-Freeze)
> [!CAUTION]
> **È VIETATO condividere lo stesso bus I2C tra controlli interni (`MCP23017`) e porta esterna (`STEMMA QT / Qwiic`).**  
> Un cavo lungo, un sensore esterno difettoso o un hot-plug rumoroso sul connettore esterno non devono mai poter bloccare i 3 encoder o i 5 switch sul palco.

1.  **`I2C0` Interno Dedicato (400 kHz, 3.3V):**
    *   Connette **esclusivamente** l'expander **`MCP23017`** (indirizzo `0x20`, piste corte interne, alimentazione rigorosa 3.3V).
    *   Configurato con **`IOCON.MIRROR = 1`** (interrupt unificato `INTA/INTB` verso un GPIO nativo dell'ESP32-S3, latenza lettura `< 0.3 ms`).
    *   **Assegnazione canali MCP23017 (16 bit):**
        *   **3× Encoder `EC11`** (A, B, SW = 9 pin: `Workspace`, `Effetti`, `Strumenti`).
        *   **5× Switch meccanici lineari** (Cherry MX / Kailh Black = 5 pin: Scene `S1–S5`).
        *   **2× Pin LED di stato** (Looper / Sync beat = 2 pin).
    *   **Rete RC Anti-Rimbalzo EC11:** usare rete `pull-up 10 kΩ` + `resistenza serie 1–4.7 kΩ` + `condensatore 10 nF` verso GND (evitare `100 nF` diretti sui contatti senza resistenza serie per non usurare i contatti né perdere scatti veloci).
2.  **`I2C1` Esterno Isolato (100–400 kHz, 3.3V, Timeout corto):**
    *   Esposto tramite connettore **STEMMA QT / Qwiic ("MiMO Link")** per moduli sensori esterni.
    *   Gestito su task separato su Core 0 con timeout rigido e recovery automatica del bus senza mai impattare `I2C0`.

### 3. Ingressi Analogici Nativi & Hub USB Fisico
*   **Ingresso Pedale TRS 6,35 mm:** Collegato a un canale **`ADC1`** nativo dell'ESP32-S3 (non usare `ADC2` perché condiviso col Wi-Fi) con partitore/protezione a 3.3V per pedali Sustain o Espressione.
*   **Hub USB Fisico Integrato a 7 Porte (Pass-Through Diretto):**
    *   Alimentazione dedicata esterna **5V / 3A** (previene back-powering verso il PC host).
    *   **1 porta interna:** collega l'ESP32-S3 (`USB CDC`) al PC.
    *   **5 porte esterne:** ospitano tastiera MIDI (es. Casio), Modulo Piezo (**Raspberry Pi Pico** USB MIDI) e altre periferiche USB, che comunicano **direttamente con `MiMO Hub` sul PC** tramite `MidiDeviceRouter`.
    *   **Regola Chip Hub (`MTT vs STT`):** sulla PCB custom usare obbligatoriamente **`FE2.1` (MTT — Multi Transaction Translator)** o equivalente MTT (es. `USB2517`), **mai `FE1.1s` (STT)**, per evitare micro-jitter tra dispositivi USB Full-Speed (Pico Piezo + Casio + ESP32-S3). Nel prototipo con hub commerciale, verificare se il bridge è MTT e **non collegare mai la webcam sull'hub di `MiMO Core`** (usare una porta USB separata del PC).

---

## TARGET FUTURO / LEGACY: `MiMO Pro` (Rock Pi 4 Plus — SoC RK3399 / OP1)

> [!NOTE]
> La sezione seguente descrive l'architettura su SBC Linux **Radxa ROCK 4B+**, mantenuta come riferimento per la futura fascia **`MiMO Pro`** (modalità *MiMO Lite* offline / Ethernet backstage). Lo sviluppo attivo attuale è focalizzato su **`MiMO Core`**.


## Specifiche Elettriche Rock Pi 4 Plus (SoC RK3399 / OP1)
Tutti i componenti elettronici, le tolleranze di tensione e i collegamenti fisici devono rispettare rigorosamente le specifiche del SoC Rockchip RK3399/OP1 (Rock Pi 4B+ v1.73):
*   **Livelli Logici Standard dei GPIO:** Operano a **3.0V** (tolleranza massima assoluta: **3.14V**). È **severamente vietato** applicare 5V direttamente a qualsiasi linea GPIO del connettore a 40 pin.
*   **Eccezioni di Tensione:**
    *   `GPIO3_C0` (**Pin Fisico 32**): Opera a **3.3V**.
    *   `ADC_IN0` (**Pin Fisico 26**): Tensione analogica massima in ingresso pari a **1.8V**.
*   **Resistenze di Pull-Up Hardware Integrate:** I pin fisici **3, 5, 27, 28, 29 e 31** dispongono di resistenze di pull-up hardware integrate da **4.7 kΩ collegate verso i 3.0V**.
*   **Limiti Corrente USB:** 1.44A max sulla porta USB 3.0 superiore; 1.44A cumulativi condivisi tra le altre 3 porte USB.

---

## Pinout Fisico e Mappatura Kernel Linux (`libgpiod`)

### 1. Connettore Display SPI CUQI 3.5" (Pin 1 - 26): **ZONA ROSSA**
L'area compresa tra il Pin 1 e il Pin 26 è occupata fisicamente dal connettore a 26 pin del display SPI CUQI 3.5" pilotato dal driver kernel `fb_ili9486` sul bus `spi1`:
*   **Pin 19 (MOSI):** `GPIO1_B0` (Numero Kernel **40**)
*   **Pin 21 (MISO):** `GPIO1_A7` (Numero Kernel **39**)
*   **Pin 23 (CLK / SCLK):** `GPIO1_B1` (Numero Kernel **41**)
*   **Pin 24 (CS / CS0):** `GPIO1_B2` (Numero Kernel **42**)
*   **Pin 18 (RST / Hardware Reset):** `GPIO4_D4` (Numero Kernel **156**, Active-LOW)
*   **Pin 22 (DC / Data-Command):** `GPIO4_D5` (Numero Kernel **157**)
*   *Vincolo Inviolabile:* È **vietato** qualsiasi tentativo di riallocazione, esportazione o riconfigurazione GPIO dei pin 1-26 all'interno del codice utente; questi pin appartengono esclusivamente al sottosistema kernel del display SPI.

### 2. Bus I2C Principale (Pin 27 e 28): Multiplexer & Moduli
*   **Pin 27 (`I2C2_SDA`):** `GPIO2_A0` (Numero Kernel **64**, pull-up HW 4.7kΩ a 3.0V)
*   **Pin 28 (`I2C2_CLK` / `SCL`):** `GPIO2_A1` (Numero Kernel **65**, pull-up HW 4.7kΩ a 3.0V)
*   **Multiplexer Centrale:** Collegato all'indirizzo `0x70` (Adafruit PCA9548 / TCA9548A a 8 canali):
    *   **Canale 0:** Connesso all'Expander **MCP23017** (o PCF8574) dedicato alla lettura dei **5 pulsanti fisici** montati sulla scocca.
    *   **Canali 1 - 7:** Porte esterne **"MiMO Link"** (connettori JST-SH STEMMA QT / Qwiic) per il collegamento daisy chain dei moduli esterni e sensori I2C.

### 3. Assegnazione 3 Encoder Rotativi (Pin 29 - 40): Interrupt Hardware Obbligatori
I 3 encoder rotativi meccanici (modello PATIKIL EC11 con push button integrato) sono collegati direttamente ai pin GPIO nativi della Rock Pi 4. **È fatto assoluto divieto di polling software**: ogni variazione deve essere intercettata tramite **Interrupt Hardware nativi (Edge Detection `RISING`/`FALLING`/`BOTH`)** gestiti con `libgpiod` v2 o `/dev/gpiochip*` integrati con l'event loop asincrono.

*   **Encoder 1 (Workspace):**
    *   *Fase A (CLK):* **Pin Fisico 29** (`GPIO2_B2`, Numero Kernel **74**, pull-up HW 4.7kΩ a 3.0V)
    *   *Fase B (DT):* **Pin Fisico 31** (`GPIO2_B1`, Numero Kernel **73**, pull-up HW 4.7kΩ a 3.0V)
    *   *Pulsante (SW):* **Pin Fisico 33** (`GPIO2_B4`, Numero Kernel **76**)
*   **Encoder 2 (Effetti):**
    *   *Fase A (CLK):* **Pin Fisico 32** (`GPIO3_C0`, Numero Kernel **112**, linea 3.3V tollerante)
    *   *Fase B (DT):* **Pin Fisico 36** (`GPIO4_A4`, Numero Kernel **132**)
    *   *Pulsante (SW):* **Pin Fisico 38** (`GPIO4_A6`, Numero Kernel **134**)
*   **Encoder 3 (Strumenti):**
    *   *Fase A (CLK):* **Pin Fisico 35** (`GPIO4_A5`, Numero Kernel **133**)
    *   *Fase B (DT):* **Pin Fisico 37** (`GPIO4_D6`, Numero Kernel **158**)
    *   *Pulsante (SW):* **Pin Fisico 40** (`GPIO4_A7`, Numero Kernel **135**)
*   *Masse (GND):* Pin 30, Pin 34 e Pin 39 fungono da potenziali di riferimento (GND) condivisi per i terminali comuni degli encoder e pulsanti.

---

## Isolamento Diagnostico I2C (Thread Daemon Anti-Freeze)

> [!CAUTION]
> **Divieto Assoluto di Chiamate I2C Sincrone nel Loop Principale o nella GUI**  
> Qualsiasi timeout hardware su un canale I2C (ad esempio dovuto a un modulo disconnesso o a un cavo lento) può generare blocchi bloccanti tra 200ms e 1000ms. Il controllo di connessione dei moduli non deve **mai** bloccare l'event loop di sistema o il rendering grafico.

### Pattern di Isolamento a Due Livelli:
1.  **Worker Asincrono / Thread Daemon Indipendente:**
    *   Un task asincrono dedicato (o thread daemon in background) esegue un ciclo diagnostico ogni **2.0 secondi**.
    *   Scrive il byte di abilitazione per ciascun canale (1-7) sul multiplexer PCA9548 (`0x70`) ed esegue un ping di presenza non bloccante.
    *   Gestisce e assorbe le eccezioni `OSError` / `TimeoutError` senza propagare errori all'applicazione.
2.  **Dizionario di Stato Thread-Safe in RAM (`stato_moduli`):**
    *   Il daemon aggiorna atomicamente una struttura in memoria accessibile in lettura istantanea ($O(1)$) da `@GUI` e `@LOGIC`:
        ```python
        stato_moduli = {
            "porta_1": {"nome": "Pico Drum", "stato": "CONNESSO"},
            "porta_2": {"nome": "Occhio",    "stato": "CONNESSO"},
            "porta_3": {"nome": "",          "stato": "VUOTO"},
            "porta_4": {"nome": "Sensore X", "stato": "ERRORE"},
            "porta_5": {"nome": "",          "stato": "VUOTO"}
        }
        ```
    *   Gli stati ammessi per ogni slot sono rigorosamente tre:
        *   `CONNESSO`: Modulo identificato e rispondente.
        *   `VUOTO`: Nessuna periferica rilevata sul canale I2C corrispondente.
        *   `ERRORE`: Collisione di bus, mancata risposta ACK o timeout.

---

## Rilevamento Pattern Eventi Encoder
La logica di basso livello converte le variazioni dei pin in eventi discreti da inoltrare a `@LOGIC`:
1.  **Rotazione:**
    *   `ROTATION_CW` (senso orario)
    *   `ROTATION_CCW` (senso antiorario)
2.  **Pressione Tasto SW (con calcolo del delta temporale):**
    *   `SHORT_CLICK`: Pressione singola rilasciata prima di 300ms.
    *   `DOUBLE_CLICK`: Due pressioni consecutive entro una finestra temporale $< 300\text{ms}$.
    *   `PRESS_AND_TURN`: Rotazione rilevata sui canali CLK/DT mentre il pin SW è mantenuto a livello logico LOW (premuto).

---

## Stack Tecnologico Consigliato e Vincoli di Flessibilità
*   **Linguaggio:** Python 3.10+.
*   **Librerie Consigliate:** `gpiod` (`libgpiod` v2+ con API Character Device `/dev/gpiochip*`), `smbus2` o `periphery` per `/dev/i2c-2`.
*   **Divieti Assoluti:** È categoricamente vietato l'uso di `RPi.GPIO`, `gpiozero` o chiamate sincrone bloccanti a `/sys/class/gpio`.
