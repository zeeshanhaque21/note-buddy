#include "Arduino.h"
#include "../../config.h"
#include "../../globals.h"
#include "../../types.h"
#include "record.h"
#include "wav_header.h"
#include "SD_MMC.h"
#include "esp_heap_caps.h"
#include "notes.h"
#include "ui.h"
#include "../../sounds.h"
#include "config_store.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/ringbuf.h"
#include <string.h>

extern "C" {
#include "../../src/audio/audio_bsp.h"
}

// Flag set by the main loop (STATE_RECORDING + EV_SINGLE) to stop recording.
// The producer task and the consumer drain loop both observe this.
volatile bool g_stopRecording = false;

// Set true when record() discards a note for being under the min-rec threshold.
// Cleared at the start of every record() call so stale state never lingers.
bool g_lastRecTooShort = false;

// Note Buddy: audio capture (producer) and SD-write (consumer) run on separate
// cores connected by a PSRAM ring buffer. The producer keeps draining the I2S
// DMA at line rate so a slow SD write only grows the ring instead of dropping samples.
struct RecCtx {
  RingbufHandle_t   ring;
  volatile bool     running;
  volatile bool     finished;
};

static void recProducerTask(void* arg) {
  RecCtx* ctx = (RecCtx*)arg;
  int16_t* sbuf = (int16_t*)heap_caps_malloc(REC_BUF,   MALLOC_CAP_8BIT);
  int16_t* mbuf = (int16_t*)heap_caps_malloc(REC_BUF/2, MALLOC_CAP_8BIT);
  const int monoSamples = REC_BUF / 4;

  if (sbuf && mbuf) {
    while (ctx->running) {
      audio_playback_read((void*)sbuf, REC_BUF);
      for (int i = 0; i < monoSamples; i++) mbuf[i] = sbuf[i * 2];
      xRingbufferSend(ctx->ring, mbuf, monoSamples * 2, pdMS_TO_TICKS(1000));
    }
  }

  if (sbuf) heap_caps_free(sbuf);
  if (mbuf) heap_caps_free(mbuf);
  ctx->finished = true;
  vTaskDelete(NULL);
}

// Rewrite the 44-byte WAV header with the sample count recorded so far, then
// resume appending at the end of the data.  Called at start, every
// REC_HDR_EVERY_MS while recording, and once at the end, so a power cut loses
// at most that much header staleness (boot repair fixes the rest from the file
// size anyway).
static void writeHeader(File& f, uint32_t dataBytes) {
  uint8_t h[44];
  wavBuildHeader(h, SAMPLE_RATE, dataBytes);
  f.seek(0);
  f.write(h, 44);
  f.flush();
  f.seek(44 + dataBytes);
}

bool record() {
  g_lastRecTooShort = false;   // clear stale state from any previous call

  int num = nextNoteNumber();
  char path[64]; snprintf(path, sizeof(path), "%s/note_%03d.wav", NOTES_DIR, num);
  Serial.printf("[Rec] %s\n", path);

  File f = SD_MMC.open(path, FILE_WRITE);
  if (!f) return false;

  writeHeader(f, 0);

  RecCtx ctx;
  ctx.ring = xRingbufferCreateWithCaps(REC_RING_LEN, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
  if (!ctx.ring) { f.close(); return false; }
  ctx.running  = true;
  ctx.finished = false;

  TaskHandle_t producer = NULL;
  // Stack 6144 bytes: producer itself is lean (loop + ring send), but
  // audio_playback_read() on the S3 can have a deeper internal frame on
  // some ESP-IDF versions.  6 KB costs nothing on 8 MB PSRAM.
  if (xTaskCreatePinnedToCore(recProducerTask, "recprod", 6144, &ctx, 6, &producer, 0) != pdPASS) {
    vRingbufferDeleteWithCaps(ctx.ring);
    f.close();
    return false;
  }

  uint32_t totalMono = 0, t0 = millis();
  int      recPeak = 0;
  const uint32_t MIN_REC_MS = 1000;
  bool     btnWasDown  = false;
  uint32_t btnDownAt   = 0;

  auto drain = [&](TickType_t wait) -> bool {
    size_t got = 0;
    void* item = xRingbufferReceive(ctx.ring, &got, wait);
    if (!item) return false;
    int16_t* sp = (int16_t*)item;
    int ns = got / 2;
    for (int i = 0; i < ns; i++) { int a = abs(sp[i]); if (a > recPeak) recPeak = a; }
    size_t written = f.write((uint8_t*)item, got);
    vRingbufferReturnItem(ctx.ring, item);
    totalMono += written;
    return true;
  };

  uint32_t lastUi = 0, lastHdr = 0;
  while (!g_stopRecording && (millis() - t0 < MAX_REC_MS)) {
    drain(pdMS_TO_TICKS(40));

    uint32_t now = millis();

    // Periodic header refresh: a crash loses at most REC_HDR_EVERY_MS of sizes.
    if (now - lastHdr >= REC_HDR_EVERY_MS) {
      lastHdr = now;
      writeHeader(f, totalMono);
    }

    bool btnDown = (digitalRead(BTN_REC) == LOW);
    if (btnDown && !btnWasDown) {
      btnDownAt  = now;
      btnWasDown = true;
    } else if (!btnDown && btnWasDown) {
      uint32_t held = now - btnDownAt;
      if (held < BTN_LONG_MS && (now - t0) >= MIN_REC_MS) {
        g_stopRecording = true;
      }
      btnWasDown = false;
    }

    if (now - lastUi >= 100) {
      lastUi = now;
      int lvl = (int)((long)recPeak * 152L * 3L / 32767L);
      if (lvl > 152) lvl = 152;
      showRecordingLive(now - t0, lvl);
      recPeak = 0;
    }
  }

  ctx.running = false;
  while (!ctx.finished) drain(pdMS_TO_TICKS(50));
  while (drain(0)) {}

  vRingbufferDeleteWithCaps(ctx.ring);

  // ── Min-rec threshold ────────────────────────────────────────────────────
  // When minRecSecs() == 0 the feature is off — keep every recording.
  // When > 0, discard recordings shorter than that many seconds.
  // The file is already on disk so we close, remove, flag, and return false.
  uint8_t minSecs = cfg::minRecSecs();
  if (minSecs > 0) {
    const uint32_t minBytes = (uint32_t)minSecs * SAMPLE_RATE * 2;
    if (totalMono < minBytes) {
      f.close();
      SD_MMC.remove(path);
      g_lastRecTooShort = true;
      Serial.printf("[Rec] discarded (min-rec %us): %lu bytes < %lu min\n",
                    (unsigned)minSecs,
                    (unsigned long)totalMono,
                    (unsigned long)minBytes);
      return false;
    }
  }

  writeHeader(f, totalMono);
  f.close();

  lastRecNum = num;
  Serial.printf("[Rec] done: %lu bytes\n", (unsigned long)totalMono);
  return totalMono > 1000;
}

// Boot repair: a power cut mid-recording leaves the RIFF/data sizes stale (or
// the header never written at all).  Walk /notes and rewrite the header of any
// WAV whose declared sizes disagree with the actual file length.  Cheap: one
// 44-byte read per note, a write only for the broken ones.
int repairWavHeaders() {
  int fixed = 0;
  File dir = SD_MMC.open(NOTES_DIR);
  if (!dir || !dir.isDirectory()) return 0;

  for (File e = dir.openNextFile(); e; e = dir.openNextFile()) {
    String name = e.name();
    e.close();
    int slash = name.lastIndexOf('/');
    String base = slash >= 0 ? name.substring(slash + 1) : name;
    if (!base.endsWith(".wav")) continue;
    String path = slash >= 0 ? name : String(NOTES_DIR) + "/" + base;

    File f = SD_MMC.open(path.c_str(), "r+");
    if (!f) continue;
    uint32_t size = (uint32_t)f.size();
    uint8_t onDisk[44], hdr[44];
    if (size >= 44 && f.read(onDisk, 44) == 44 && wavHeaderFix(onDisk, size, hdr)) {
      f.seek(0);
      if (f.write(hdr, 44) == 44) {
        f.flush();
        fixed++;
        Serial.printf("[Rec] header repaired: %s (%lu bytes)\n",
                      path.c_str(), (unsigned long)size);
      }
    }
    f.close();
  }
  dir.close();
  return fixed;
}

// Walk RIFF sub-chunks to find the real PCM data offset.
// Falls back to 44 if the file doesn't look like a valid RIFF WAV.
static uint32_t wavDataOffset(File& f) {
  uint8_t id[4]; uint32_t sz;
  f.seek(0);
  if (f.read(id, 4) != 4 || memcmp(id, "RIFF", 4) != 0) return 44;
  f.read((uint8_t*)&sz, 4);
  if (f.read(id, 4) != 4 || memcmp(id, "WAVE", 4) != 0) return 44;
  while (f.available() >= 8) {
    if (f.read(id, 4) != 4) break;
    if (f.read((uint8_t*)&sz, 4) != 4) break;
    if (memcmp(id, "data", 4) == 0) return (uint32_t)f.position();
    uint32_t skip = (sz + 1) & ~1u;
    if (!f.seek(f.position() + skip)) break;
  }
  return 44;
}

bool playWavFile(const char* path) {
  File f = SD_MMC.open(path);
  if (!f) return false;
  if (f.size() <= 44) { f.close(); return false; }

  uint32_t dataOffset = wavDataOffset(f);
  f.seek(dataOffset);

  const int monoBytes = 1024;
  uint8_t* monoBuf   = (uint8_t*)heap_caps_malloc(monoBytes,     MALLOC_CAP_8BIT);
  int16_t* stereoBuf = (int16_t*)heap_caps_malloc(monoBytes * 2, MALLOC_CAP_8BIT);

  if (!monoBuf || !stereoBuf) {
    if (monoBuf)   heap_caps_free(monoBuf);
    if (stereoBuf) heap_caps_free(stereoBuf);
    f.close();
    return false;
  }

  audioPlaying = true;
  stopPlayback = false;

  noteBuddySoundSetEnabled(false);

  // Re-open the codec path after recording. The I2S DMA clock can be in a
  // degraded state after record() exits. audio_play_init() re-opens both
  // handles (idempotent) and restores sample-rate/channel config.
  audio_play_init();
  delay(20);
  audio_playback_set_vol(85);

  while (f.available() && !stopPlayback) {
    int readBytes = f.read(monoBuf, monoBytes);
    if (readBytes <= 0) break;
    if (readBytes & 1) readBytes--;

    int samples = readBytes / 2;
    int16_t* mono = (int16_t*)monoBuf;
    for (int i = 0; i < samples; i++) {
      int16_t s = mono[i];
      stereoBuf[i * 2 + 0] = s;
      stereoBuf[i * 2 + 1] = s;
    }
    audio_playback_write((void*)stereoBuf, (uint32_t)(samples * 2 * sizeof(int16_t)));

    if (digitalRead(BTN_REC) == LOW) {
      delay(20);
      if (digitalRead(BTN_REC) == LOW) {
        while (digitalRead(BTN_REC) == LOW) delay(5);
        stopPlayback = true;
      }
    }
  }

  audio_playback_set_vol(0);

  // noteBuddySoundSetEnabled(true) only flips the flag, does NOT restore the volume
  // register. Explicitly set vol so UI sounds work immediately after playback.
  noteBuddySoundSetEnabled(true);
  if (noteBuddySoundIsEnabled()) audio_playback_set_vol(75);

  heap_caps_free(monoBuf);
  heap_caps_free(stereoBuf);
  f.close();

  audioPlaying = false;
  stopPlayback = false;
  return true;
}
