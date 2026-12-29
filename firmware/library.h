#pragma once

#include <Preferences.h>
#include <esp_crc.h>
#include <esp_partition.h>
#include <memory>

#include "gallery.h"

constexpr size_t kImageCount = sizeof(gallery) / sizeof(gallery[0]);
constexpr size_t kBytes = sizeof(gallery[0]);
constexpr unsigned kFirstAdded = 65, kCapacity = 32, kLast = kFirstAdded + kCapacity - 1;
constexpr uint16_t kMinMinutes = 5, kMaxMinutes = 23 * 60;
static_assert(kImageCount > 0 && kImageCount < kFirstAdded);
static_assert(kIntervalMinutes >= kMinMinutes && kIntervalMinutes <= kMaxMinutes);

// Stable IDs keep selections intact when an added print is removed.
struct Rotation {
  uint16_t minutes;
  uint8_t enabled[kLast + 1];

  unsigned after(unsigned current) const {
    for (unsigned i = 0; i < kLast; ++i) {
      const unsigned id = (current + i) % kLast + 1;
      if (enabled[id]) return id;
    }
    return 0;
  }
};

bool validMinutes(long value) {
  return value >= kMinMinutes && value <= kMaxMinutes;
}

void loadRotation(Rotation &r) {
  Preferences prefs;
  r = {};
  r.minutes = kIntervalMinutes;
  if (prefs.begin("frame", true)) {
    if (prefs.getBytesLength("rotation") == sizeof(r) &&
        prefs.getBytes("rotation", &r, sizeof(r)) == sizeof(r) && validMinutes(r.minutes)) {
      for (unsigned id = kImageCount + 1; id < kFirstAdded; ++id) r.enabled[id] = 0;
      if (r.after(0)) return;
    }
    // Upgrade from interval-only firmware without losing the saved period.
    r = {};
    const auto old = prefs.getUShort("minutes", kIntervalMinutes);
    r.minutes = validMinutes(old) ? old : kIntervalMinutes;
  }
  for (unsigned id = 1; id <= kImageCount; ++id) r.enabled[id] = 1;
}

bool storeRotation(Rotation &r, const Rotation &value) {
  if (r.minutes == value.minutes && !memcmp(r.enabled, value.enabled, sizeof(r.enabled))) return true;
  Preferences prefs;
  if (!prefs.begin("frame", false) ||
      prefs.putBytes("rotation", &value, sizeof(value)) != sizeof(value)) return false;
  r = value;
  return true;
}

namespace prints {
// Reserve fixed, sector-aligned slots in the unused data partition. Never mount
// it as FAT or erase an existing filesystem. The first import checks for a blank
// partition before claiming it. Playback reads one slot with no flash writes.
constexpr size_t kSector = 4096, kSlot = 8 * kSector;
constexpr char kSignature[] = "Sputnik prints v1";
struct Caption {
  uint32_t museum;
  char title[193], artist[97];
};
struct Record {
  Caption caption;
  uint8_t pixels[kBytes];
  uint32_t checksum;

  uint32_t crc() const {
    return esp_crc32_le(0, reinterpret_cast<const uint8_t *>(this), offsetof(Record, checksum));
  }
};
static_assert(sizeof(Record) <= kSlot);

const esp_partition_t *partition() {
  static const auto part = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "ffat");
  return part && part->size >= kSector + kSlot * kCapacity && !part->encrypted ? part : nullptr;
}

bool ready(bool claim = false) {
  const auto part = partition();
  char signature[sizeof(kSignature)];
  if (!part || esp_partition_read(part, 0, signature, sizeof(signature)) != ESP_OK) return false;
  if (!memcmp(signature, kSignature, sizeof(signature))) return true;
  if (!claim) return false;
  std::unique_ptr<uint8_t[]> bytes(new (std::nothrow) uint8_t[kSector]);
  if (!bytes) return false;
  for (size_t offset = 0; offset < part->size; offset += kSector) {
    if (esp_partition_read(part, offset, bytes.get(), kSector) != ESP_OK) return false;
    for (size_t i = 0; i < kSector; ++i) if (bytes[i] != 0xff) return false;
  }
  return esp_partition_write(part, 0, kSignature, sizeof(kSignature)) == ESP_OK;
}

size_t offset(unsigned id) {
  return kSector + (id - kFirstAdded) * kSlot;
}

bool read(unsigned id, Record &out) {
  if (id < kFirstAdded || id > kLast || !ready()) return false;
  return esp_partition_read(partition(), offset(id), &out, sizeof(out)) == ESP_OK &&
         out.caption.title[0] && !out.caption.title[192] && !out.caption.artist[96] &&
         out.checksum == out.crc();
}

bool validPixels(const uint8_t *pixels) {
  for (size_t i = 0; i < kBytes; ++i) {
    const uint8_t hi = pixels[i] >> 4, lo = pixels[i] & 15;
    if (hi > 6 || lo > 6 || hi == 4 || lo == 4) return false;
  }
  return true;
}

bool erase(unsigned id) {
  return id >= kFirstAdded && id <= kLast && ready() &&
         esp_partition_erase_range(partition(), offset(id), kSlot) == ESP_OK;
}

bool write(unsigned id, Record &record) {
  if (!validPixels(record.pixels) || !ready(true) || !erase(id)) return false;
  record.checksum = record.crc();
  // The trailing CRC makes a partially written slot invisible after power loss.
  return esp_partition_write(partition(), offset(id), &record, sizeof(record)) == ESP_OK &&
         read(id, record);
}
}  // namespace prints
