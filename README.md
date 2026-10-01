# Note Buddy 🎙️→📝

**A pocket voice-note device that records your voice, transcribes it, and uses AI to turn rambling speech into clean, coherent notes — synced straight to a GitHub repo and ready for Obsidian.**

Tap a button, talk, tap again. A few seconds later a tidy Markdown note — with an AI-written title, a one-line summary, and a cleaned-up body — appears in your notes vault. The raw transcript is always preserved, too.

---

## ✨ What it does

- **One-button voice capture** on a tiny e-ink device — no screen-tapping, no phone.
- **On-device transcription** via OpenAI Whisper or **Groq Whisper (free tier)**.
- **AI note cleanup (the headline upgrade):** a language model rewrites your messy, filler-filled speech into **coherent, succinct prose**, generates a **title**, a **one-sentence summary**, and **topic links** — automatically, every time you sync.
- **Verbatim safety net:** the original raw transcript is tucked into a foldable callout, so nothing you said is ever lost.
- **Syncs to GitHub** as clean Markdown with YAML frontmatter and tags — drop it into **Obsidian** and your notes organise themselves.
- **USB Mass Storage** — mount the device's SD card directly on your computer, no cables or apps required.
- **Over-the-air firmware updates** — check for new releases and flash directly from the portal. No USB required after the first install.
- **No app, no account lock-in, no cloud middleman** — it talks directly to your chosen STT and enrichment providers and to *your* GitHub repo.

---

## 🙏 Credits

Note Buddy (called Note Buddy before v1.8.0) builds on **Forrest Note**, which itself builds on the original **Pala Note** firmware — full credit to the upstream authors for the hardware bring-up, the e-ink/audio/codec drivers, the recording engine, and the device UI. This project stands on top of both layers of work.

> Original project: **Pala Note** — <https://ko-fi.com/s/674a1a82e0>
> Huge thanks to the Pala Note author for the original device and firmware that made this possible.

### What the original Pala Note already did

Credit where it's due — the original firmware already provided: voice **recording**, **Whisper transcription**, a local note-transfer web server, on-device **tags**, sleep/power management, and all the low-level **e-ink, audio (ES8311/ES7210) and codec drivers** — plus the **physical device and 3D-printable case** design.

### What Forrest Note added

| Upgrade | Type | What changed |
|---|---|---|
| 🤖 **AI note cleanup** | ➕ New | A `gpt-4o-mini` pass rewrites each transcript into coherent prose. |
| 🧠 **AI metadata** | ➕ New | Auto-generated note **title**, one-line **summary**, and **topic backlinks**. |
| 🗂️ **Original transcript preserved** | ➕ New | Verbatim transcript in a foldable callout. |
| ☁️ **GitHub → Obsidian sync** | ➕ New | Notes pushed to your own GitHub repo as Markdown via the GitHub Contents API. |
| 📶 **Runtime provisioning** | ➕ New | Wi-Fi hotspot + captive portal for on-device NVS storage of credentials. |
| 🔒 **Real TLS validation** | 🔁 Changed | HTTPS validates against the Mozilla CA bundle. |
| 🔄 **OTA updates** | ➕ New | Firmware updates over the air from the portal (`/ota`). |
| 🐛 **Chunked-HTTP decode fix** | 🔁 Changed | HTTPS client now decodes `Transfer-Encoding: chunked` responses. |
| 📊 **Snappier level meter** | 🔁 Changed | VU meter refresh ~2 Hz → ~10 Hz, plus async e-paper refresh. |
| 🔐 **Zero secrets in code** | 🔁 Changed | Wi-Fi and API keys live on-device, not in the repo. |
| 🏷️ **Title-named files** | 🔁 Changed | Notes saved under their one-word topic (`Soho.md`) instead of `note_001.md`. |
| 📅 **Calendar events** | ➕ New | AI extracts dated plans into `event_*` frontmatter. |
| 🧹 **Two-way delete** | ➕ New | Deleting a note on-device also removes it from the GitHub vault. |
| 🗑️ **Erase All** | ➕ New | **Settings → Erase All** with Device-only or Device+GitHub options. |

### What this fork (Note Buddy) adds

| Upgrade | Type | What changed |
|---|---|---|
| 🎨 **Rebrand** | 🔁 Changed | All user-facing strings, portal pages, hotspot name (`NoteBuddy-Setup`), Bluetooth name (`NoteBuddy-XXXX`), boot banner, and sleep-screen logo updated to Note Buddy. |
| 🖼️ **Icon set** | 🔁 Changed | On-screen icons are Lucide line icons rendered pixel-exact for the 1-bit panel (`tools/icons/gen_icons.py`); preview every screen on a Mac with `tools/screen-sim/render.sh`. |
| 🎤 **Groq STT (free tier)** | ➕ New | Optional Groq `whisper-large-v3-turbo` transcription — no credit card needed. Switch providers in the portal. |
| 🤖 **Selectable AI enrichment backend** | ➕ New | AI note cleanup can use **OpenAI `gpt-4o-mini`** (default) or any of three **Groq Llama models** (`llama-3.3-70b-versatile`, `llama-3.1-8b-instant`, `llama-4-scout-17b-16e-instruct`). Switch provider and model in the portal — no reflash needed. |
| 🗂️ **Portal provider links** | ➕ New | Setup page now shows direct links to OpenAI, Groq, and GitHub PAT pages. |
| 🖥️ **Portal visual redesign** | 🔁 Changed | Captive-portal UI overhauled: battery level + real-time clock shown in the header, STT provider and enrichment model each have their own dedicated selector UI. |
| ⏱️ **POSIX timezone** | 🔁 Changed | Replaced the vestigial `LOCAL_TIME_OFFSET_MIN` constant with a proper DST-aware POSIX TZ string (`DEVICE_TZ_POSIX`). Note timestamps and calendar events now reflect real local time. |
| 👆 **Touch screen support** | ➕ New | Full support for the **ESP32-S3-Touch-ePaper-1.54** variant. The touch layer is additive — all menus and navigation work by direct tap. Buttons remain fully functional on both variants (see [Hardware](#-hardware)). |
| 🔌 **Correct hardware pins** | 🔁 Changed | All EPD SPI, I2C, power-control, and button pins corrected to the official Waveshare ESP32-S3-ePaper-1.54 / Touch-ePaper-1.54 definitions. |
| 📡 **HTTPS chunked read fix** | 🔁 Changed | HTTP client reads in 512-byte chunks instead of single bytes — eliminates timeout drops on slow connections. |
| 🏷️ **Dirty-tag MOC rebuild** | 🔁 Changed | Tag index (`_MOC`) files are only rewritten when their tag set actually changes, not on every sync. |
| 🗄️ **NVS namespace** | 🔁 Changed | NVS partition namespace renamed `forrest` → `notebuddy`. ⚠️ Existing devices need a flash-erase on first install of this firmware. |
| 💾 **USB Mass Storage** | ➕ New | Menu item **"USB Drive"** mounts the SD card as a USB MSC drive on any host computer — browse, copy, or delete files directly. Hold REC to exit MSC mode; the SD remounts and the note index reloads automatically. Requires ESP32 Arduino core ≥ 2.0. |
| 🕒 **Portable UTC epoch conversion** | 🔁 Changed | `utcTmToEpoch()` now uses a portable `mktime()` emulation (TZ save/restore) instead of `timegm()`, which is not available in the ESP32 Arduino/ESP-IDF toolchain. |
| 🔄 **Fully functional OTA updates** | 🔁 Fixed | OTA was wired to `HTTPUpdate` (no GitHub auth, blocking loop). Replaced with a hand-rolled `otaDownloadAndFlash()` that handles GitHub auth + CDN redirect + `Update.h` flashing, runs in a FreeRTOS task so the web server stays live, and drives a real-time progress bar on both the device e-paper screen and the browser. |
| 🔃 **GitHub release auto-check** | ➕ New | Portal **Check GitHub** button (`/ota/check`) fetches the latest release tag from the GitHub API, compares it to the running firmware version, and pre-fills the asset download URL automatically — one click to flash an update. |
| 🗑️ **Reset options** | ➕ New | **Settings → Reset** offers three levels: **Reboot** (soft restart), **Reset Settings** (wipes NVS credentials — Wi-Fi, API keys, GitHub token — while leaving notes intact), and **Factory Reset** (wipes NVS + all notes on the SD card, with an optional Device+GitHub vault wipe). Useful for re-provisioning or handing off a device. |
| 🐱 **Tamagotchi** | ➕ New | Sixth menu tile (cursor 5) — cat-face icon, `STATE_TAMAGOTCHI` state, `showTamagotchi()` stub screen. Pet logic ships in its own module; the tile and screen are fully wired. Based on **[pala-nekogotchi](https://github.com/defcon1702/pala-nekogotchi)** by defcon1702 — an offline virtual cat designed for this hardware, with real-time RTC aging, mood states, and 1-bit pixel-art sprites. |

### Third-party addons & acknowledgements

#### 🐱 Nekogotchi — by [defcon1702](https://github.com/defcon1702)

The Tamagotchi feature module is derived from **[pala-nekogotchi](https://github.com/defcon1702/pala-nekogotchi)** — a fully offline virtual cat addon designed specifically for this hardware. It provides:

- A real-time aging model driven by the on-board **PCF85063 RTC**, so the cat keeps living across deep-sleep.
- Three stats (`hunger`, `happiness`, `energy`) that decay and recover over wall-clock time.
- Five moods and multiple action poses rendered as **1-bit 150×150 pixel-art sprites** via `drawBitmap1BPP`.
- State persistence to `/pet.dat` on the SD card.
- A two-button control scheme matching the device's existing input convention.

> **pala-nekogotchi** is released under the **MIT License** by defcon1702.
> Source: <https://github.com/defcon1702/pala-nekogotchi>

---

## 🧰 Hardware

Note Buddy supports **two Waveshare ESP32-S3 1.54″ e-Paper boards** — pick whichever suits you:

| Board | Touch | Buttons | Notes |
|---|---|---|---|
| **[ESP32-S3-ePaper-1.54](https://www.waveshare.com/esp32-s3-epaper-1.54.htm)** | ✗ | ✅ REC + PWR | Original variant — button-only |
| **[ESP32-S3-Touch-ePaper-1.54](https://www.waveshare.com/esp32-s3-touch-epaper-1.54.htm)** | ✅ FT6336 | ✅ REC + PWR | Touch adds tap navigation; buttons still work |

> **Note:** The two Waveshare boards share the same MCU, display, audio codec, and pin assignments. They use the same firmware binary — no compile-time flag needed. The touch driver initialises on startup; on the non-touch board it silently finds no FT6336 device and the touch layer is a no-op.

Both boards are the **B/W** (black-and-white, non-"G") 200×200 e-paper variant.

### Hardware version — V2 boards required

> ⚠️ **This firmware requires the V2 (current) board revision.**

Waveshare has shipped two MCU revisions of the ESP32-S3-ePaper-1.54 / Touch-ePaper-1.54 boards:

| Revision | MCU module | Flash | PSRAM | Status |
|---|---|---|---|---|
| **V1** | ESP32-S3FH4R2 | 4 MB | 2 MB | ❌ Not supported |
| **V2** (current) | **ESP32-S3-PICO-1-N8R8** | **8 MB** | **8 MB OPI** | ✅ Supported |

Note Buddy is compiled and tuned for the **N8R8** variant (8 MB flash + 8 MB OPI PSRAM). The build flags, PSRAM configuration (`PSRAM=opi`), custom partition table, and ring-buffer recording engine all depend on this. The V1 board's 2 MB PSRAM is insufficient for the PSRAM-backed ring buffer and cannot be supported without significant re-engineering.

If you're purchasing new hardware, both current Waveshare product pages ship V2 boards. If you have an older unit, check the MCU module label on the back of the board: the V2 module is marked **ESP32-S3-PICO-1**.

### Common hardware specs (V2)

- **MCU:** ESP32-S3-PICO-1-N8R8 (Xtensa LX7 dual-core @ 240 MHz) — **8 MB flash + 8 MB OPI PSRAM**
- **Display:** 1.54″ **200×200** e-paper (black/white)
- **Audio:** ES8311 codec + ES7210 ADC mic + speaker
- **Storage:** microSD (SD_MMC 1-bit)
- **Extras:** RTC (PCF85063), SHTC3 temp/humidity, LiPo charge management
- **Buttons:** Record (GPIO0 / BOOT) and Power (GPIO18) — present on both variants
- **Wireless:** 2.4 GHz Wi-Fi + BLE 5

### 🧊 3D-printable case

The printable enclosure is the original creator's hardware design — download from **Pala Note**: <https://ko-fi.com/s/674a1a82e0>.

---

## 📋 What you'll need

1. Assembled Waveshare ESP32-S3-ePaper-1.54 **or** ESP32-S3-Touch-ePaper-1.54 board (**V2 / N8R8**) + USB-C cable.
2. *(For AI enrichment with OpenAI)* An **OpenAI API key** — <https://platform.openai.com/api-keys>.
3. *(Optional, free alternative for both STT and enrichment)* A **Groq API key** — <https://console.groq.com/keys>.
4. A **GitHub repo** for notes + a fine-grained PAT with **Contents: Read and write** — <https://github.com/settings/tokens>.
5. Your **2.4 GHz Wi-Fi** name + password.

> **Minimum API requirement:** you need at least one of an OpenAI key or a Groq key. Groq's free tier covers both transcription (`whisper-large-v3-turbo`) and enrichment (Llama models) with no credit card required.

---

## 🚀 Installation

### Option A — With Claude Code

**1. Install toolchain & build:**
```
Set up my environment to build this Note Buddy ESP32-S3 firmware. Install arduino-cli if missing,
install the esp32 board core version 3.2.0, and install the "Adafruit GFX Library" and "ArduinoJson"
libraries. Then compile the sketch in ./note_buddy for an ESP32-S3 N8R8 board using these options:
PSRAM=opi, PartitionScheme=custom, CDCOnBoot=cdc, FlashSize=8M. Report any errors.
```

**2. Flash it:**
```
Flash the Note Buddy firmware in ./note_buddy to my connected ESP32-S3 device. Hold the record
button (BOOT/GPIO0), plug in USB while holding, keep holding until the write finishes.
Detect the serial port, then run the upload with PSRAM=opi, PartitionScheme=custom,
CDCOnBoot=cdc, FlashSize=8M. Confirm when hash is verified.
```

### Option B — Manual

**1. Install `arduino-cli`:**
```bash
brew install arduino-cli
```

**2. Install ESP32 core + libraries:**
```bash
arduino-cli config init
arduino-cli config add board_manager.additional_urls \
  https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.2.0
arduino-cli lib install "Adafruit GFX Library" "ArduinoJson"
```

**3. Compile:**
```bash
arduino-cli compile \
  -b "esp32:esp32:esp32s3:PSRAM=opi,PartitionScheme=custom,CDCOnBoot=cdc,FlashSize=8M" \
  ./note_buddy
```

**4. Flash:** Hold BOOT button, plug in USB, keep holding:
```bash
arduino-cli board list
arduino-cli compile --upload -p /dev/cu.usbmodemXXXX \
  -b "esp32:esp32:esp32s3:PSRAM=opi,PartitionScheme=custom,CDCOnBoot=cdc,FlashSize=8M" \
  ./note_buddy
```

> **After the first flash you can use OTA** — go to the portal `/ota` page and tap **Check GitHub** to find and install updates without a USB cable.

---

## 🔧 Setup — provision over the hotspot

1. Power on. With no Wi-Fi stored, device broadcasts **`NoteBuddy-Setup`**.
2. Connect phone/laptop to `NoteBuddy-Setup`.
3. Open browser to **`http://192.168.4.1`**.
4. Fill in Wi-Fi credentials, GitHub repo/token, and vault folder.
5. Enter your **OpenAI API key** and/or **Groq API key** depending on which providers you want to use.
6. Set **STT Provider**: **OpenAI** (whisper-1) or **Groq** (whisper-large-v3-turbo, free).
7. Set **Enrichment Provider**: **OpenAI** (gpt-4o-mini) or **Groq** (Llama — select model).
8. Enable sync and AI enrichment. Tap **Save**. Device reboots onto your Wi-Fi.

---

## 🎛️ Using it

### Buttons (both variants)

Two physical buttons control everything: **record** (GPIO0 / BOOT) and **power** (GPIO18).
A **tap** is any press released before the long-hold threshold (~450 ms); a **long-hold** crosses that threshold and fires immediately — no need to release first.

| Action | Control |
|---|---|
| **Record a note** | Tap **record** |
| **Stop recording** | Tap **record** again |
| **Scroll / next item** | Tap **power** |
| **Select / open** | Tap **record** |
| **Back** | Long-hold **record** |
| **Play back a recording** | Tap **record** while viewing a note |
| **Delete a note** | Long-hold **power** while viewing a note |
| **Erase all notes** | **Settings → Reset → Factory Reset** |
| **Wake to menu** | Hold **power** while powering on |
| **Wake straight to record** | Hold **record** while powering on |
| **USB Drive mode** | Menu → **USB Drive** → tap **record** → hold **record** to exit |
| **Tamagotchi** | Menu → **Tamagotchi** tile (cursor 5) → any button to return |

### Touch screen (ESP32-S3-Touch-ePaper-1.54 only)

On the touch variant the FT6336 capacitive controller adds direct tap navigation across all menus. **Buttons remain fully functional** — touch and buttons work side by side.

#### Main menu layout

The menu uses an **Option-D hybrid layout**: two tall portrait tiles on top (Notes, Tags) and a 2×2 icon-tile grid below (Sync, Settings, USB Drive, Tamagotchi).

| Tile | Position | Icon | Cursor |
|---|---|---|---|
| **Notes** | top-left | document lines | 0 |
| **Tags** | top-right | tag shape | 1 |
| **Sync** | mid-left | circular arrows | 2 |
| **Settings** | mid-right | gear / cog | 3 |
| **USB Drive** | bottom-left | USB trident | 4 |
| **Tamagotchi** | bottom-right | cute cat face 🐱 | 5 |

#### Touch gestures

| Touch gesture | Action |
|---|---|
| ~~**Tap anywhere (idle screen)**~~ | ~~Start recording~~ — **removed** (see note below) |
| **Tap a menu tile or row** | Select that item (equivalent to REC) |
| **Tap a settings row** | Activate that setting |
| **Tap a tag pill** | Choose that tag after recording |
| **Tap the big tag card** | Drill into that tag's note list |
| **Tap outside the tag card** | Cycle to the next tag |
| **Tap a note card** | Open note detail |
| **Tap upper area of note detail** | Play back the recording |
| **Tap lower area of note detail** | Scroll to next page / advance to next note |
| **Tap bottom strip (y ≥ 180)** | Go back (equivalent to long-hold REC) |
| **Tap Tamagotchi screen (anywhere)** | Return to menu |

> **Touch on the idle screen is disabled by default** to prevent an accidental brush of the screen from silently starting a recording. Recording is always started with the physical **REC button**; only stopping is touch-accessible after recording begins (which is also button-driven).
>
> **To re-enable idle-touch recording:** Settings → **"idle rec"** toggles this at runtime with no reflash required. The setting is stored in NVS under key `idlerec`.

> **Recording is always button-driven.** Only the **record button** stops a recording. This keeps recording UX consistent across both hardware variants.

---

## 💾 USB Mass Storage

Select **USB Drive** from the main menu and tap **record**. The e-ink screen shows:

```
USB Storage
───────────
  Connected

safely eject before
      exiting

 [hold REC to exit]
```

The SD card appears on your host computer as a standard USB drive — browse, copy, rename, or delete files directly. When done, safely eject from your OS, then hold **record** on the device to exit. The SD card remounts automatically and the note index reloads.

> **Requirement:** ESP32 Arduino core ≥ 2.0 (for `USB.h` / `USBMSC.h`). The board must be connected via USB-C to a host that supports USB OTG device mode.

---

## 🔄 Over-the-air updates (OTA)

Note Buddy can update its own firmware over Wi-Fi — no USB cable required after the first install.

### How it works

1. Connect to the device portal at `http://<device-ip>/ota` (or tap **update** in the portal nav).
2. Tap **Check GitHub** — the device queries the GitHub Releases API, compares the latest release tag to the running firmware version, and pre-fills the asset download URL if a newer version is found.
3. Tap **Flash firmware**. The device:
   - Authenticates to the GitHub asset URL using your stored GitHub token.
   - Follows the CDN redirect to the compiled `.bin` file.
   - Streams the binary directly into the inactive OTA partition via `Update.h`.
   - Shows a live progress bar on the **e-paper screen** and in the **browser** (polled via `/api/ota-progress`).
   - Reboots into the new firmware automatically when done.
4. If anything goes wrong mid-flash, the device stays on the current firmware — the inactive partition is only activated on a clean `Update.end()`.

> **Keep the device plugged in during an update.** The OTA process runs in a FreeRTOS background task so the web server stays responsive throughout — you can still navigate the portal while the flash is in progress.

### Manual flash

You can also paste any HTTPS `.bin` URL directly into the **Firmware URL** field and tap **Flash firmware** — useful for flashing a custom build or a pre-release binary without it being on a GitHub release.

---

## 🗑️ Reset options

**Settings → Reset** provides three levels of reset, selectable from the device menu:

| Option | What it wipes | Use case |
|---|---|---|
| **Reboot** | Nothing — soft restart only | Fix a hung state without losing anything |
| **Reset Settings** | NVS credentials (Wi-Fi, API keys, GitHub token) — notes stay intact | Re-provision the device with new credentials; hand off to someone else |
| **Factory Reset** | NVS credentials + all notes on the SD card | Full wipe; optionally also deletes the GitHub vault folder |

The **Factory Reset** confirmation screen offers two sub-options:
- **Device only** — wipes the SD card notes locally; the GitHub vault is untouched.
- **Device + GitHub** — wipes local notes and sends delete requests for all note files in the configured vault folder on GitHub.

> ⚠️ Factory Reset is irreversible. Notes deleted from the SD card cannot be recovered. If **Device + GitHub** is chosen, the vault folder contents are permanently deleted from the repo.

---

## 🤖 How the AI pipeline works

1. **Transcribes** audio with **Whisper** — either OpenAI (`whisper-1`) or Groq (`whisper-large-v3-turbo`, free tier). Set your preference in the portal.
2. **Enriches** the transcript using your chosen provider:
   - **OpenAI** — `gpt-4o-mini` (requires an OpenAI key with chat access).
   - **Groq** — one of three Llama models (free tier, no credit card):
     - `llama-3.3-70b-versatile` *(default — best quality, 30 RPM)*
     - `llama-3.1-8b-instant` *(fastest/lightest, 30 RPM)*
     - `llama-4-scout-17b-16e-instruct` *(newer model, 15 RPM)*
   - Enrichment produces: topic **title**, one-line **summary**, cleaned **body**, **tags**, and any **calendar events**.
3. **Writes Markdown** and **pushes** to your GitHub repo. Only tag index files whose tag set changed are rewritten.

Example output:
```markdown
---
title: "Soho"
date: 2026-06-22T18:10:00Z
source: note-buddy
tags: ["Note"]
event_title: "Soho House"
event_start: 2026-06-23T19:00
---

> [!summary] Planning to meet friends at Soho House tomorrow evening.

I'm heading to Soho House tomorrow at seven...

> [!quote]- Original transcript
> So I'm going to Soho House tomorrow, like seven-ish...
```

---

## 🗂️ Obsidian integration

1. Clone your notes repo locally.
2. Open as an Obsidian vault.
3. Install **Obsidian Git**, enable auto-pull on launch + 1-min interval pull.

---

## ⚙️ Configuration reference

All runtime config lives in NVS (namespace **`notebuddy`**) and is set via the portal — never in code. The actual NVS key strings are listed below (these are what the firmware reads; useful if you ever inspect NVS directly via `esptool` or serial monitor).

### Wi-Fi

| NVS key | Default | Description |
|---|---|---|
| `ssid` | — | Wi-Fi network name |
| `pass` | — | Wi-Fi password |

### API keys

| NVS key | Default | Description |
|---|---|---|
| `oaikey` | — | OpenAI API key |
| `groqkey` | — | Groq API key |

### STT provider

| NVS key | Default | Description |
|---|---|---|
| `sttprov` | `0` | Speech-to-text provider: `0` = OpenAI (`whisper-1`), `1` = Groq (`whisper-large-v3-turbo`) |

### AI enrichment

| NVS key | Default | Description |
|---|---|---|
| `enrichprov` | `0` | Enrichment provider: `0` = OpenAI (`gpt-4o-mini`), `1` = Groq (model selectable). Auto-defaults to `1` on first boot if a Groq key is already present. |
| `enrichmdl` | `llama-3.3-70b-versatile` | Groq enrichment model. One of: `llama-3.3-70b-versatile`, `llama-3.1-8b-instant`, `llama-4-scout-17b-16e-instruct`. Ignored when `enrichprov` is `0` (OpenAI always uses `gpt-4o-mini`). |

### GitHub / Obsidian vault

| NVS key | Default | Description |
|---|---|---|
| `ghtok` | — | GitHub fine-grained PAT (Contents: Read and write) |
| `ghrepo` | — | GitHub repo in `owner/repo` format |
| `ghbranch` | `main` | Branch to push notes to |
| `ghdir` | `VoiceNotes` | Vault folder path in the repo |
| `ghon` | `false` | GitHub sync on/off |
| `ghai` | `true` | AI enrichment on/off |

### Touch behaviour

| NVS key | Default | Description |
|---|---|---|
| `idlerec` | `false` | When `true`, tapping the idle screen starts a recording. Disabled by default to prevent accidental pocket recordings. Toggle via **Settings → "idle rec"** — no reflash required. |

### Staying reachable over USB

| NVS key | Default | Description |
|---|---|---|
| `stayawake` | `false` | When `true`, the device never deep-sleeps. Toggle via **Settings → "stay awake"** — no reflash required. |

Deep sleep cuts the USB-Serial/JTAG PHY. Because the board also latches its own
power from the battery, the port then stays dead until someone presses a button,
and `esptool` reports "No serial data received". That is the recovery ritual
documented in the v1.6.6 notes. **Settings → "stay awake"** turns it off, so a
board under development stays enumerable without a button press.

### What "USB present" actually means here

`isBatteryCharging()` treats `Serial.isPlugged()` as a charge signal, but on this
core it is `usb_serial_jtag_is_connected()` — *a USB host is talking to us*, not
*a cable is plugged in*. Close the serial port and it goes false again, even
with the cable seated and the pack topping up.

That is fine for the bolt on screen while something is connected, but it means
**the device will still deep-sleep on a USB cable when nothing is reading the
port.** If you need it to stay enumerable, use `stayawake` rather than relying
on `isBatteryCharging()`.

Timezone is set at compile time via `DEVICE_TZ_POSIX` in `config.h`. The default is US Pacific (`PST8PDT,M3.2.0,M11.1.0`). Common alternatives are documented inline in `config.h`.

### Compile-time flags (`config.h`)

| Flag | Default | Description |
|---|---|---|
| `DEVICE_TZ_POSIX` | `PST8PDT,M3.2.0,M11.1.0` | POSIX TZ string for your timezone. Controls note timestamps and calendar event times. Common examples are in `config.h`. Change before compiling. |


---

## 🎙️ Recording pipeline

Recording streams to the SD card as it goes. It does **not** accumulate the
take in RAM and write it at the end, so duration does not cost memory.

```
I2S/ES7210 ──8 KB──> recProducerTask (core 0) ──4 KB──> PSRAM ring (256 KB)
                                                          │
                                     drain() in record() ──┴──> SD_MMC f.write()
```

| Piece | Size | Notes |
|---|---|---|
| `sbuf` | 8 KB | stereo capture, internal heap |
| `mbuf` | 4 KB | downmixed to mono before it goes in the ring |
| ring (`REC_RING_LEN`) | 256 KB | PSRAM, ≈8 s of audio at 16 kHz mono 16-bit |
| producer stack | 6 KB | pinned to core 0 |

Total live footprint ≈274 KB, **fixed for the whole take** — it is allocated
when `record()` starts and freed when it returns. An hour is ~115 MB of WAV
(32 KB/s) and costs exactly as much RAM as a ten-second clip.

The ring is sized to absorb the worst stall in the drain path, not just a slow
SD write. Two things block the drain for seconds: the `fsync` in `writeHeader()`
every `REC_HDR_EVERY_MS` (60 s), and `forceFullRefresh()` on the recording
screen, which holds the panel in full-waveform mode until it settles. If the
ring is still full after `REC_SEND_TIMEOUT_MS`, the chunk is dropped and counted;
the take then logs `[Rec] IMPAIRED: N chunks dropped` when it ends.

The 44-byte WAV header is rewritten at the start, every 60 s, and at the end, so
a power cut loses at most that much. `repairWavHeaders()` runs at boot and fixes
whatever is still stale from the file length.

### Reading a crash dump

The Arduino ESP32 core is built with `CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH` and
`CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF`, so a panic writes an ELF core to the
`coredump` partition at `0x610000` (1 MB). If the device resets unexpectedly and
the serial log shows a panic reason but no trace, pull the dump:

```sh
esptool.py --port /dev/cu.usbmodemXXXX read_flash 0x610000 0x100000 coredump.bin
xtensa-esp-elf-gdb build/note_buddy.elf coredump.bin
```

Note that coredumps only cover panics. A watchdog reset or a brownout leaves no
dump, so capture the serial log during the reproduction with
`tools/serial_tail.py`.

## 🔋 Battery and charging

There is no charge-status pin, fuel gauge or PMIC on this board, so charging is
**inferred**. `readBatteryStatus()` in `src/app/battery.cpp` is the single place
that decides, and it is a disjunction:

```c
charging = Serial.isPlugged() || batteryVoltage > 4.30f
```

The USB plug is the load-bearing half. A LiPo under CC/CV rests at ~4.20 V, so
voltage alone only clears the threshold for a moment near the top of a charge —
an earlier version tested voltage alone and the lightning bolt essentially never
appeared. `Serial.isPlugged()` reads VBUS off the S3's USB-Serial-JTAG
peripheral, and a USB plug is what drives the charger on this board anyway.

The same predicate gates deep sleep (`sleep.cpp`) and OTA
(`phone_link.cpp`), so a board on USB stays awake and can accept an OTA even
with a full pack.

`readBatteryVoltage()` averages 16 ADC reads with a 2 ms delay each — about
32 ms of blocking. Call `readBatteryStatus()` rather than
`readBatteryPercent()` and `isBatteryCharging()` back to back, or you pay for
two ADC passes. Anything on a repaint path should cache the result; the
recording screen's corner badge samples once a second for exactly this reason.

## 🔋 Power during recording

The recording screen is the only place in the firmware that repaints in a loop,
so it dominates the display's energy budget. Two things follow from the panel's
physics:

- **E-paper is bistable.** The displayed image holds with essentially no power
  (< 0.02 mW). The entire cost is paid in the *transition* — a partial update
  drives the whole panel for ~0.3 s, a full refresh for ~2 s.
- **So the saving is in not repainting, not in repainting more cheaply.**

The level meter is therefore quantised to `METER_STEPS` positions with a
deadband (`METER_HYST`), and `showRecordingLive()` only drives the panel when
the step or the charge badge actually changes. It used to ease a float radius
on every tick, which meant the picture differed every tick even when the input
level was identical, so the panel refreshed continuously regardless of silence.

Measured with `tools/meter_step_test.cpp`:

| Sequence | Repaints |
|---|---|
| 1000 ticks of silence | **1** (was 1000) |
| Level oscillating on a step boundary | ≤ 2 (the deadband holds) |
| Artificial maximum-swing sequence, 200 ticks | 55 (27.5%) |

An earlier version of this code refreshed the panel **47% of the time** during
a recording — 40 partials plus a full refresh every 30 s, from
`FULL_REFRESH_EVERY = 40` in `draw.cpp`. Note that the *partials* are ~80% of
the display energy; the full refreshes are the visible ones, not the expensive
ones.

This is worth a few percent of total recording power, not more. The panel draws
~8–20 mA while refreshing against a system that runs 80–240 mA, so it is a
small slice. See the CPU-clock section for the larger term.

```sh
c++ -std=c++17 -O1 -o /tmp/meter_test tools/meter_step_test.cpp && /tmp/meter_test
```

### What is *not* a power win, contrary to expectation

**Turning BLE off during a recording does almost nothing.** `updateAdvertising()`
is only ever called from `phonelink::loop()`, and `record()` runs synchronously
inside `loop()` — so the whole advertising state machine is frozen for the
duration of a take. Whether the radio is even on depends on the state when
recording started: on battery, unconnected, and outside a post-save window
(`PL_RECORD_ADV_MS` = 5 min) the device is already not advertising. The radio is
idle for the hour. Only recording *on USB* keeps BLE up, because
`isBatteryCharging()` deliberately holds it there.

## 🔁 Always-on capture

Long-press **REC** on the idle screen to start. It confirms first, because it
costs battery all day. **Any button** ends it — and only *then* asks, because
the capture loop blocks the main loop exactly as `record()` does, so it closes
and indexes the open note before handing control back. A mis-press cannot cost
a take; answering "no" just resumes.

Notes are cut automatically:

| Rule | Value | Where |
|---|---|---|
| Speech threshold | level 54 of 152 | `Segmenter::Config::speechLevel` |
| Onset debounce | 300 ms | `debounceFrames` |
| Pre-roll kept before the first word | 200 ms | `preRollMs` |
| Silence kept after a word | 200 ms | `pauseKeepMs` |
| Longer pauses | dropped | `pauseKeepMs` |
| Silence that closes a note | 5 min | `splitMs` |

One WAV per note. A pause is never a reason to start a new note — only five
minutes of silence is.

### Where the threshold came from

Measured from the 30 notes on a real card, not guessed. The pooled histogram is
useless on its own: it mixes two populations into one smooth continuum. Split
them and the gap appears:

```
room tone   note_032.wav, 1284 s   p50=27  p75=38  p90=50  p95=60
speech      24 files,     392 s    p25=12  p50=39  p75=92  p90=152
```

With the 300 ms debounce, threshold 54 leaves 0.94% of room-tone frames
speaking; below 48 the false-positive rate triples every 6 steps. The
reassuring part: room tone never sustains a run longer than the debounce
itself, at any threshold — so noise cannot trip the five-minute splitter.

**Caveat:** that is 21 minutes of one room at one time. A fan, traffic or a
different room moves the floor, which is why it lives in `segmenter.h` rather
than as a literal buried in the recorder.

### `pauseKeepMs` picks between two readings of the spec

"Trim silence longer than 5 s" can mean keep 5 s of each pause and drop the
excess, or drop any pause over 5 s entirely. On a typical day those differ by
roughly 40% of stored audio. The default is 200 ms (drop entirely); set
`pauseKeepMs = 5000` for the other. Both are covered by tests.

### Why the decision lives in its own file

`src/app/segmenter.{h,cpp}` has no I/O, no timing and no FreeRTOS in it —
the whole behaviour is a function of the incoming level sequence, so it can be
tested on a host against synthetic audio. The recorder is only plumbing.

```sh
c++ -std=c++17 -O1 -I note_buddy/src/app -o /tmp/seg \
    note_buddy/src/app/segmenter.cpp tools/segmenter_test.cpp && /tmp/seg
```

To re-derive the threshold from a card full of your own recordings:

```sh
c++ -std=c++17 -O2 -o /tmp/vad tools/vad_analyze.cpp
/tmp/vad note_*.wav                       # distribution and a threshold sweep
c++ -std=c++17 -O2 -o /tmp/vadthr tools/vad_threshold.cpp
/tmp/vadthr room_tone.wav speech1.wav ...  # debounced, per population
```

## 🖥️ Previewing screens on the Mac

`tools/screen-sim/render.sh` compiles the real `draw.cpp` / `ui.cpp` /
`battery.cpp` against host stubs and renders every screen to a PNG contact
sheet, so UI changes can be checked without flashing hardware.

```sh
tools/screen-sim/render.sh            # -> firmware/note-buddy/build/screens/sheet.png
```

The stub `millis()` is a **virtual clock** that only moves when `sim.cpp` moves
it. Anything throttled on `millis()` — the charge badge samples once a second —
will render its stale value unless the screen lambda advances `simClockMs`
first. Add a screen by appending a `{name, lambda}` pair to the `screens` vector
in `sim.cpp`.

---

---

## 🛠️ Troubleshooting

- **Device won't stay on USB for flashing** → hold BOOT button while plugging in and through the write.
- **Build error about duplicate `.cpp`** → delete any `* 2.cpp` / `* 2.h` files that macOS may have created in the `src/` tree.
- **Portal not appearing after connect** → navigate to `http://192.168.4.1` manually; some phones suppress captive-portal prompts.
- **Notes not syncing** → check that `ghon` is `true` in the portal, and that your PAT has **Contents: Read and write** on the correct repo.
- **Wrong timestamps on notes** → update `DEVICE_TZ_POSIX` in `config.h` to match your timezone and reflash.
- **Enrichment silently skipped** → confirm the correct API key is set for your chosen `enrichprov`. Check the serial monitor — the firmware logs which provider it is trying and why it skipped.
- **NVS namespace mismatch after upgrading from Forrest Note** → the namespace changed from `forrest` to `notebuddy`. Do a full flash-erase (`esptool.py erase_flash`) before flashing Note Buddy for the first time, then re-provision via the portal.
- **OTA stuck on "Connecting"** → ensure your GitHub token (`ghtok`) is set in the portal — the OTA download requires it to authenticate the release asset. Check the serial monitor for `[OTA]` log lines to see the HTTP status returned.
- **OTA flash failed** → the device stays on the current firmware automatically. Check the serial monitor for `[OTA] CDN HTTP` and `Update.begin/write/end` error strings. Most common cause is a low-battery condition mid-flash — keep the device plugged in.
- **Device crashed during a long recording** → check the serial log for `[Rec] IMPAIRED:`. If it is absent the take drained cleanly, so the reset was not the SD write path — pull the core dump (see *Reading a crash dump* above) and capture the serial log over the reproduction. Note that `record()` runs synchronously inside `loop()`, so `phonelink::loop()` and `checkBatteryWarning()` do not run during a take; nothing else services the device until it returns.
- **Audio has silent gaps in a long take** → the ring overflowed. The count is reported at the end of the take as `[Rec] IMPAIRED: N chunks dropped (ring full)`. Raising `REC_RING_LEN` in `config.h` adds depth; the cost is PSRAM, which is not the constraint at 256 KB of 8 MB.
- **Device says "REC FAIL" but a note exists** → the SD card stopped accepting writes partway through. The truncated WAV is still on the card and `repairWavHeaders()` will fix its header at next boot, but the take has a hole in it.
- **Charging bolt never appears** → charging is inferred as `Serial.isPlugged() || V > 4.30 V`. A pack that reads low because it is nearly flat will not show the bolt on battery power alone, since there is no charge-status pin on this board to say otherwise. Confirm with the `battery`/`charging` fields in the portal's device info.
