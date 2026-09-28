#include "nvs_migrate.h"
#include <Arduino.h>
#include <nvs.h>
#include <nvs_flash.h>

// One namespace to another, key for key. The Arduino ESP32 core exposes the
// iterator API rather than nvs_get_all_keys, so the walk is iterator-based.
namespace {
  esp_err_t copyKey(nvs_handle_t src, nvs_handle_t dst, const char* key, nvs_type_t type) {
    switch (type) {
      case NVS_TYPE_STR: {
        size_t len = 0;
        if (nvs_get_str(src, key, nullptr, &len) != ESP_OK || len == 0) return ESP_FAIL;
        char* buf = (char*)malloc(len);
        if (!buf) return ESP_ERR_NO_MEM;
        esp_err_t err = (nvs_get_str(src, key, buf, &len) == ESP_OK) ? nvs_set_str(dst, key, buf) : ESP_FAIL;
        free(buf);
        return err;
      }
      case NVS_TYPE_BLOB: {
        size_t len = 0;
        if (nvs_get_blob(src, key, nullptr, &len) != ESP_OK || len == 0) return ESP_FAIL;
        void* buf = malloc(len);
        if (!buf) return ESP_ERR_NO_MEM;
        esp_err_t err = (nvs_get_blob(src, key, buf, &len) == ESP_OK) ? nvs_set_blob(dst, key, buf, len) : ESP_FAIL;
        free(buf);
        return err;
      }
      case NVS_TYPE_U8: { uint8_t v; return nvs_get_u8(src, key, &v) == ESP_OK ? nvs_set_u8(dst, key, v) : ESP_FAIL; }
      case NVS_TYPE_I8: { int8_t v;  return nvs_get_i8(src, key, &v)  == ESP_OK ? nvs_set_i8(dst, key, v)  : ESP_FAIL; }
      case NVS_TYPE_U16:{ uint16_t v;return nvs_get_u16(src, key, &v) == ESP_OK ? nvs_set_u16(dst, key, v) : ESP_FAIL; }
      case NVS_TYPE_I16:{ int16_t v; return nvs_get_i16(src, key, &v) == ESP_OK ? nvs_set_i16(dst, key, v) : ESP_FAIL; }
      case NVS_TYPE_U32:{ uint32_t v;return nvs_get_u32(src, key, &v) == ESP_OK ? nvs_set_u32(dst, key, v) : ESP_FAIL; }
      case NVS_TYPE_I32:{ int32_t v; return nvs_get_i32(src, key, &v) == ESP_OK ? nvs_set_i32(dst, key, v) : ESP_FAIL; }
      case NVS_TYPE_U64:{ uint64_t v;return nvs_get_u64(src, key, &v) == ESP_OK ? nvs_set_u64(dst, key, v) : ESP_FAIL; }
      case NVS_TYPE_I64:{ int64_t v; return nvs_get_i64(src, key, &v) == ESP_OK ? nvs_set_i64(dst, key, v) : ESP_FAIL; }
      default: return ESP_ERR_NOT_SUPPORTED;  // ENC keys: nothing this firmware writes
    }
  }
}

int migrateNvsNamespace(const char* fromNs, const char* toNs) {
  nvs_handle_t src, dst;
  // Read-only first: NVS_READWRITE would *create* the namespace, so a device that
  // already migrated would take the full path on every boot and log every time.
  if (nvs_open(fromNs, NVS_READONLY, &src) != ESP_OK) return 0;  // nothing to migrate
  if (nvs_open(toNs, NVS_READWRITE, &dst) != ESP_OK) { nvs_close(src); return 0; }

  int moved = 0;
  nvs_iterator_t it = nullptr;
  if (nvs_entry_find_in_handle(src, NVS_TYPE_ANY, &it) == ESP_OK) {
    for (esp_err_t err = ESP_OK; err == ESP_OK; err = nvs_entry_next(&it)) {
      nvs_entry_info_t info;
      if (nvs_entry_info(it, &info) != ESP_OK) continue;
      // Never clobber a key the new namespace already has: a later boot writing
      // newer settings must not be undone by a second migration pass.
      nvs_type_t existing;
      if (nvs_find_key(dst, info.key, &existing) == ESP_OK) continue;
      if (copyKey(src, dst, info.key, info.type) == ESP_OK) moved++;
    }
  }
  nvs_release_iterator(it);

  nvs_commit(dst);
  nvs_close(dst);
  nvs_close(src);
  // Erase the old namespace last, and only once the copy is committed, so a
  // power cut mid-migration leaves the settings still readable under the old name.
  if (nvs_open(fromNs, NVS_READWRITE, &src) == ESP_OK) {
    nvs_erase_all(src);
    nvs_commit(src);
    nvs_close(src);
  }

  Serial.printf("[nvs] migrated %d key(s) from '%s' to '%s'\n", moved, fromNs, toNs);
  return moved;
}
