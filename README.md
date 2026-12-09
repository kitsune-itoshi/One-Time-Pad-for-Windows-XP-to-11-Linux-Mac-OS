SHA-512 hash of OTP_RTTY_KeyTracker.exe:
C358B55EC431D05DF4939624560A69E6736A9053E3F350F00FFE8EE61F83E4A9DC072D066CF225C6D7A019CC34D565CE7FA685F7787AE4E97CDD44E66036D4F4



# OTP + RTTY + Key Tracker — User Manual

SHA-512 hash of OTP_RTTY_KeyTracker.exe:
C358B55EC431D05DF4939624560A69E6736A9053E3F350F00FFE8EE61F83E4A9DC072D066CF225C6D7A019CC34D565CE7FA685F7787AE4E97CDD44E66036D4F4

> **Cross-Platform One-Time Pad (Mod-10), 45.45 Baud RTTY Modem, & Unique Key ID Tracker**  
> **Platforms:** Windows XP SP2/SP3 – Windows 11 • Debian & Ubuntu Linux • macOS (Apple Silicon & Intel)  
> **100% File-Compatible** with the Commodore 64 One-Time Pad (`CT-FOX`, Mod-10)

A print-ready PDF copy of this manual is also included in this folder: **[OTP_RTTY_KeyTracker_User_Manual.pdf](OTP_RTTY_KeyTracker_User_Manual.pdf)**.

---

## Table of Contents

1. [How the Complete System Works (Visual Overview)](#1-how-the-complete-system-works)
2. [Step 1 — Generating & Sharing a Key Book](#2-step-1--generating--sharing-a-key-book)
3. [Step 2 — Encoding & Encrypting a Message (Mod-10 OTP)](#3-step-2--encoding--encrypting-a-message-mod-10-otp)
4. [Step 3 — Anti-Reuse Key Locking & Burning](#4-step-3--anti-reuse-key-locking--burning)
5. [Step 4 — Transmitting Over 45.45 Baud RTTY Audio or WAV](#5-step-4--transmitting-over-4545-baud-rtty-audio-or-wav)
6. [Step 5 — Receiving, Auto-Matching the Key ID, & Decrypting](#6-step-5--receiving-auto-matching-the-key-id--decrypting)
7. [High-Contrast Themes & Commodore 64 Compatibility](#7-high-contrast-themes--commodore-64-compatibility)
8. [Built-In Checkerboards & Mod-10 Reference](#8-built-in-checkerboards--mod-10-reference)
9. [RTTY Audio Settings & Troubleshooting](#9-rtty-audio-settings--troubleshooting)
10. [Platform Installation & Build Reference](#10-platform-installation--build-reference)

---

## 1. How the Complete System Works

A **One-Time Pad (OTP)** provides mathematically unbreakable confidentiality **only if every key section is truly random, kept secret, and NEVER used twice**. This program guides you through every step automatically while assigning a **globally unique Key ID** (such as `G9JV9-0001`) to each key section and visibly attaching that ID to every ciphertext so your recipient always knows which key to use.

```mermaid
flowchart LR
    A["1. Generate Key Book<br/>(e.g., 25 x 128 groups)<br/>G9JV9-0001 .. 0025"] --> B["Share Clean Partner Copy<br/>(USB / File / RTTY)"]
    A --> C["2. Type Plain English<br/>Auto-Encoded via CT-FOX"]
    C --> D["3. ENCRYPT (P + K Mod-10)<br/>Tags ;KEY-ID: G9JV9-0001<br/>Locks Key as USED_TX"]
    D --> E["4. Send Cipher -> RTTY<br/>45.45 Baud Audio / .WAV<br/>(2125 Hz Mark / 2295 Hz Space)"]
    E --> F["5. Partner Decodes RTTY<br/>Live Audio or .WAV File"]
    B --> G["6. Import RX -> Cipher<br/>Auto-Finds G9JV9-0001<br/>in Partner Key Book"]
    F --> G
    G --> H["7. DECRYPT (C - K Mod-10)<br/>Readable Plain English!<br/>Marks Key USED_RX"]
```

---

## 2. Step 1 — Generating & Sharing a Key Book

When you launch **OTP + RTTY + Key Tracker**, you start on **`1. KEY BOOK`**. Each Key Book generates a large pool of cryptographically random digits (via your OS CSPRNG) and automatically slices it into uniquely ID'd sections (`BOOKID-0001`, `BOOKID-0002`, …).

![Key Book Setup and Bulk Generation](images/01_keybook_setup.png)

### Callout Guide
1. **Pick Sections × Groups/Key:** Choose how many unique key sections to create (`10` to `500`) and how many 2-digit groups each section holds (`64` to `2048` — `2048` is the maximum Commodore 64 buffer size). In `CT-FOX`, `128` groups encrypts up to `128` characters.
2. **Generate Key Book:** Instantly creates a fresh random 5-character Book ID (omitting confusing `0`/`O` and `1`/`I`) and populates all sections as **`AVAILABLE`**. *(Have your own hardware-TRNG or dice-rolled key file? Click **Split Raw Key File…** to slice it into uniquely ID'd sections.)*
3. **Save Book… (Enables Auto-Save):** Save your working Key Book `.txt` file to disk. Once saved, **every future `USED_TX`, `USED_RX`, or `BURNED` change auto-saves immediately** so used keys are never forgotten after closing the app.
4. **Export Partner Copy…:** Saves a clean `.txt` Key Book containing **only `AVAILABLE` unused keys** to hand to your communication partner (USB stick, secure transfer, etc.) before you begin exchanging messages.
5. **Use Next AVAILABLE -> OTP:** One-click button that picks the next unused key section, loads it into the OTP Workbench, and switches you straight to Tab 2.
6. **Unique Key ID & Status Ledger:** Shows every section's unique ID (`G9JV9-0001`), live status badge, group size, timestamp when used, and a short numeric preview. Double-clicking any row also loads it into the OTP Workbench.

---

## 3. Step 2 — Encoding & Encrypting a Message (Mod-10 OTP)

Tab **`2. OTP WORKBENCH`** mirrors the classic 3-column color-coded Commodore 64 workbench: **Red Ciphertext** (left), **Amber Plaintext Numbers + Green Plain English** (center), and **Light Blue Keytext** (right).

![OTP Workbench Encoding and Encrypting](images/02_otp_encrypt.png)

### Callout Guide
1. **Send Cipher -> RTTY:** After encrypting, click here to send the `;KEY-ID:` + `;CT-FOX CT` + numeric ciphertext directly into Tab 3 (`3. RTTY MODEM`) ready for live transmission or `.wav` export. *(Use **Send Key -> RTTY** next to it if you want to exchange a single key section over RTTY audio.)*
2. **Checkerboard Selector:** Choose your text-to-number checkerboard. Leave on **`CT-FOX (C64 Compatible, 20-67)`** for full Commodore 64 compatibility, or choose **`CT-46`**, **`CT-37c`**, or **`VIC / AT ONE SIR`**.
3. **ENCRYPT (P + K):** Performs non-carrying per-digit Mod-10 addition (`Cipher = (Plain + Key) mod 10`). If your key is shorter than your message, encryption is refused—keys are **never** wrapped or reused.
4. **Active Key Status Pill (`USED_TX`):** Immediately turns bright red (`KEY: G9JV9-0001 [USED_TX]`) the moment you encrypt so you can see at a glance that this key is spent.
5. **Visible `;KEY-ID:` Tag in Ciphertext:** The unique Key ID (`;KEY-ID: G9JV9-0001`) is visibly attached at the top of the ciphertext box, in saved `.txt` files, and in every RTTY transmission so your recipient knows immediately which key to decrypt with.
6. **Plain English Input (Live Encoding):** Type or paste plain English in the green box. As you type, the amber **PLAINTEXT (NUM)** panel above updates live with the exact numeric encoding.

---

## 4. Step 3 — Anti-Reuse Key Locking & Burning

Returning to **`1. KEY BOOK`** after encrypting shows how the program protects you from accidentally creating a "two-time pad":

![Key Book Anti-Reuse Lock and Key Exchange](images/03_keybook_used_lock.png)

### Callout Guide
1. **Send Selected -> RTTY / Export C64 Key…:** Transmit any selected key section (with its `;KEY-ID:` header intact) over 45.45 baud RTTY for key exchange, or export a single C64-ready `.txt` key file for 1541 floppy / C2N cassette transfer.
2. **Auto-Burn Toggle (`OFF` / `ON`):** When toggled **ON**, key digits are permanently overwritten with `00` (`BURNED`) the instant encryption or decryption completes. When **OFF**, keys are locked as `USED_TX` / `USED_RX` (preventing encryption reuse while keeping digits if you need to re-read a message).
3. **Burn (Zero Key):** Manually destroys the selected key section right away, overwriting every digit with `00` in memory and on disk.
4. **Locked Row (`USED_TX (LOCK)`):** Key `G9JV9-0001` is now locked red with an exact timestamp. Attempting to encrypt with it again triggers a **KEY REUSE BLOCKED** stop alert and offers to load the next `AVAILABLE` key instead.
5. **Next Available Key (`G9JV9-0002`):** Clicking **Use Next AVAILABLE -> OTP** (or **Next Unused Key** on Tab 2) automatically skips all used/burned keys and loads `G9JV9-0002`.

### Key Status Reference

| Status Badge | Color | Meaning | Can Encrypt? | Can Decrypt? |
| :--- | :--- | :--- | :---: | :---: |
| **`AVAILABLE`** | Green | Fresh unused key section | **Yes** | **Yes** |
| **`USED_TX (LOCK)`** | Red | Already used to encrypt an outgoing message | **BLOCKED** | Yes *(until burned)* |
| **`USED_RX (NO TX)`** | Amber | Used to decrypt an incoming partner message | **BLOCKED** | Yes *(until burned)* |
| **`BURNED (ZERO)`** | Grey | Permanently overwritten with `00 00 ...` | **BLOCKED** | **BLOCKED** |

---

## 5. Step 4 — Transmitting Over 45.45 Baud RTTY Audio or WAV

Clicking **`Send Cipher -> RTTY`** (or **`Send Key -> RTTY`**) automatically opens Tab **`3. RTTY MODEM`** with your formatted message pre-loaded:

![RTTY Transmit Audio and WAV Export](images/04_rtty_transmit.png)

### Callout Guide
1. **Audio Output & Input Devices:** Select your speaker, radio USB audio interface, or Virtual Audio Cable. Click **Refresh** if you plug in a USB audio adapter after starting the app. Keep **`UOS: ON`** (standard Unshift on Space) and **`REV: OFF`** (standard 2125 Hz Mark / 2295 Hz Space).
2. **Transmit Audio / Stop TX:** Streams clean, click-free continuous-phase FSK audio (**45.45 baud**, **2125 Hz Mark**, **2295 Hz Space**, **1.5 stop bits**) out your selected sound card while the progress bar tracks completion.
3. **Save .WAV…:** Exports the exact same 45.45 baud RTTY signal to a standard 44.1 kHz 16-bit mono PCM `.wav` file for offline archiving, email, or playback into a radio. *(You can also load any plain `.txt` file using **Load .TXT…** or by dragging & dropping a `.txt` file onto the window.)*
4. **Automatic `;KEY-ID:` + `;CT-FOX CT` Header:** Because `;`, `:`, `-`, uppercase letters, and digits are all standard US-TTY Baudot characters, the unique Key ID travels cleanly over RTTY right ahead of the ciphertext groups.

---

## 6. Step 5 — Receiving, Auto-Matching the Key ID, & Decrypting

On the receiving computer (which has a copy of the shared Key Book loaded on Tab 1):

![RTTY Receive, Tuning Meter, and Automatic Key ID Import](images/05_rtty_receive_and_import.png)

### Callout Guide
1. **Start Live RX / Decode .WAV…:** Click **Start Live RX** to listen to your sound-card input in real time, or click **Decode .WAV…** (or drag-and-drop a `.wav` file onto the window) to decode a recorded audio file instantaneously.
2. **Auto-Log .TXT / Save Decoded…:** Enable **Auto-Log .TXT** before receiving to stream every decoded character continuously to a `.txt` file on disk, or click **Save Decoded…** at any time to save the receive buffer.
3. **Import RX -> Cipher (Auto-Matches `;KEY-ID:`!) & Import RX -> Key Book:**
   * Click **Import RX -> Cipher**: the program reads `;KEY-ID: G9JV9-0001` and `;CT-FOX CT`, loads the ciphertext into Tab 2, **automatically locates `G9JV9-0001` in your Key Book**, loads it into the blue Keytext box, and switches to Tab 2. Then simply click **`DECRYPT (C - K)`** to read the Plain English!
   * Click **Import RX -> Key Book**: if you just received a key exchange (`;CT-FOX KT`) over RTTY, this adds that key section (with its original Key ID) straight into your Key Book as `AVAILABLE`!
4. **Live Mark/Space Tuning Meter + Squelch:** Watch the **MARK 2125** (cyan) and **SPACE 2295** (amber) bars bounce cleanly when a valid RTTY signal arrives, and check for the green **CARRIER LOCK** badge. Raise **Squelch** slightly if idle background hiss causes stray characters; lower it (`5%–10%`) for weak signals.
5. **Decoded Text Stream:** Displays the incoming text in real time, clearly showing `;KEY-ID: G9JV9-0001` at the top so even manual verification is effortless.

---

## 7. High-Contrast Themes & Commodore 64 Compatibility

Both **High-Contrast Dark** (21:1 white/vivid color on pure black) and **High-Contrast Light** (21:1 deep color on pure white) themes are built in for bright daylight, dim radio shacks, and visual accessibility.

![High-Contrast Light Theme and Exact Commodore 64 Demo Match](images/06_light_hc_and_c64_demo.png)

### Callout Guide
1. **C64 Demo:** Loads the exact 61-group Commodore 64 starter demo (`ATTACK AT DAWN. MEET AT DOCK 04 WITH PAD-7. VERIFY CODE 92/3.`), matching `c64_otp.bas` and `screen_preview.png` group-for-group (`84 12 95 03 17 48 ... 59`).
2. **Table Ref:** Opens a popup displaying the exact encoding table for whichever checkerboard is currently selected.
3. **1-Click Theme & Font Zoom:** Toggle **Theme: Dark HC / Light HC** and cycle bold monospace text size (**Font: M / L / XL**) at any time.
4. **Full Commodore 64 Interoperability:**
   * Saved files place `;KEY-ID: XXXXX-0001` on line 1 and `;CT-FOX CT` (or `KT` / `PT`) on line 2, followed by 6 space-separated 2-digit groups per line.
   * When loaded on a real Commodore 64 or VICE (`c64_otp.bas`), the C64 prints `HEADER: ;KEY-ID: XXXXX-0001` right on screen so the C64 operator sees the Key ID, ignores digits on `;` lines, and validates `RIGHT$(H$,2) = "CT"` with zero errors!

---

## 8. Built-In Checkerboards & Mod-10 Reference

### Non-Carrying Per-Digit Mod-10 Arithmetic
Every digit is added or subtracted independently modulo 10 (no carry or borrow between digits):

* **Encrypt:** `Cipher = (Plain + Key) mod 10` — e.g., Plain `29` + Key `89` → `(2+8)%10 = 0`, `(9+9)%10 = 8` → **`08`**
* **Decrypt:** `Plain = (Cipher - Key + 10) mod 10` — e.g., Cipher `08` − Key `89` → `(0-8+10)%10 = 2`, `(8-9+10)%10 = 9` → **`29`**

### CT-FOX (Fixed 2-Digit `20–67`, 100% C64 Compatible)

| Code | Char | Code | Char | Code | Char | Code | Char | Code | Char | Code | Char | Code | Char |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `20` | `A` | `27` | `H` | `34` | `O` | `41` | `V` | `48` | `,` | `55` | `)` | `62` | `4` |
| `21` | `B` | `28` | `I` | `35` | `P` | `42` | `W` | `49` | `;` | `56` | `"` | `63` | `5` |
| `22` | `C` | `29` | `J` | `36` | `Q` | `43` | `X` | `50` | `:` | `57` | `-` | `64` | `6` |
| `23` | `D` | `30` | `K` | `37` | `R` | `44` | `Y` | `51` | `?` | `58` | `0` | `65` | `7` |
| `24` | `E` | `31` | `L` | `38` | `S` | `45` | `Z` | `52` | `/` | `59` | `1` | `66` | `8` |
| `25` | `F` | `32` | `M` | `39` | `T` | `46` | `SPC` | `53` | `\` | `60` | `2` | `67` | `9` |
| `26` | `G` | `33` | `N` | `40` | `U` | `47` | `.` | `54` | `(` | `61` | `3` | | |

### Other Included Straddling Checkerboards

* **CT-46 (46 symbols, prefix-free):** Single-digit top row `1–6` (`A E I N O R`); two-digit rows `70–79` (`B C D F G H J K L M`), `80–89` (`P Q S T U V W X Y Z`), `90–99` (`SPC . , : ? / ( ) " -`), and `00–09` (`0–9`).
* **CT-37c (37 symbols, prefix-free):** Single-digit top row `1–7` (`A E I N O R T`); rows `80–89`, `90–99` (`99=SPC`), `00–09` (punctuation, `08=FIG` enclosing doubled digits).
* **VIC / AT ONE SIR:** Single-digit top row `0,1,3,4,5,7,8,9` (`A T O N E S I R`); rows `20–29` (`B–M`) and `60–69` (`P–Z`, `68=SPC`, `69=FIG` enclosing doubled digits).

---

## 9. RTTY Audio Settings & Troubleshooting

| Parameter | Standard Value |
| :--- | :--- |
| **Baud Rate** | `45.45` baud (`22.0 ms` per bit) |
| **Mark / Space Tones** | `2125 Hz` (Mark = 1) / `2295 Hz` (Space = 0), `170 Hz` shift |
| **Character Framing** | US-TTY 5-bit Baudot, `1` Start bit, `5` LSB-first data bits, `1.5` Stop bits |
| **WAV Format** | Export: `44100 Hz`, 16-bit signed mono PCM • Import: 8/16-bit PCM or 32-bit float, mono/stereo, `8–96 kHz` |

### Quick Troubleshooting
* **Decoded text is garbled letters/numbers:** Toggle **`REV`** (if your radio/transceiver is on USB instead of LSB, Mark and Space are inverted) or check **`UOS`** (should be `ON` for standard amateur RTTY).
* **Stray characters appear during silence:** Raise the **Squelch** slider (`15%–30%`) until `CARRIER LOCK` turns off during idle noise.
* **Weak audio won't decode:** Lower **Squelch** to `5%` and verify your selected **Input** device and OS recording volume (check *System Settings → Privacy → Microphone* on macOS).
* **Keyboard shortcuts:** `Ctrl+A` selects all text in any text box; `Tab` moves between controls; drag-and-drop `.txt` Key Books or `.wav` RTTY files directly onto the Windows window.

---

## 10. Platform Installation & Build Reference

| Operating System | Dependencies | Run / Build Command |
| :--- | :--- | :--- |
| **Windows XP SP2/SP3 – Windows 11** | **None** (zero external DLLs, ~210 KB standalone `.exe`) | Double-click `OTP_RTTY_KeyTracker.exe` *(Rebuild: `platform\win32\build_win32.bat`)* |
| **Debian & Ubuntu Linux** | Standard `libgtk-3-dev`, `libasound2-dev` | `sudo apt install -y build-essential pkg-config libgtk-3-dev libasound2-dev && ./platform/linux/build_linux.sh` |
| **macOS (Apple Silicon & Intel)** | **None** (Xcode CLT + built-in Cocoa & AudioToolbox) | `./platform/macos/build_macos.sh && open OTP_RTTY_KeyTracker.app` |
