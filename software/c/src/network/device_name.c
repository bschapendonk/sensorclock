#include "network/device_name.h"

#include <stdio.h>

static char name[DEVICE_NAME_SIZE] = DEVICE_NAME_PREFIX;

void device_name_init(const uint8_t mac[6]) {
    snprintf(name, sizeof(name), DEVICE_NAME_PREFIX "-%02x%02x%02x", mac[3], mac[4], mac[5]);
}

const char *device_name_get(void) {
    return name;
}
