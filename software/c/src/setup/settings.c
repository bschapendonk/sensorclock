#include "setup/settings.h"

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "hardware/flash.h"
#include "pico/btstack_flash_bank.h"
#include "pico/flash.h"
#include "pico/mutex.h"
#include "pico/stdlib.h"

// The settings are near the end of the flash memory. A firmware update does not write to
// this area. They are directly before the area of the Bluetooth stack.
#define SLOT_COUNT 2
#define SLOTS_OFFSET (PICO_FLASH_BANK_STORAGE_OFFSET - SLOT_COUNT * FLASH_SECTOR_SIZE)
// The clocks contain settings at this location. Thus a different SDK must not change it.
_Static_assert(SLOTS_OFFSET == PICO_FLASH_SIZE_BYTES - 4 * FLASH_SECTOR_SIZE, "The location of the settings changed");
#define RECORD_MAGIC 0x4B434C43u

// One set of settings in the flash memory. There are two slots. A new record goes into the
// slot with the oldest record. Thus one correct record always stays available if the power
// fails during the write operation.
typedef struct {
    uint32_t magic;
    uint32_t sequence; // The record with the highest number is the newest record.
    uint32_t checksum; // The checksum of the text.
    char text[SETTINGS_TEXT_SIZE];
} record_t;

#define RECORD_FLASH_SIZE ((sizeof(record_t) + FLASH_PAGE_SIZE - 1) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE)
_Static_assert(RECORD_FLASH_SIZE <= FLASH_SECTOR_SIZE, "The settings must fit in one sector");

static settings_t current;
// Core 1 reads the display settings, and core 0 changes them.
auto_init_mutex(display_lock);

static const settings_t DEFAULTS = {
    .wifi_security = WIFI_SECURITY_WPA2,
    .dns_ipv6_1 = DEFAULT_DNS_IPV6_1,
    .dns_ipv6_2 = DEFAULT_DNS_IPV6_2,
    .dns_ipv4_1 = DEFAULT_DNS_IPV4_1,
    .dns_ipv4_2 = DEFAULT_DNS_IPV4_2,
    .time_zone_name = DEFAULT_TIME_ZONE_NAME,
    .time_zone = DEFAULT_TIME_ZONE,
    .display =
        {
            .brightness_day = DEFAULT_BRIGHTNESS_DAY,
            .brightness_night = DEFAULT_BRIGHTNESS_NIGHT,
            .night_begin_hour = DEFAULT_NIGHT_BEGIN_HOUR,
            .night_end_hour = DEFAULT_NIGHT_END_HOUR,
            .led_brightness_day = DEFAULT_LED_BRIGHTNESS_DAY,
            .led_brightness_night = DEFAULT_LED_BRIGHTNESS_NIGHT,
            .led_wait_effect = 1,
            .led_sync_effect = 1,
            .led_hour_effect = 1,
        },
};

// Calculates the FNV-1a checksum of a text.
static uint32_t checksum(const char *text) {
    uint32_t hash = 2166136261u;
    while (*text) {
        hash = (hash ^ (uint8_t)*text++) * 16777619u;
    }
    return hash;
}

// Returns the location of a slot in the flash memory.
static uint32_t slot_offset(int slot) {
    return SLOTS_OFFSET + (uint32_t)slot * FLASH_SECTOR_SIZE;
}

// Returns the record in a slot. The program can read the flash memory as usual memory.
static const record_t *slot_record(int slot) {
    return (const record_t *)(XIP_BASE + slot_offset(slot));
}

// Returns true if the record is complete and has no errors.
static bool record_is_valid(const record_t *record) {
    return record->magic == RECORD_MAGIC && memchr(record->text, '\0', sizeof(record->text)) &&
           record->checksum == checksum(record->text);
}

// Returns the slot with the newest correct record, or -1 if there is none.
static int newest_slot(void) {
    int newest = -1;
    for (int i = 0; i < SLOT_COUNT; i++) {
        if (record_is_valid(slot_record(i)) &&
            (newest < 0 || slot_record(i)->sequence > slot_record(newest)->sequence)) {
            newest = i;
        }
    }
    return newest;
}

void settings_init(void) {
    current = DEFAULTS;
    int slot = newest_slot();
    if (slot < 0) {
        printf("settings: none, the defaults apply\n");
        return;
    }
    const char *error = settings_parse(slot_record(slot)->text, &current);
    if (error) {
        printf("settings: incorrect value for %s\n", error);
    }
}

const settings_t *settings_get(void) {
    return &current;
}

void settings_get_display(display_settings_t *display) {
    mutex_enter_blocking(&display_lock);
    *display = current.display;
    mutex_exit(&display_lock);
}

typedef struct {
    uint32_t offset;
    const uint8_t *data;
} flash_write_t;

// The flash memory is not available for code during this function. Core 1 stops for this
// time, and the interrupts are off.
static void write_flash(void *parameter) {
    const flash_write_t *write = parameter;
    flash_range_erase(write->offset, FLASH_SECTOR_SIZE);
    flash_range_program(write->offset, write->data, RECORD_FLASH_SIZE);
}

bool settings_save(const settings_t *settings) {
    static union {
        record_t record;
        uint8_t bytes[RECORD_FLASH_SIZE];
    } buffer;

    mutex_enter_blocking(&display_lock);
    current = *settings;
    mutex_exit(&display_lock);

    // Write to the other slot. The newest record stays available if the power fails.
    int newest = newest_slot();
    int target = newest < 0 ? 0 : (newest + 1) % SLOT_COUNT;

    memset(&buffer, 0, sizeof(buffer));
    buffer.record.magic = RECORD_MAGIC;
    buffer.record.sequence = newest < 0 ? 1 : slot_record(newest)->sequence + 1;
    if (!settings_format(settings, true, buffer.record.text, sizeof(buffer.record.text))) {
        return false;
    }
    buffer.record.checksum = checksum(buffer.record.text);

    // Write the record, and then compare the flash memory with it.
    flash_write_t write = {slot_offset(target), buffer.bytes};
    int result = flash_safe_execute(write_flash, &write, FLASH_TIMEOUT_MS);
    bool ok = result == PICO_OK && memcmp(slot_record(target), &buffer.record, sizeof(record_t)) == 0;
    // Do not keep the password in a second location.
    memset(&buffer, 0, sizeof(buffer));
    return ok;
}

// Erases the settings and also the area of the Bluetooth stack.
static void erase_flash(void *parameter) {
    (void)parameter;
    flash_range_erase(SLOTS_OFFSET, PICO_FLASH_SIZE_BYTES - SLOTS_OFFSET);
}

bool settings_factory_reset(void) {
    mutex_enter_blocking(&display_lock);
    current = DEFAULTS;
    mutex_exit(&display_lock);

    int result = flash_safe_execute(erase_flash, NULL, FLASH_TIMEOUT_MS);

    // An erased flash memory contains only 1 bits.
    const uint32_t *words = (const uint32_t *)(XIP_BASE + SLOTS_OFFSET);
    for (size_t i = 0; i < (PICO_FLASH_SIZE_BYTES - SLOTS_OFFSET) / sizeof(uint32_t); i++) {
        if (words[i] != 0xFFFFFFFFu) {
            return false;
        }
    }
    return result == PICO_OK;
}
