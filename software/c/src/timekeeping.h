#pragma once

// This module keeps the time. The two cores can use these functions at the same time.

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

// Sets the time zone, in POSIX format.
void timekeeping_set_time_zone(const char *posix_time_zone);

// The NTP client of lwIP calls these two functions. Refer to lwipopts.h.
void timekeeping_set_utc(uint32_t seconds, uint32_t microseconds);
void timekeeping_get_utc(uint32_t *seconds, uint32_t *microseconds);

// Returns the time of the last sync, in microseconds after the startup of the Pico.
// Returns 0 if there was no sync.
uint64_t timekeeping_last_sync_us(void);

// Gets the local time. Returns false before the first sync.
bool timekeeping_get_local(struct tm *local, uint32_t *milliseconds);
