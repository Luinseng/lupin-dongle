<div align="center">

# 🎩 Lupin Dongle

**Firmware personalizzato in C (ESP-IDF) per LILYGO T-Dongle-S3**  
Trasferisci i file dalla scheda microSD al PC via USB con un clic sul tasto `BOOT`, accompagnato da animazioni pixel-art ispirate ad Arsène Lupin.

![ESP32-S3](https://img.shields.io/badge/MCU-ESP32--S3-E7352C?style=flat-square&logo=espressif&logoColor=white)
![ESP-IDF](https://img.shields.io/badge/Framework-ESP--IDF%205.x-0F62FE?style=flat-square)
![PlatformIO](https://img.shields.io/badge/Build-PlatformIO-F5822A?style=flat-square&logo=platformio&logoColor=white)
![Display](https://img.shields.io/badge/LCD-ST7735%20160x80-22DD55?style=flat-square)
![Python](https://img.shields.io/badge/Receiver-Python%203-3776AB?style=flat-square&logo=python&logoColor=white)

<br>

<img src="docs/preview.png" alt="Anteprima schermate Lupin Dongle: Idle, Apertura libro, Caricamento e Completamento" width="760">

</div>

---

## ✨ Caratteristiche principali

- **Trasferimento file con un clic**: premi `BOOT` per copiare automaticamente tutti i file dalla microSD (FAT32) al PC tramite il ricevitore Python dedicato (`tools/receiver.py`).
- **Integrità garantita**: protocollo seriale binario incorniciato su USB-Serial-JTAG nativo con **CRC-16/CCITT-FALSE** su ogni frame e verifica **CRC-32** per ogni singolo file.
- **Sicurezza lato PC**: il ricevitore salva in `ricevuti/<data-ora>/`, sanitizza i nomi riservati Windows e blocca percorsi assoluti o path traversal (`..`). La scheda TF viene montata in sola lettura applicativa e mai formattata (`format_if_mount_failed = false`).
- **UI & LED sincronizzati**: renderer C portabile (`160×80` RGB565 a 30 FPS) e feedback sul LED RGB APA102.
- **Modalità Demo integrata**: tieni premuto `BOOT` per 1 secondo per avviare l'animazione completa anche senza scheda TF né PC collegato.
- **Emulatore web pixel-exact**: apri [`emulator/index.html`](emulator/index.html) nel browser; un test automatico (`tools/parity.js`) verifica la corrispondenza bit-a-bit tra il renderer C e quello JavaScript.

---

## 🖥️ Schermate e LED di stato

| Momento | Cosa vedi sullo schermo | LED APA102 | Azione |
|---|---|---|---|
| **Accensione** | Il libro appare, *"ARSENE LUPIN"* si scrive lettera per lettera | 🟡 Oro (respiro) | Attesa automatica (`3,2 s`) o premi `BOOT` |
| **In attesa** | Copertina chiusa + *"PREMI BOOT"* lampeggiante e luccichio sul monocolo | 🟡 Oro (respiro) | **Clic**: avvia copia · **Tieni 1 s**: avvia demo |
| **Avvio copia** | Il libro si apre, poi *"CONNESSIONE..."* con cappello | 🟢 Verde | Handshake `HELLO`/`READY` con il PC |
| **Trasferimento** | Barra verde animata, nome file, conteggio, MB e KB/s | 🟢 Verde | Copia ricorsiva (fino a 8 livelli di profondità) |
| **Completato** | Spunta verde, *"COMPLETE"*, riepilogo e biglietto da visita | 🔵 Blu | Premi `BOOT` per tornare all'inizio |
| **Errore** | Scheda assente/non FAT32, vuota, ricevitore spento o copia interrotta | 🔴 Rosso (lampeggio) | Premi `BOOT` per riprovare |

---

## 🚀 Avvio rapido

### 1. Compila e carica il firmware sul dongle

Con **VS Code + PlatformIO** (consigliato):

1. Apri la cartella del progetto in VS Code con l'estensione **PlatformIO**.
2. Collega la **LILYGO T-Dongle-S3** al PC *(se non viene rilevata, tieni premuto `BOOT` mentre la inserisci)*.
3. Avvia **Upload** oppure esegui da terminale:

```bash
pio run -t upload
```

<details>
<summary>Compilazione alternativa con ESP-IDF 5.x o risoluzione errori GCC</summary>

```bash
idf.py set-target esp32s3
idf.py build flash
```

> [!TIP]
> La prima compilazione scarica la toolchain ESP32 (circa 1–2 GB). Se GCC dovesse arrestarsi con `internal compiler error: Segmentation fault` su un file di ESP-IDF, rilancia limitando il parallelismo:
> ```bash
> pio run -j 4
> ```

</details>

### 2. Prepara la scheda microSD (TF)

Formatta la scheda in **FAT32** e inserisci i file che vuoi trasferire (anche organizzati in sottocartelle).

> [!NOTE]
> - File/cartelle nascosti (che iniziano con `.`) e `System Volume Information` vengono saltati automaticamente.
> - Le microSD oltre 32 GB escono spesso in **exFAT**, che questo firmware non legge: riformattale in FAT32 per evitare l'errore *"SCHEDA TF NON LEGGIBILE"*.
> - Con migliaia di file nella stessa cartella la scansione iniziale rallenta: dividili in sottocartelle.

### 3. Avvia il ricevitore sul PC

Installa `pyserial` ed esegui lo script prima di premere `BOOT` sul dongle:

```bash
pip install pyserial
python tools/receiver.py
```

Il programma rileva automaticamente la porta COM/ACM del dongle (VID Espressif `0x303A`) e salva i file in `ricevuti/<data-ora>/` mantenendo la struttura originale delle cartelle.

| Opzione | Descrizione |
|---|---|
| `--port COM7` | Specifica manualmente la porta seriale (es. `COM7` o `/dev/ttyACM0`) |
| `--out D:\Lupin` | Cartella di destinazione personalizzata (default: `./ricevuti`) |
| `--once` | Esce automaticamente al termine di un singolo trasferimento |
| `--dtr` | Mantiene alto il segnale DTR *(utile se appare "RICEVITORE PC NON AVVIATO" con script aperto)* |

---

## 🌐 Emulatore Web

Non hai ancora il dongle sotto mano? Apri direttamente [`emulator/index.html`](emulator/index.html) in un browser moderno.  
L'emulatore replica fedelmente il display ST7735 `160×80`, il LED APA102, il tasto `BOOT` (clic o pressione prolungata) e permette di simulare errori come scheda assente, scheda vuota o ricevitore scollegato.

---

## 🗂️ Struttura del repository

```text
lupin-dongle/
├── main/
│   ├── main.c         # Macchina a stati UI (30 FPS), gestione tasto BOOT, LED e task trasferimento
│   ├── ui.c / ui.h    # Rendering schermate e animazioni (C portabile, zero dipendenze ESP)
│   ├── gfx.c / gfx.h  # Primitive grafiche RGB565, alpha blending, testo 5x7
│   ├── xfer.c / xfer.h# Scansione FAT e protocollo seriale LUPIN1 (C portabile)
│   ├── lcd.c / lcd.h  # Driver SPI + DMA per pannello ST7735S
│   ├── sdcard.c/.h    # Montaggio SDMMC (4-bit con fallback 1-bit)
│   ├── usb_link.c/.h  # Trasporto su USB-Serial-JTAG nativo
│   ├── led.c / led.h  # Driver bit-bang per LED APA102
│   ├── board.h        # Pinout hardware LILYGO T-Dongle-S3 e parametri display
│   └── assets.h       # Palette RGB565, font 5x7 e sprite (generato)
├── emulator/
│   ├── index.html     # Interfaccia web interattiva del dongle
│   ├── app.js         # Simulatore hardware, card virtuale e log protocollo
│   ├── ui.js / gfx.js # Mirror JavaScript riga-per-riga del codice C
│   └── assets.js      # Asset condivisi per JS (generato)
├── tools/
│   ├── receiver.py    # Ricevitore PC via seriale con verifica CRC-16 e CRC-32
│   ├── gen_assets.py  # Generatore unico di font, colori e sprite per C e JS
│   ├── parity.js      # Test di parità pixel-per-pixel tra C e emulatore JS
│   ├── test_xfer.py   # Test end-to-end del protocollo via pipe (senza hardware)
│   └── host/          # Harness C per eseguire UI e protocollo su PC
├── docs/
│   └── preview.png    # Anteprima delle schermate generate dal renderer C
├── platformio.ini     # Configurazione PlatformIO (espressif32@6.9.0)
└── sdkconfig.defaults # Configurazione ESP-IDF (console su UART0, FATFS LFN UTF-8)
```

---

## ⚙️ Protocollo & Hardware

<details>
<summary>Dettagli del protocollo seriale LUPIN1</summary>

Ogni pacchetto (in entrambe le direzioni) usa il seguente formato little-endian:

```text
+--------+------+------------+--------------+-------------+
| 0xA55A | type | len (u16)  | payload[len] | crc16 (u16) |
+--------+------+------------+--------------+-------------+
```

- **CRC-16/CCITT-FALSE** (`poly 0x1021`, `init 0xFFFF`) calcolato su `type + len + payload`.
- **Sequenza di sessione**:
  1. `Dongle → PC`: `HELLO ("LUPIN1")` · `PC → Dongle`: `READY`
  2. `Dongle → PC`: `BEGIN { u32 files, u64 bytes }`
  3. Per ogni file: `FILE { u64 size, path }` → `DATA` (chunk da `4096 B`) → `END { u32 crc32 }` → `PC → Dongle`: `ACK { 0=ok }`
  4. `Dongle → PC`: `DONE` · `PC → Dongle`: `ACK { 0=ok }`

</details>

<details>
<summary>Calibrazione schermo ST7735 e pinout in main/board.h</summary>

Le impostazioni predefinite in [`main/board.h`](main/board.h) seguono il firmware di fabbrica LILYGO. In caso di lotti con pannelli leggermente diversi, modifica i parametri corrispondenti:

| Sintomo | Modifica consigliata in `main/board.h` |
|---|---|
| Colori in negativo | `#define LCD_INVERT 0` |
| Rosso e blu scambiati | `#define LCD_MADCTL 0xA0` |
| Immagine capovolta | `#define LCD_MADCTL 0x68` |
| Immagine spostata o riga di disturbo | Regola `LCD_X_GAP` / `LCD_Y_GAP` |
| Schermo nero ma LED acceso | `#define LCD_BL_ON 1` |

</details>

---

## 🧪 Sviluppo e Test su PC

Puoi modificare grafica, testi e protocollo verificando tutto su PC prima di flashare il dongle.

**1. Rigenera font, colori e sprite** dopo aver modificato `tools/gen_assets.py`:
```bash
python tools/gen_assets.py
```

**2. Verifica la parità pixel-per-pixel** tra `main/ui.c` ed `emulator/ui.js`:
```bash
gcc -std=c99 -Wall -Wextra -Werror -O2 -Imain tools/host/host_render.c main/gfx.c main/ui.c -o tools/host/host_render.exe
node tools/parity.js
```

**3. Testa il trasferimento completo end-to-end** (firmware C reale collegato a `receiver.py` tramite pipe):
```bash
gcc -std=c99 -Wall -Wextra -Werror -O2 -Imain tools/host/host_xfer.c main/xfer.c -o tools/host/host_xfer.exe
python tools/test_xfer.py
```

---

## 📝 Note

- Tutte le grafiche (libro, silhouette, cappello, font) sono **pixel-art originali** ispirate ai romanzi di pubblico dominio di Maurice Leblanc (*Arsène Lupin*, 1907), senza loghi né materiali coperti da copyright di opere derivate.
- Il firmware compila senza warning con PlatformIO `espressif32@6.9.0` (ESP-IDF 5.3.1, GCC 13.2): ~337 KB di flash e ~44 KB di RAM statica.
