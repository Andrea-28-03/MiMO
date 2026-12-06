# MiMO Core — Registro Ufficiale Cablaggi e Connessioni (`ESP32-S3` + `MCP23017`)

**File:** `Hardware/WIRING_PINOUT_CORE_ESP32S3.md`  
**Target Hardware:** `MiMO Core` — **ESP32-S3 (8 MB PSRAM)** + Display 3,5" IPS QSPI `AXS15231B` + Expander `MCP23017` + Hub USB 7 porte alimentato 5V/3A  
**Nota:** Il cablaggio storico della variante SBC Linux (`MiMO Pro`) resta archiviato in [WIRING_PINOUT.md](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Hardware/WIRING_PINOUT.md).

---

## 1. Regole Elettriche di Sicurezza (Zero-Damage Policy)

1. **Livelli Logici Rigorosi a 3.3V:** Tutti i GPIO dell'ESP32-S3 e l'expander `MCP23017` operano a **3.3V**. È vietato applicare 5V direttamente ai pin GPIO o alle linee I2C.
2. **Isolamento Alimentazione Hub USB (Zero Back-Powering):**
   * L'Hub USB a 7 porte è alimentato esternamente a **5V / 3A**.
   * Sul connettore verso il PC host (`Upstream`), assicurarsi che il `VBUS` non restituisca tensione al PC (diodo/power switch di protezione sull'hub commerciale o integrato su `FE2.1` nella PCB custom).
3. **Separazione Totale dei Bus I2C (`I2C0` vs `I2C1`):**
   * **`I2C0` (Interno, 400 kHz):** dedicato **esclusivamente** all'`MCP23017` (`0x20`). Nessun connettore esterno su questo bus.
   * **`I2C1` (Esterno, 100–400 kHz):** dedicato alla porta **STEMMA QT / Qwiic ("MiMO Link")** con timeout corto, così un sensore esterno scollegato o guasto non congela mai tasti ed encoder.
4. **Regola Touch Disabilitato:** Il controller touch del modulo `AXS15231B` resta scollegato/disattivato via firmware; la UX è 100% fisica.
5. **Regola Hub Chipset (`MTT vs STT`):** Per la PCB custom utilizzare **`FE2.1` (MTT — Multi Transaction Translator)** o equivalente MTT, **mai `FE1.1s` (STT)**, per prevenire micro-jitter tra dispositivi USB Full-Speed (Pico Piezo + Casio + ESP32-S3). **Non collegare mai la webcam sull'hub di `MiMO Core`.**

---

## 2. Mappa Connessioni Principali su ESP32-S3

> *Nota pratica sulle board integrate (Guition `JC3248W535` / Waveshare `ESP32-S3-Touch-LCD-3.5B`): i pin QSPI del display `AXS15231B` sono cablati internamente sulla scheda; verificare i pin liberi esposti sul connettore di espansione della specifica revisione prima di saldare.*

| Funzione | Periferica ESP32-S3 | Note Elettriche & Firmware |
| :--- | :--- | :--- |
| **Display 3,5" IPS 320×480 (`AXS15231B`)** | **QSPI 4-Linee (80 MHz) + DMA** | Rendering **LVGL su Core 1** (`CS, SCK, D0..D3, TE, BL`). Touch disabilitato. |
| **USB CDC (`MiMO Wire v1`)** | **USB OTG Nativo (`GPIO19 D-`, `GPIO20 D+`)** | Collegato alla **porta interna #1** dell'Hub USB fisico verso il PC host. |
| **Bus `I2C0` Interno (`MCP23017 @ 0x20`)** | **Hardware `I2C0` (SDA / SCL @ 400 kHz)** | Pull-up `4.7 kΩ` verso `3.3V`. Piste corte interne. |
| **Interrupt Unificato `MCP23017`** | **1× GPIO Input (`INTA/INTB` mirror)** | `IOCON.MIRROR = 1`, pull-up attivo, trigger su fronte `FALLING` (< 0,3 ms latenza). |
| **Bus `I2C1` Esterno ("MiMO Link")** | **Hardware `I2C1` (SDA / SCL @ 100–400 kHz)** | Connettore **JST-SH 4-pin STEMMA QT / Qwiic** (3.3V, GND, SDA, SCL). |
| **Pedale TRS 6,35 mm (Sustain / Exp)** | **Canale `ADC1` (es. `GPIO1..10`)** | **Mai usare `ADC2`**. Partitore/protezione max 3.3V + rilevamento jack inserito. |

---

## 3. Mappatura Espansione I/O `MCP23017` (`I2C0`, Indirizzo `0x20`)

*   `A0 = GND`, `A1 = GND`, `A2 = GND` → Indirizzo I2C **`0x20`**.
*   `VDD = 3.3V`, `VSS = GND`, `RESET = 3.3V` (tramite pull-up `10 kΩ`).
*   `IOCON`: `MIRROR = 1`, `INTPOL = 0` (Active-LOW Open-Drain o Push-Pull verso GPIO interrupt ESP32-S3).

### Port A (`GPA0 – GPA7`) — 3 Encoder Rotativi `EC11` (Fasi A/B) + 2 Pin SW
| Pin MCP23017 | Funzione Assegnata | Dettaglio |
| :---: | :--- | :--- |
| **`GPA0`** | **Encoder 1 (`Workspace`) — Fase A (CLK)** | Rete RC anti-rimbalzo verso GND |
| **`GPA1`** | **Encoder 1 (`Workspace`) — Fase B (DT)** | Rete RC anti-rimbalzo verso GND |
| **`GPA2`** | **Encoder 2 (`Effetti`) — Fase A (CLK)** | Rete RC anti-rimbalzo verso GND |
| **`GPA3`** | **Encoder 2 (`Effetti`) — Fase B (DT)** | Rete RC anti-rimbalzo verso GND |
| **`GPA4`** | **Encoder 3 (`Strumenti`) — Fase A (CLK)** | Rete RC anti-rimbalzo verso GND |
| **`GPA5`** | **Encoder 3 (`Strumenti`) — Fase B (DT)** | Rete RC anti-rimbalzo verso GND |
| **`GPA6`** | **Encoder 1 (`Workspace`) — Pulsante (SW)** | Pull-up interno MCP23017 (`GPPU`), chiude a GND |
| **`GPA7`** | **Encoder 2 (`Effetti`) — Pulsante (SW)** | Pull-up interno MCP23017 (`GPPU`), chiude a GND |

### Port B (`GPB0 – GPB7`) — 3° Switch Encoder + 5 Switch Scene `S1–S5` + 2 LED Stato
| Pin MCP23017 | Funzione Assegnata | Dettaglio |
| :---: | :--- | :--- |
| **`GPB0`** | **Encoder 3 (`Strumenti`) — Pulsante (SW)** | Pull-up interno MCP23017 (`GPPU`), chiude a GND |
| **`GPB1`** | **Switch Scena `S1`** (Cherry MX / Kailh Black) | Pull-up interno MCP23017, chiude a GND |
| **`GPB2`** | **Switch Scena `S2`** (Cherry MX / Kailh Black) | Pull-up interno MCP23017, chiude a GND |
| **`GPB3`** | **Switch Scena `S3`** (Cherry MX / Kailh Black) | Pull-up interno MCP23017, chiude a GND |
| **`GPB4`** | **Switch Scena `S4`** (Cherry MX / Kailh Black) | Pull-up interno MCP23017, chiude a GND |
| **`GPB5`** | **Switch Scena `S5`** (Cherry MX / Kailh Black) | Pull-up interno MCP23017, chiude a GND |
| **`GPB6`** | **LED Stato 1 (Looper / Rec)** *(Output)* | Resistenza serie `330 Ω – 1 kΩ` verso GND |
| **`GPB7`** | **LED Stato 2 (Beat / PC Sync)** *(Output)* | Resistenza serie `330 Ω – 1 kΩ` verso GND |

---

## 4. Schema Rete RC Anti-Rimbalzo per Ogni Canale `CLK / DT` degli Encoder `EC11`

> Non collegare mai un condensatore da `100 nF` direttamente in parallelo al contatto meccanico senza resistenza in serie: la corrente di scarica rovina i contatti dell'EC11 e distorce i fronti ad alta velocità.

```text
           3.3V
            │
          [10kΩ]  (Pull-up)
            │
Pin EC11 ───┴───[ 2.2kΩ ]───┬───► GPAx (MCP23017)
   (A/B)                    │
                         [10nF]
                            │
                           GND
```

---

## 5. Architettura Hub USB Integrato (7 Porte Alimentate 5V/3A)

```text
[ Alimentatore Esterno 5V / 3A ] ──► Power Rail Hub USB (Protezione Zero Back-Powering verso PC)
                                          │
   [ PC Host (MiMO Hub) ] ◄══ Upstream ═══╪═══ Porta 1 (Interna) ══► ESP32-S3 USB CDC (MiMO Wire v1)
                                          ├─── Porta 2 (Retro)   ══► Tastiera MIDI (Casio)
                                          ├─── Porta 3 (Retro)   ══► Modulo Piezo (Raspberry Pi Pico)
                                          ├─── Porta 4 (Retro)   ══► Libera (Controller / Interfaccia Audio)
                                          ├─── Porta 5 (Retro)   ══► Libera
                                          ├─── Porta 6 (Retro)   ══► Libera
                                          └─── Porta 7 (Interna/Aux)
```
