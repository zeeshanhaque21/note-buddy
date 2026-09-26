// Amar Note phone link (BLE + Wi-Fi HTTP), protocol v1.
// Spec: docs/PHONE_LINK_PROTOCOL.md.
//
// Layout:
//   * bearer token + bond bookkeeping in NVS (namespace "amar")
//   * BLE GATT server (NimBLE-Arduino 2.x) started lazily, only while needed
//   * Wi-Fi STA + WebServer on :80 for bulk note transfer, 90 s idle shutdown
//
// The BLE stack is torn down (NimBLEDevice::deinit) whenever it is not needed,
// so an idle device that is not charging never pays BLE's RAM/power cost after
// boot.  All state is kept in this translation unit and exposed via phone_link.h.

#include "phone_link.h"
#include "../../config.h"
#include "../../globals.h"
#include "../../types.h"
#include "notes.h"
#include "battery.h"
#include "rtc.h"
#include "ui.h"
#include "config_store.h"

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <SD_MMC.h>
#include <esp_mac.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

#include "NimBLEDevice.h"

// ─── Protocol constants ─────────────────────────────────────────────────────
#define PL_SERVICE_UUID   "7b3e0001-8c4a-4e0f-9d7a-2f1c5a6b9e10"
#define PL_INFO_UUID      "7b3e0002-8c4a-4e0f-9d7a-2f1c5a6b9e10"
#define PL_STATUS_UUID    "7b3e0003-8c4a-4e0f-9d7a-2f1c5a6b9e10"
#define PL_COMMAND_UUID   "7b3e0004-8c4a-4e0f-9d7a-2f1c5a6b9e10"
#define PL_RESPONSE_UUID  "7b3e0005-8c4a-4e0f-9d7a-2f1c5a6b9e10"

#define PL_PROTOCOL_VER   1
#define PL_MFG_COMPANY    0xFFFF
#define PL_ADV_INTERVAL   160          // 100 ms  (0.625 ms units)
#define PL_PAIRING_MS     (3UL * 60UL * 1000UL)   // pairing mode lasts 3 minutes
#define PL_RECORD_ADV_MS  (5UL * 60UL * 1000UL)   // advertise 5 min after a save
#define PL_WIFI_IDLE_MS   (90UL * 1000UL)         // HTTP idle shutdown
#define PL_WIFI_CONNECT_MS 20000UL                // "wifi" op connect timeout

// ─── NVS ────────────────────────────────────────────────────────────────────
static Preferences plPrefs;
static const char* PL_NS       = "amar";
static const char* PL_KEY_TOKEN = "pltoken";    // 64 hex chars
static const char* PL_KEY_BOND  = "plbonded";   // 0/1 cached bond flag

// Test builds define PHONE_LINK_INSECURE_TEST=1 to drop the BLE encryption
// requirement for automated Mac testing.  Release builds never set it.
#ifdef PHONE_LINK_INSECURE_TEST
  #define PL_INSECURE 1
  #warning "PHONE_LINK_INSECURE_TEST=1: BLE encryption requirement disabled"
#else
  #define PL_INSECURE 0
#endif

// ─── State ──────────────────────────────────────────────────────────────────
static bool      s_bleUp        = false;   // NimBLE stack initialised
static bool      s_advertising  = false;
static bool      s_pairing      = false;
static uint32_t  s_pairingUntil = 0;
static uint32_t  s_advUntil     = 0;       // record-triggered advertising deadline
static uint32_t  s_passkey      = 0;
static bool      s_connected    = false;
static bool      s_bonded       = false;
static String    s_token;
static String    s_name;
static String    s_macStr;
static char      s_macSuffix[5] = "0000";

static bool      s_wifiUp       = false;
static bool      s_httpUp       = false;
static uint32_t  s_lastReqMs    = 0;
static bool      s_wifiConnecting = false;
static uint32_t  s_wifiConnectStart = 0;
static String    s_ip;
static WebServer s_http(80);
static bool      s_mdnsStarted  = false;
static uint16_t  s_pendingWifiId = 0;   // Command id awaiting a wifi_up result

static NimBLEServer*          s_server    = nullptr;
static NimBLECharacteristic*  s_statusChr = nullptr;
static NimBLECharacteristic*  s_respChr   = nullptr;

// Fired when a bond is added/removed so the cached flag and Status stay fresh.
static bool s_needBondRefresh = false;

// OTA rollback: the running image marks itself valid only after the boot
// self-test passes.  verifyRollbackLater() (defined in the .ino) returns true
// so Arduino does not auto-validate a freshly OTA'd image.
static bool     s_selfTestPassed = false;
static uint32_t s_bootMs         = 0;   // millis() at first loop tick

// ─── Forward decls ──────────────────────────────────────────────────────────
static void   bleStart();
static void   bleStop();
static void   updateAdvertising();
static void   buildAdvPayload(NimBLEAdvertisementData& adv, NimBLEAdvertisementData& scan);
static void   notifyStatus();
static void   publishStatus();
static String statusJson();
static String infoJson();
static void   httpSetupRoutes();
static void   wifiUp();
static void   wifiDown();
static bool   httpAuthorized();
static int    pendingCount();
static bool   findNoteByUid(const String& uid, int& outNum);
static void   handleCommand(const String& body);

// ════════════════════════════════════════════════════════════════════════════
//  Small helpers
// ════════════════════════════════════════════════════════════════════════════

static String randomHex(size_t bytes) {
  static const char* hex = "0123456789abcdef";
  String out;
  out.reserve(bytes * 2);
  for (size_t i = 0; i < bytes; i++) {
    uint8_t b = (uint8_t)esp_random();
    out += hex[(b >> 4) & 0x0F];
    out += hex[b & 0x0F];
  }
  return out;
}

static int pendingCount() {
  int n = 0;
  for (int i = 0; i < (int)noteIndex.size(); i++)
    if (!noteTransferred(noteIndex[i].num)) n++;
  return n;
}

// Resolve a protocol uid ("<created_unix>-<num>") to a note number.
static bool findNoteByUid(const String& uid, int& outNum) {
  int dash = uid.lastIndexOf('-');
  if (dash <= 0) return false;
  int num = uid.substring(dash + 1).toInt();
  for (int i = 0; i < (int)noteIndex.size(); i++) {
    if (noteIndex[i].num == num) {
      uint32_t created = noteCreatedUnix(num);
      String want = uid.substring(0, dash);
      if (String(created) == want) { outNum = num; return true; }
    }
  }
  return false;
}

static String noteUidFor(int num) {
  return String(noteCreatedUnix(num)) + "-" + String(num);
}

// ════════════════════════════════════════════════════════════════════════════
//  JSON builders
// ════════════════════════════════════════════════════════════════════════════

static const char* wifiStateStr() {
  if (s_wifiUp)         return "up";
  if (s_wifiConnecting) return "connecting";
  if (cfg::hasWifi())   return "down";
  return "unconfigured";
}

static String statusJson() {
  JsonDocument doc;
  doc["bat"]     = readBatteryPercent();
  doc["chg"]     = isBatteryCharging();
  doc["rec"]     = (state == STATE_RECORDING);
  doc["pending"] = pendingCount();
  doc["wifi"]    = wifiStateStr();
  doc["ip"]      = s_wifiUp ? s_ip : "";
  doc["port"]    = 80;
  doc["ssid"]    = cfg::wifiSsid();
  String out;
  serializeJson(doc, out);
  return out;
}

static String infoJson() {
  JsonDocument doc;
  doc["v"]    = PL_PROTOCOL_VER;
  doc["name"] = s_name;
  doc["fw"]   = FIRMWARE_VERSION;
  doc["mac"]  = s_macStr;

  // OTA slot state: which app partition the running image is on, and whether
  // a freshly OTA'd image is still pending the boot self-test.
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
  bool pendingVerify = false;
  const char* slot = "app0";
  if (running) {
    slot = (running->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1) ? "app1" : "app0";
    if (esp_ota_get_state_partition(running, &st) == ESP_OK) {
      pendingVerify = (st == ESP_OTA_IMG_PENDING_VERIFY);
    }
  }
  JsonObject ota = doc["ota"].to<JsonObject>();
  ota["slot"]           = slot;
  ota["pending_verify"] = pendingVerify;

  String out;
  serializeJson(doc, out);
  return out;
}

// ════════════════════════════════════════════════════════════════════════════
//  BLE
// ════════════════════════════════════════════════════════════════════════════

// ── Passkey: display-only, fixed for the pairing window ─────────────────────
static uint32_t makePasskey() {
  // 6 digits, never all-zero and never 123456 (NimBLE's sentinel default).
  uint32_t k = esp_random() % 1000000;
  if (k == 0 || k == 123456) k = 654321;
  return k;
}

class PlServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo&) override {
    s_connected = true;
    Serial.println("[phone] BLE connected");
    publishStatus();
  }

  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
    s_connected = false;
    Serial.println("[phone] BLE disconnected");
    updateAdvertising();   // resume advertising if a reason remains
    publishStatus();
  }

  // DisplayOnly: we generate the passkey the phone must enter.
  uint32_t onPassKeyDisplay() override {
    if (s_passkey == 0) s_passkey = makePasskey();
    return s_passkey;
  }

  void onAuthenticationComplete(NimBLEConnInfo& connInfo) override {
    if (!connInfo.isEncrypted()) return;   // keep waiting for the real pairing
    s_bonded        = true;
    s_pairing       = false;               // one bonded phone; pairing window closes
    plPrefs.putBool(PL_KEY_BOND, true);
    Serial.printf("[phone] bonded, passkey=%06u\n", (unsigned)s_passkey);
    publishStatus();
    // Pairing is done; drop out of pairing advertising immediately.
    updateAdvertising();
  }
};

class PlCharCallbacks : public NimBLECharacteristicCallbacks {
  void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo&, uint16_t subValue) override {
    if (subValue > 0 && s_statusChr) s_statusChr->notify();
  }

  void onWrite(NimBLECharacteristic* chr, NimBLEConnInfo& connInfo) override {
    (void)connInfo;
    std::string v = chr->getValue();
    handleCommand(String(v.c_str()));
  }

  void onRead(NimBLECharacteristic*, NimBLEConnInfo&) override {}
};

static PlServerCallbacks s_serverCb;
static PlCharCallbacks   s_charCb;

// ── Advertising payload per spec ────────────────────────────────────────────
static uint8_t advFlags() {
  uint8_t f = 0;
  if (pendingCount() > 0)         f |= 0x01;   // notes pending
  if (state == STATE_RECORDING)   f |= 0x02;   // recording
  if (s_wifiUp)                   f |= 0x04;   // wifi up
  if (s_pairing)                  f |= 0x08;   // pairing mode
  return f;
}

static void buildAdvPayload(NimBLEAdvertisementData& adv, NimBLEAdvertisementData& scan) {
  uint8_t mfg[6];
  mfg[0] = (uint8_t)(PL_MFG_COMPANY & 0xFF);
  mfg[1] = (uint8_t)((PL_MFG_COMPANY >> 8) & 0xFF);
  mfg[2] = PL_PROTOCOL_VER;
  mfg[3] = advFlags();
  int p = pendingCount(); if (p > 255) p = 255;
  mfg[4] = (uint8_t)p;
  int b = readBatteryPercent(); if (b < 0) b = 0; if (b > 100) b = 100;
  mfg[5] = (uint8_t)b;

  adv.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  adv.addServiceUUID(PL_SERVICE_UUID);
  adv.setManufacturerData(mfg, sizeof(mfg));

  scan.setName(s_name.c_str());
}

static void bleStart() {
  if (s_bleUp) return;

  NimBLEDevice::init(s_name.c_str());
  NimBLEDevice::setPower(3);            // +3 dBm is plenty for a phone in hand

  // LE Secure Connections, bonding, MITM via passkey entry; device displays.
  // In the insecure test build we keep the same GATT shape but drop the
  // encryption requirement so a plain Mac client can exercise the protocol.
  if (!PL_INSECURE) {
    NimBLEDevice::setSecurityAuth(true /*bonding*/, true /*mitm*/, true /*sc*/);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
    NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
    NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
    NimBLEDevice::setSecurityPasskey(s_passkey ? s_passkey : makePasskey());
  }

  s_server = NimBLEDevice::createServer();
  s_server->setCallbacks(&s_serverCb, false);

  NimBLEService* svc = s_server->createService(PL_SERVICE_UUID);

  NimBLECharacteristic* info = svc->createCharacteristic(
      PL_INFO_UUID, NIMBLE_PROPERTY::READ);
  info->setValue(infoJson().c_str());

  // Status/Command/Response require an encrypted link (except in test builds).
  uint32_t statusProps = NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY;
  uint32_t cmdProps    = NIMBLE_PROPERTY::WRITE;
  uint32_t respProps   = NIMBLE_PROPERTY::NOTIFY;
  if (!PL_INSECURE) {
    // Status reads and Command writes require an encrypted link.  NimBLE has no
    // NOTIFY_ENC flag: the encrypted Command write gates responses anyway.
    statusProps |= NIMBLE_PROPERTY::READ_ENC;
    cmdProps    |= NIMBLE_PROPERTY::WRITE_ENC;
  }
  s_statusChr = svc->createCharacteristic(PL_STATUS_UUID, statusProps);
  s_statusChr->setValue(statusJson().c_str());

  NimBLECharacteristic* cmd = svc->createCharacteristic(PL_COMMAND_UUID, cmdProps);
  cmd->setCallbacks(&s_charCb);

  s_respChr = svc->createCharacteristic(PL_RESPONSE_UUID, respProps);

  s_server->start();

  s_bleUp = true;
  Serial.printf("[phone] BLE up, name=%s passkey=%06u\n",
                s_name.c_str(), (unsigned)s_passkey);
}

static void bleStop() {
  if (!s_bleUp) return;
  s_advertising = false;
  s_connected   = false;
  s_server      = nullptr;
  s_statusChr   = nullptr;
  s_respChr     = nullptr;
  NimBLEDevice::deinit(true);   // true = clear stored attributes
  s_bleUp = false;
  Serial.println("[phone] BLE down");
}

static void updateAdvertising() {
  bool needAdv = s_pairing || s_connected || millis() < s_advUntil || isBatteryCharging();
  if (needAdv) bleStart();
  if (!s_bleUp) return;

  if (!needAdv) {
    if (s_advertising) {
      NimBLEDevice::getAdvertising()->stop();
      s_advertising = false;
      Serial.println("[phone] advertising stopped");
    }
    return;
  }
  if (s_connected) {
    if (s_advertising) { NimBLEDevice::getAdvertising()->stop(); s_advertising = false; }
    return;
  }

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  NimBLEAdvertisementData advData, scanData;
  buildAdvPayload(advData, scanData);
  adv->setAdvertisementData(advData);
  adv->setScanResponseData(scanData);
  adv->enableScanResponse(true);
  adv->setMinInterval(PL_ADV_INTERVAL);
  adv->setMaxInterval(PL_ADV_INTERVAL);
  if (!s_advertising) {
    adv->start();
    s_advertising = true;
    Serial.printf("[phone] advertising (flags=0x%02x pending=%d)\n",
                  advFlags(), pendingCount());
  } else {
    // Already advertising: refresh the payload in place.
    adv->start();   // NimBLE re-reads advData on start
  }
}

static void notifyStatus() {
  if (!s_statusChr) return;
  s_statusChr->setValue(statusJson().c_str());
  if (s_connected) s_statusChr->notify();
}

// Called whenever a status field may have changed.
static void publishStatus() {
  if (!s_bleUp) return;
  notifyStatus();
  // Adv payload carries pending/wifi/pairing flags: refresh when advertising.
  if (s_advertising) updateAdvertising();
}

// ════════════════════════════════════════════════════════════════════════════
//  Command handler
// ════════════════════════════════════════════════════════════════════════════

static void sendResponse(int id, bool ok, const char* err,
                         const char* k1 = nullptr, const char* v1 = nullptr) {
  JsonDocument doc;
  doc["id"] = id;
  doc["ok"] = ok;
  if (!ok && err) {
    doc["err"] = err;
  } else {
    if (k1 && v1) doc[k1] = v1;
  }
  String out;
  serializeJson(doc, out);
  if (s_respChr && s_connected) {
    s_respChr->setValue(out.c_str());
    s_respChr->notify();
  }
  Serial.printf("[phone] resp %s\n", out.c_str());
}

static void handleCommand(const String& body) {
  JsonDocument doc;
  DeserializationError e = deserializeJson(doc, body);
  int id = doc["id"] | 0;
  if (e) { sendResponse(id, false, "bad_json"); return; }

  const char* op = doc["op"] | "";

  if (!strcmp(op, "get_token")) {
    sendResponse(id, true, nullptr, "token", s_token.c_str());

  } else if (!strcmp(op, "wifi")) {
    const char* ssid = doc["ssid"] | "";
    const char* pass = doc["pass"] | "";
    if (!strlen(ssid)) { sendResponse(id, false, "wifi_failed"); return; }
    cfg::setWifi(ssid, pass);
    // Deferred: connect completes in loop().  Blocking here would stall the
    // NimBLE host task and the controller drops the link mid-command.
    wifiUp();
    if (s_wifiUp) sendResponse(id, true, nullptr, "ip", s_ip.c_str());
    else          s_pendingWifiId = (uint16_t)id;

  } else if (!strcmp(op, "wifi_up")) {
    wifiUp();
    if (s_wifiUp) sendResponse(id, true, nullptr, "ip", s_ip.c_str());
    else          s_pendingWifiId = (uint16_t)id;

  } else if (!strcmp(op, "rotate_token")) {
    phonelink::rotateToken();
    sendResponse(id, true, nullptr, "token", s_token.c_str());

  } else if (!strcmp(op, "set_time")) {
    time_t unix = (time_t)(doc["unix"] | 0);
    const char* tz = doc["tz"] | "";
    if (unix > 1700000000 && unix < 4102444800) {
      timeval tv; tv.tv_sec = unix; tv.tv_usec = 0;
      settimeofday(&tv, nullptr);
      if (strlen(tz)) { setenv("TZ", tz, 1); tzset(); }
      rtcSyncChipFromSystem();
      timeReady = true;
    }
    sendResponse(id, true, nullptr, nullptr, nullptr);

  } else if (!strcmp(op, "unpair")) {
    phonelink::unpair();
    sendResponse(id, true, nullptr, nullptr, nullptr);

  } else {
    sendResponse(id, false, "unknown_op");
  }
}

// ════════════════════════════════════════════════════════════════════════════
//  Wi-Fi + HTTP
// ════════════════════════════════════════════════════════════════════════════

static bool httpAuthorized() {
  if (!s_http.hasHeader("Authorization")) return false;
  String h = s_http.header("Authorization");
  return h == ("Bearer " + s_token);
}

static void sendErr(int code, const char* err) {
  JsonDocument doc;
  doc["err"] = err;
  String out;
  serializeJson(doc, out);
  s_http.send(code, "application/json", out);
}

static void touchWifiActivity() { s_lastReqMs = millis(); }

static void wifiUp() {
  if (s_wifiUp) { s_lastReqMs = millis(); return; }
  if (!cfg::hasWifi()) { s_httpUp = false; }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  if (cfg::hasWifi()) {
    s_wifiConnecting = true;
    s_wifiConnectStart = millis();
    WiFi.begin(cfg::wifiSsid().c_str(), cfg::wifiPass().c_str());
  }
  if (!s_httpUp) {
    httpSetupRoutes();
    s_http.begin();
    s_httpUp = true;
  }
  s_lastReqMs = millis();
}

static void wifiDown() {
  if (s_httpUp) { s_http.stop(); s_httpUp = false; }
  if (s_mdnsStarted) { MDNS.end(); s_mdnsStarted = false; }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  s_wifiUp = false;
  s_wifiConnecting = false;
  s_ip = "";
  Serial.println("[phone] wifi down (idle)");
  publishStatus();
}

// ── HTTP handlers ───────────────────────────────────────────────────────────

static void handleInfo() {
  touchWifiActivity();
  if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
  s_http.send(200, "application/json", infoJson());
}

static void handleNotes() {
  touchWifiActivity();
  if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
  bool pendingOnly = s_http.hasArg("pending") && s_http.arg("pending") == "1";

  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (int i = 0; i < (int)noteIndex.size(); i++) {
    int num = noteIndex[i].num;
    bool tr = noteTransferred(num);
    if (pendingOnly && tr) continue;
    JsonObject o = arr.add<JsonObject>();
    size_t bytes = noteWavBytes(num);
    uint32_t dataBytes = (bytes > 44) ? (uint32_t)(bytes - 44) : 0;
    o["uid"]         = noteUidFor(num);
    o["num"]         = num;
    o["created"]     = noteCreatedUnix(num);
    o["duration_ms"] = (uint32_t)((uint64_t)dataBytes * 1000UL / (SAMPLE_RATE * 2));
    o["bytes"]       = (uint32_t)bytes;
    JsonArray tg = o["tags"].to<JsonArray>();
    if (strlen(noteIndex[i].tag)) tg.add(noteIndex[i].tag);
    o["transferred"] = tr;
  }
  String out;
  serializeJson(doc, out);
  s_http.send(200, "application/json", out);
}

// A path like /api/v1/notes/<uid>/audio or /api/v1/notes/<uid> is dispatched
// here because core 3.2.0's WebServer has no brace-wildcard URI support.
// Extracts the uid segment; returns false if the path shape is wrong.
static bool parseUidPath(const String& uri, String& uid, String& tail) {
  const String prefix = "/api/v1/notes/";
  if (!uri.startsWith(prefix)) return false;
  String rest = uri.substring(prefix.length());
  int slash = rest.indexOf('/');
  if (slash < 0) { uid = rest; tail = ""; }
  else           { uid = rest.substring(0, slash); tail = rest.substring(slash + 1); }
  return uid.length() > 0;
}

static void handleAudio(const String& uid) {
  touchWifiActivity();
  if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
  if (state == STATE_RECORDING) { sendErr(503, "recording"); return; }

  int num = -1;
  if (!findNoteByUid(uid, num)) { sendErr(404, "not_found"); return; }

  String path = noteWavPath(num);
  File f = SD_MMC.open(path.c_str());
  if (!f) { sendErr(404, "not_found"); return; }
  size_t total = f.size();

  // Optional resume: a single "Range: bytes=N-".
  size_t start = 0;
  bool didRange = false;
  if (s_http.hasHeader("Range")) {
    String r = s_http.header("Range");
    int eq = r.indexOf("bytes=");
    if (eq >= 0) {
      int dash = r.indexOf('-', eq);
      long n = r.substring(eq + 6, dash >= 0 ? dash : r.length()).toInt();
      if (n > 0 && (size_t)n < total) { start = (size_t)n; didRange = true; }
    }
  }

  if (start >= total) { f.close(); sendErr(416, "range"); return; }

  if (didRange) {
    char cr[64];
    snprintf(cr, sizeof(cr), "bytes %u-%u/%u",
             (unsigned)start, (unsigned)(total - 1), (unsigned)total);
    s_http.sendHeader("Accept-Ranges", "bytes");
    s_http.sendHeader("Content-Range", cr);
    s_http.setContentLength(total - start);
    s_http.send(206, "audio/wav", "");
  } else {
    s_http.sendHeader("Accept-Ranges", "bytes");
    s_http.setContentLength(total);
    s_http.send(200, "audio/wav", "");
  }

  NetworkClient client = s_http.client();
  f.seek(start);
  uint8_t buf[1024];
  while (f.available() && client.connected()) {
    size_t n = f.read(buf, sizeof(buf));
    if (!n) break;
    if (client.write(buf, n) != n) break;
  }
  f.close();
}

static void handleAck(const String& uid) {
  touchWifiActivity();
  if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
  int num = -1;
  if (!findNoteByUid(uid, num)) { sendErr(404, "not_found"); return; }

  String title;
  if (s_http.hasArg("plain")) {
    JsonDocument doc;
    if (!deserializeJson(doc, s_http.arg("plain"))) {
      const char* t = doc["title"] | "";
      title = t;
    }
  }
  markNoteTransferred(num, title.length() ? title.c_str() : nullptr);
  publishStatus();
  s_http.send(204, "text/plain", "");
}

static void handleDelete(const String& uid) {
  touchWifiActivity();
  if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
  int num = -1;
  if (!findNoteByUid(uid, num)) { sendErr(404, "not_found"); return; }
  if (!noteTransferred(num)) { sendErr(409, "not_transferred"); return; }
  deleteNote(num);          // removes wav/txt/meta and updates the index
  publishStatus();
  s_http.send(204, "text/plain", "");
}

// Dispatcher for /api/v1/notes/<uid>[/audio].
static void handleNoteUri() {
  touchWifiActivity();
  if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
  String uid, tail;
  if (!parseUidPath(s_http.uri(), uid, tail)) { sendErr(404, "not_found"); return; }
  if (tail == "audio")      handleAudio(uid);
  else if (tail == "")      handleDelete(uid);
  else                      sendErr(404, "not_found");
}

static void handleAckUri() {
  touchWifiActivity();
  if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
  String uid, tail;
  if (!parseUidPath(s_http.uri(), uid, tail) || tail != "ack") {
    sendErr(404, "not_found"); return;
  }
  handleAck(uid);
}

// ── OTA upload ──────────────────────────────────────────────────────────────
// POST /api/v1/ota : raw app image, exact Content-Length, X-Firmware-SHA256.
// Streamed into the inactive slot while hashed; the running slot is untouched
// on any failure.  A successful upload reboots into the new (pending-verify)
// slot after 1500 ms.
static bool otaRefused() {
  if (state == STATE_RECORDING)                              { sendErr(503, "recording");    return true; }
  if (!isBatteryCharging() && readBatteryPercent() < 30)     { sendErr(409, "low_battery");  return true; }
  return false;
}

static void handleOta() {
  touchWifiActivity();
  if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
  if (otaRefused()) return;

  if (!s_http.hasHeader("Content-Length")) { sendErr(400, "bad_image"); return; }
  size_t total = (size_t)s_http.header("Content-Length").toInt();
  const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
  if (!target)                        { sendErr(400, "bad_image"); return; }
  if (total == 0 || total > target->size) { sendErr(413, "too_large"); return; }

  // Expected SHA-256 of the body, lowercase hex.
  String wantHex = s_http.hasHeader("X-Firmware-SHA256")
                     ? s_http.header("X-Firmware-SHA256") : "";
  wantHex.trim(); wantHex.toLowerCase();
  if (wantHex.length() != 64) { sendErr(400, "sha_mismatch"); return; }

  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);   // 0 = SHA-256 (not SHA-224)

  if (!Update.begin(total, U_FLASH)) {
    mbedtls_sha256_free(&sha);
    sendErr(400, "bad_image");
    return;
  }
  Update.setMD5(nullptr);   // no MD5; SHA-256 is checked here

  NetworkClient client = s_http.client();
  client.setTimeout(10);
  uint8_t buf[2048];
  size_t got = 0;
  bool ioErr = false;
  uint32_t lastRx = millis();

  while (got < total) {
    size_t want = total - got; if (want > sizeof(buf)) want = sizeof(buf);
    int n = client.read(buf, want);
    if (n > 0) {
      mbedtls_sha256_update(&sha, buf, (size_t)n);
      if (Update.write(buf, (size_t)n) != (size_t)n) { ioErr = true; break; }
      got += (size_t)n;
      lastRx = millis();
    } else if (n < 0) {
      ioErr = true; break;
    } else {
      if (millis() - lastRx > 10000) { ioErr = true; break; }   // stalled client
      delay(1);
    }
  }

  uint8_t digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);

  if (ioErr || got != total) {
    Update.abort();
    Serial.printf("[ota] read failed got=%u want=%u\n", (unsigned)got, (unsigned)total);
    sendErr(400, "bad_image");
    return;
  }

  char gotHex[65];
  static const char* hex = "0123456789abcdef";
  for (int i = 0; i < 32; i++) {
    gotHex[i * 2]     = hex[(digest[i] >> 4) & 0xF];
    gotHex[i * 2 + 1] = hex[digest[i] & 0xF];
  }
  gotHex[64] = 0;
  if (wantHex != gotHex) {
    Update.abort();
    Serial.println("[ota] sha_mismatch");
    sendErr(400, "sha_mismatch");
    return;
  }

  if (!Update.end(true)) {
    Update.abort();
    Serial.printf("[ota] end failed err=%u\n", (unsigned)Update.getError());
    sendErr(400, "bad_image");
    return;
  }
  if (!Update.isFinished()) { sendErr(400, "bad_image"); return; }

  Serial.printf("[ota] image ok (%u bytes), rebooting\n", (unsigned)got);
  JsonDocument doc;
  doc["ok"] = true;
  doc["fw"] = FIRMWARE_VERSION;
  doc["reboot_in_ms"] = 1500;
  String out; serializeJson(doc, out);
  s_http.send(200, "application/json", out);

  delay(100);
  ESP.restart();
}

static void httpSetupRoutes() {
  // Core 3.2.0 WebServer collects only Authorization and ETag by default, so
  // Range must be registered explicitly or hasHeader("Range") is always false.
  // X-Firmware-SHA256 is the same story for the OTA endpoint.
  static const char* kHeaders[] = {"Range", "X-Firmware-SHA256"};
  s_http.collectHeaders(kHeaders, 2);

  s_http.on("/api/v1/info",  HTTP_GET, handleInfo);
  s_http.on("/api/v1/notes", HTTP_GET, handleNotes);
  s_http.on("/api/v1/ota",   HTTP_POST, handleOta);
  // Core 3.2.0's Uri::canHandle is exact string equality (no brace or regex
  // matcher), so /api/v1/notes/<uid>[/audio][/ack] can never match a
  // registered URI.  Route every such path from the not-found hook instead.
  s_http.onNotFound([]() {
    touchWifiActivity();
    String uri = s_http.uri();

    if (uri.startsWith("/api/v1/notes/")) {
      if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
      if (s_http.method() == HTTP_POST)   { handleAckUri();    return; }
      if (s_http.method() == HTTP_DELETE) { handleNoteUri();   return; }
      if (s_http.method() == HTTP_GET) {
        // GET /notes/<uid>/audio only; a bare uid GET is not a route.
        String uid, tail;
        if (parseUidPath(uri, uid, tail) && tail == "audio") {
          handleAudio(uid);
        } else {
          sendErr(404, "not_found");
        }
        return;
      }
      sendErr(404, "not_found");
      return;
    }

    if (!httpAuthorized()) { sendErr(401, "unauthorized"); return; }
    sendErr(404, "not_found");
  });
}

// ════════════════════════════════════════════════════════════════════════════
//  Public API
// ════════════════════════════════════════════════════════════════════════════

namespace phonelink {

void begin() {
  plPrefs.begin(PL_NS, false);

  s_token = plPrefs.getString(PL_KEY_TOKEN, "");
  if (s_token.length() != 64) {
    s_token = randomHex(32);
    plPrefs.putString(PL_KEY_TOKEN, s_token);
    Serial.println("[phone] generated HTTP token");
  }

  s_bonded = plPrefs.getBool(PL_KEY_BOND, false);
  // NimBLE bond info is authoritative, but only after the stack is up.  If the
  // cached flag says bonded we trust it here; otherwise we verify on BLE start.

  // Wi-Fi STA MAC from eFuse, stable and independent of Wi-Fi init state.
  // WiFi.macAddress() before WiFi.mode() returns the base eFuse MAC, which is
  // the BT MAC, not the Wi-Fi MAC the phone keys on (spec requires the Wi-Fi MAC).
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char macStr[18];
  snprintf(macStr, sizeof(macStr), "%02x:%02x:%02x:%02x:%02x:%02x",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  s_macStr = macStr;
  snprintf(s_macSuffix, sizeof(s_macSuffix), "%02X%02X", mac[4], mac[5]);
  s_name = String("AmarNote-") + s_macSuffix;

  Serial.printf("[phone] name=%s mac=%s bonded=%d\n",
                s_name.c_str(), s_macStr.c_str(), (int)s_bonded);

  // First boot with no bond: pair automatically (spec: "automatically on first
  // boot when no bond exists"), for the standard 3-minute window.
  if (!s_bonded) enterPairingMode();
  updateAdvertising();
}

void loop() {
  uint32_t now = millis();

  // Pairing window expiry.
  if (s_pairing && now >= s_pairingUntil) {
    s_pairing = false;
    Serial.println("[phone] pairing window closed");
    publishStatus();
  }

  // Record-triggered advertising expiry.
  if (s_advUntil && now >= s_advUntil) {
    s_advUntil = 0;
    updateAdvertising();
  }

  // Wi-Fi connect completion.
  if (s_wifiConnecting && WiFi.status() == WL_CONNECTED) {
    s_wifiConnecting = false;
    s_wifiUp = true;
    s_ip = WiFi.localIP().toString();
    s_lastReqMs = now;
    if (s_httpUp) {
      if (s_mdnsStarted) { MDNS.end(); }
      MDNS.begin(s_name.c_str());
      MDNS.addService("amarnote", "tcp", 80);
      s_mdnsStarted = true;
    }
    Serial.printf("[phone] wifi up ip=%s\n", s_ip.c_str());
    publishStatus();
    if (s_pendingWifiId) {
      sendResponse(s_pendingWifiId, true, nullptr, "ip", s_ip.c_str());
      s_pendingWifiId = 0;
    }
  }

  // Deferred "wifi"/"wifi_up" command timeout.
  if (s_pendingWifiId && s_wifiConnectStart &&
      now - s_wifiConnectStart >= PL_WIFI_CONNECT_MS) {
    s_wifiConnecting = false;
    sendResponse(s_pendingWifiId, false, "wifi_failed");
    s_pendingWifiId = 0;
    publishStatus();
  }

  // Serve HTTP while up.
  if (s_httpUp) s_http.handleClient();

  // Wi-Fi idle shutdown (but never while recording).  Re-read millis(): a
  // handler just served may have updated s_lastReqMs past `now`, and the
  // unsigned subtraction would underflow into a spurious immediate shutdown.
  now = millis();
  if (s_wifiUp && state != STATE_RECORDING && now - s_lastReqMs >= PL_WIFI_IDLE_MS) {
    wifiDown();
  }

  // Re-evaluate advertising lazily (cheap: only touches NimBLE when it flips).
  static uint32_t lastAdvCheck = 0;
  if (now - lastAdvCheck > 3000) {
    lastAdvCheck = now;
    bool usb = isBatteryCharging();
    if (usb && !s_advertising) updateAdvertising();
    else if (!usb && !s_pairing && !s_connected && s_advUntil == 0 && s_advertising) {
      updateAdvertising();   // handles stop()
    }
  }
}

uint32_t enterPairingMode() {
  s_passkey = makePasskey();
  s_pairing = true;
  s_pairingUntil = millis() + PL_PAIRING_MS;
  NimBLEDevice::setSecurityPasskey(s_passkey);
  bleStart();
  updateAdvertising();
  Serial.printf("[phone] pairing mode passkey=%06u\n", (unsigned)s_passkey);
  publishStatus();
  return s_passkey;
}

void exitPairingMode() {
  if (!s_pairing) return;
  s_pairing = false;
  updateAdvertising();
}

bool isPairing()      { return s_pairing; }
bool isAdvertising()  { return s_advertising; }

LinkState getState() {
  LinkState ls;
  ls.bonded    = s_bonded;
  ls.connected = s_connected;
  ls.wifiUp    = s_wifiUp;
  ls.ip        = s_ip;
  ls.name      = s_name;
  ls.pending   = pendingCount();
  ls.passkey   = s_pairing ? s_passkey : 0;
  return ls;
}

String statusLine() {
  if (s_pairing)   return String("Pair ") + String(s_passkey);
  if (s_connected) return s_wifiUp ? ("Linked " + s_ip) : "Linked";
  if (s_bonded)    return "Paired";
  return "Not paired";
}

void notifyNoteSaved() {
  // Advertise for 5 minutes so the phone can fetch the fresh note.
  s_advUntil = millis() + PL_RECORD_ADV_MS;
  updateAdvertising();
  publishStatus();
}

bool recordingActive() { return state == STATE_RECORDING; }

void unpair() {
  NimBLEDevice::deleteAllBonds();
  s_bonded = false;
  s_pairing = false;
  plPrefs.putBool(PL_KEY_BOND, false);
  plPrefs.remove(PL_KEY_TOKEN);
  s_token = randomHex(32);
  plPrefs.putString(PL_KEY_TOKEN, s_token);
  Serial.println("[phone] unpaired, bond + token cleared");
  publishStatus();
}

String rotateToken() {
  s_token = randomHex(32);
  plPrefs.putString(PL_KEY_TOKEN, s_token);
  Serial.println("[phone] token rotated");
  return s_token;
}

String token() { return s_token; }

// ── OTA rollback self-test ──────────────────────────────────────────────────
// The image boots in pending-verify state.  Mark it valid only once display,
// SD and BLE are all up and the main loop has run for 30 s.  A crash or reset
// before this leaves the pending flag set, so the bootloader reverts.
bool selfTestPassed() { return s_selfTestPassed; }

void loopSelfTest() {
  if (s_selfTestPassed) return;
  if (s_bootMs == 0) s_bootMs = millis();

  bool displayOk = (display != nullptr);
  bool sdOk      = SD_MMC.totalBytes() > 0;
  bool bleOk     = s_bleUp;   // BLE started (pairing/advertising or connected)
  bool alive30s  = (millis() - s_bootMs) >= 30000UL;

  if (displayOk && sdOk && bleOk && alive30s) {
    esp_err_t e = esp_ota_mark_app_valid_cancel_rollback();
    s_selfTestPassed = true;
    Serial.printf("[ota] self-test passed, app marked valid (err=%d)\n", (int)e);
  }
}

}  // namespace phonelink
