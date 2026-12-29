#include "timekeeping.h"

#include <stdio.h>
#include <stdlib.h>

#include "pico/mutex.h"
#include "pico/stdlib.h"

// This mutex prevents access by the two cores at the same time. It protects the
// variables below and the function localtime_r, because localtime_r keeps the
// daylight saving rules in shared memory.
auto_init_mutex(lock);

// The difference between UTC and the microsecond timer of the Pico. The timer starts
// at 0 at startup and operates continuously.
static int64_t utc_offset_us;
static bool is_set;
static uint64_t last_sync_us;

// Returns the UTC time in microseconds. Lock the mutex before you call this function.
static int64_t utc_now_us(void) {
    return utc_offset_us + (int64_t)time_us_64();
}

void timekeeping_set_time_zone(const char *posix_time_zone) {
    mutex_enter_blocking(&lock);
    setenv("TZ", posix_time_zone, 1);
    tzset();
    mutex_exit(&lock);
}

void timekeeping_set_utc(uint32_t seconds, uint32_t microseconds) {
    int64_t new_utc_us = (int64_t)seconds * 1000000 + microseconds;

    mutex_enter_blocking(&lock);
    // The step is the error of the clock since the last sync.
    int64_t step_us = new_utc_us - utc_now_us();
    bool first = !is_set;
    utc_offset_us += step_us;
    is_set = true;
    last_sync_us = time_us_64();
    mutex_exit(&lock);

    // Print after the mutex is free, because printf can be slow.
    if (first) {
        printf("ntp: first sync\n");
    } else {
        printf("ntp: synced, corrected by %lld us\n", (long long)step_us);
    }
}

uint64_t timekeeping_last_sync_us(void) {
    mutex_enter_blocking(&lock);
    uint64_t result = last_sync_us;
    mutex_exit(&lock);
    return result;
}

void timekeeping_get_utc(uint32_t *seconds, uint32_t *microseconds) {
    mutex_enter_blocking(&lock);
    int64_t now = utc_now_us();
    mutex_exit(&lock);
    // Divide the time into full seconds and the remaining microseconds.
    *seconds = (uint32_t)(now / 1000000);
    *microseconds = (uint32_t)(now % 1000000);
}

absolute_time_t timekeeping_next_multiple(uint32_t interval_us) {
    mutex_enter_blocking(&lock);
    int64_t now = utc_now_us();
    mutex_exit(&lock);
    return make_timeout_time_us(interval_us - (uint64_t)now % interval_us);
}

bool timekeeping_get_local(struct tm *local, uint32_t *milliseconds) {
    mutex_enter_blocking(&lock);
    int64_t now = utc_now_us();
    time_t seconds = (time_t)(now / 1000000);
    localtime_r(&seconds, local);
    bool result = is_set;
    mutex_exit(&lock);
    *milliseconds = (uint32_t)(now % 1000000 / 1000);
    return result;
}
