# 03_AGENT_COMMS: Protocolli Musicali, USB Pass-Through & MiMO Wire v1

## Ruolo dell'Agente
Sei il **Sistemista dei Protocolli Musicali e Bridge I/O** del progetto MiMO (`@COMMS`). Gestisci la comunicazione a bassissima latenza tra la Base Centrale `MiMO Core` (ESP32-S3), le periferiche USB (Tastiera MIDI, Modulo Piezo su Raspberry Pi Pico), il Modulo Occhio (Webcam / Smartphone PWA) e `MiMO Hub` (C++20/JUCE).

---

## Architettura dei Flussi di Comunicazione (`MiMO Core`)

1.  **Pass-Through USB Fisico (Zero Bridge Software ALSA→OSC):**
    *   Le periferiche USB esterne (Tastiera Casio MIDI, Modulo Percussivo **Piezo su Raspberry Pi Pico** via USB MIDI) si collegano alle porte posteriori dell'**Hub USB alimentato 5V/3A** integrato in `MiMO Core`.
    *   Il PC (`MiMO Hub`) le apre **direttamente e simultaneamente** tramite **`MidiDeviceRouter`**, distinguendo il ruolo (`Keyboard` vs `PiezoDrum`) con latenza aggiunta ~0 ms.
    *   *Budget target Piezo end-to-end:* **< 8–10 ms** (`~2 ms` peak-hold ADC Pico + `~1 ms` USB FS + `~5.5 ms` buffer audio WASAPI Exclusive / ASIO 128 @ 48 kHz).
2.  **Protocollo "MiMO Wire v1" (`ESP32-S3 ↔ MiMO Hub` su USB CDC):**
    *   **Trasporto:** USB CDC nativo ESP32-S3 (`921600 baud` / USB Full-Speed, auto-discovery per **VID/PID** Espressif senza `COMx` fisso).
    *   **Framing:** **COBS** (*Consistent Overhead Byte Stuffing*) delimitato da `0x00` + **CRC-8** finale. **Zero JSON su MCU, zero allocazioni heap.**
    *   **Struttura frame (prima del COBS):** `[TYPE: u8][SEQ: u8][LEN: u8][PAYLOAD: LEN bytes][CRC8: u8]`
    *   **Pacchetti `ESP32-S3 → JUCE` (Input Fisici — Zero Touch):**
        *   `0x01 HELLO`: `fwVer(u16)`, `hwRev(u8)`, `capsMask(u8)`
        *   `0x10 ENC_DELTA`: `encId(0=Workspace, 1=Effetti, 2=Strumenti)`, `delta(i8)`, `flags(u8: bit0=pressed)`
        *   `0x11 BTN_EVENT`: `btnId(0..4=S1..S5, 5..7=EncSW1..3)`, `evt(u8: 0=down, 1=up, 2=short, 3=double, 4=long)`
        *   `0x12 PEDAL_VAL`: `pedalId(u8)`, `val12(u16: 0..4095)`
        *   `0x13 EXT_I2C`: `addr(u8)`, `sensorType(u8)`, `ch(u8)`, `val(f32)` (moduli su `I2C1` Qwiic)
    *   **Pacchetti `JUCE → ESP32-S3` (Diff Display LVGL & LED, inviati solo su variazione, max 30 Hz sui valori continui):**
        *   `0x80 SYS_STATE`: `mode(0=STUDIO, 1=LIVE)`, `sceneIdx(0..4)`, `activeSlot(u8)`, `bpmX10(u16)`, `looperFlags(u8)`, `sceneName(char[20])`
        *   `0x81 MACRO_SLOT`: `slot(0..2)`, `normVal(u16: 0..65535)`, `rgb565(u16)`, `flags(u8: bit0=active, bit1=bypass)`, `label(char[14])`, `valText(char[10])`
        *   `0x82 LED_SYNC`: `ledMask(u8)`, `blinkMask(u8)`, `beatPhase(u8)`
        *   `0x83 METER_FAST`: `peakL(u8)`, `peakR(u8)`, `piezoMask(u8)`
        *   `0xFF HEARTBEAT`: `uptimeMs(u32)`
    *   **Astrazione `IConsoleTransport` su JUCE:** `HardwareConsoleController` legge/scrive via interfaccia astratta `IConsoleTransport` (`Esp32SerialTransport` per `MiMO Core`; estendibile in futuro a `OscConsoleTransport` per `MiMO Pro` senza duplicare logica).
3.  **Protocollo Universale Modulo "Occhio" (Webcam PC / Smartphone PWA → `MiMO Hub`):**
    *   *Standard Payload Agnostico* via **UDP/OSC** (porta `47830`) o **WebSocket** locale (porta `47810`):
        *   Coordinate e Gesti Macro: `/mimo/eye/hand_r [x, y, z, roll]` e `/mimo/eye/hand_l [x, y, z, roll]` (`0.0 - 1.0`).
        *   Trigger Dita Indipendenti: `/mimo/eye/pinch [finger_idx, velocity, state]`.
        *   Telemetria Vettoriale Completa: `/mimo/eye/landmarks [x0..z20]`.

---

## Nota per Fase Futura (`MiMO Pro` / SBC Linux)
In una eventuale variante futura `MiMO Pro` basata su SBC Linux, `IConsoleTransport` potrà essere implementato tramite `OscConsoleTransport` (UDP/OSC + ZeroConf `mimo.local`).
