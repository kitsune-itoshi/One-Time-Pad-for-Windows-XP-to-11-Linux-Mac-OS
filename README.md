# OTP + RTTY + Key Book & Unique Key ID Tracker

Cross-platform **One-Time Pad (Mod-10) + 45.45 Baud RTTY Modem + Unique Key ID Tracker** supporting **Windows XP SP2/SP3 – Windows 11**, **Debian & Ubuntu Linux**, **macOS (Apple Silicon & Intel)**, and **100% Commodore 64 (`c64_otp.bas`) compatibility**.

---

## Key Tracking & Anti-Reuse Design

### 1. Globally Unique Key IDs (`BOOKID-SECTION`)
Every generated Key Book receives a random 5-character unambiguous Book ID (32-symbol alphabet excluding `0`/`O` and `1`/`I`, yielding 33.5 million distinct book prefixes) and numbers each key section sequentially:

```text
A7K9M-0001, A7K9M-0002, A7K9M-0003, ... A7K9M-0250
```

* 100% **US-TTY Baudot RTTY safe** (uppercase letters, digits, hyphen).
* Zero visual ambiguity when reading off a screen, paper sheet, or Commodore 64 CRT.

### 2. Visible Key IDs on Every Ciphertext (100% Commodore 64 Compatible)
Whenever you encrypt with a Key Book section, the program visibly attaches the Key ID above the standard C64 header:

```text
;KEY-ID: A7K9M-0001
;CT-FOX CT
84 12 95 03 17 48
52 90 14 77 31 65
```

* **Visible everywhere:** Shown at the top of the red Ciphertext box, saved in `.txt` files, transmitted intact over 45.45 baud RTTY, and printed on screen when loaded by the Commodore 64 (`c64_otp.bas` ignores digits on `;` lines and verifies `RIGHT$(H$,2) = "CT"` on the second line!).
* **Automatic Partner Lookup:** When the recipient loads or imports a ciphertext from RTTY, the program reads `;KEY-ID: A7K9M-0001`, automatically finds that exact section in their Key Book, and loads it for one-click decryption.

### 3. Bulk Generation, Slicing & Hard Anti-Reuse Protection
* **Bulk Key Book Generator:** Generate up to **500+ uniquely ID'd key sections** at **64–2048 two-digit groups per section** (`2048` = exact C64 max buffer) in milliseconds via OS CSPRNG (`CryptGenRandom` / `/dev/urandom`).
* **Split Large Custom Key Files:** Import any large raw numeric key `.txt` file and slice it automatically into uniquely ID'd sections.
* **4-State Usage Ledger (`AVAILABLE` / `USED_TX` / `USED_RX` / `BURNED`):**
  * Encrypting with a key **immediately marks it `USED_TX`** (or permanently zeroes its digits to `BURNED` if **Auto-Burn** is enabled) and **auto-saves** the Key Book file to disk.
  * Attempting to encrypt again with any `USED_TX`, `USED_RX`, or `BURNED` key triggers a **hard Key Reuse Block** and offers to auto-load the next `AVAILABLE` unused key.
  * Decrypting a received message marks the key **`USED_RX`**, blocking it from ever being reused for TX.
* **Clean Partner Copy Export:** Click **`Export Partner Copy...`** to save a clean copy containing only `AVAILABLE` keys to hand to your partner before communicating, or **`Send Selected -> RTTY`** / **`Export C64 Key...`** to exchange individual sections.

---

## Quick Novice Walkthrough

1. **Create & Share Keys (`1. KEY BOOK`):**
   * Choose **Sections** (e.g., `25` or `100`) and **Groups/Key** (e.g., `128` or `256`), then click **`Generate Key Book`**.
   * Click **`Save Book...`** (enables automatic on-disk tracking of used keys) and **`Export Partner Copy...`** to give a copy to your partner.
2. **Encrypt & Send (`2. OTP WORKBENCH` → `3. RTTY MODEM`):**
   * Click **`Use Next AVAILABLE -> OTP`** (or **`Next Unused Key`** inside the OTP tab).
   * Type Plain English in the green box → click **`ENCRYPT (P + K)`**.
   * Notice `;KEY-ID: XXXXX-0001` appears visibly in the red Ciphertext box, and that key is immediately locked as **`USED_TX`**!
   * Click **`Send Cipher -> RTTY`** → click **`Transmit Audio`** or **`Save .WAV...`**.
3. **Receive & Decrypt (Partner's Machine):**
   * Load the partner Key Book on **`1. KEY BOOK`**.
   * On **`3. RTTY MODEM`**, click **`Start Live RX`** (or **`Decode .WAV...`**), then click **`Import RX -> Cipher`**.
   * The program reads `;KEY-ID: XXXXX-0001`, automatically loads that exact key from the Key Book, and switches to **`2. OTP WORKBENCH`**.
   * Click **`DECRYPT (C - K)`** to reveal the Plain English (and mark the key **`USED_RX`**).

---

## Building from Source

* **Windows XP SP2/SP3 – Windows 11** (pre-built & verified in `OTP_RTTY_KeyTracker.exe`, ~190 KB, zero external DLLs):
  ```bat
  platform\win32\build_win32.bat
  ```
* **Debian / Ubuntu Linux** (standard GTK3 + ALSA system libraries):
  ```bash
  sudo apt update && sudo apt install -y build-essential pkg-config libgtk-3-dev libasound2-dev
  chmod +x platform/linux/build_linux.sh && ./platform/linux/build_linux.sh
  ```
* **macOS (Apple Silicon & Intel)** (built-in Cocoa + AudioToolbox frameworks only):
  ```bash
  chmod +x platform/macos/build_macos.sh && ./platform/macos/build_macos.sh
  open OTP_RTTY_KeyTracker.app
  ```
* **Automated Core Test Suite:**
  ```bash
  cc -O2 tests/test_keybook.c core/keybook.c core/otp_core.c core/rtty_dsp.c core/wav_io.c -lm -o test_keybook && ./test_keybook
  ```
