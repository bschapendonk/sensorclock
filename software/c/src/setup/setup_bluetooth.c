#include "setup/setup_bluetooth.h"

#include <stdio.h>
#include <string.h>

#include "bluetooth_service.h"
#include "btstack.h"
#include "btstack_ring_buffer.h"
#include "config.h"
#include "network/device_name.h"
#include "pico/stdlib.h"
#include "setup/setup.h"

#define RX_HANDLE ATT_CHARACTERISTIC_6E400002_B5A3_F393_E0A9_E50E24DCCA9E_01_VALUE_HANDLE
#define TX_HANDLE ATT_CHARACTERISTIC_6E400003_B5A3_F393_E0A9_E50E24DCCA9E_01_VALUE_HANDLE
#define TX_CONFIGURATION_HANDLE ATT_CHARACTERISTIC_6E400003_B5A3_F393_E0A9_E50E24DCCA9E_01_CLIENT_CONFIGURATION_HANDLE

#define ATT_HEADER_SIZE 3
#define DEFAULT_MTU 23

// Packets that a computer receives when it searches for devices. The first one contains the
// service, and the second one contains the name.
static const uint8_t ADVERTISEMENT[] = {
    0x02, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    0x11, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS,
    0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, 0x93, 0xF3, 0xA3, 0xB5, 0x01, 0x00, 0x40, 0x6E,
};
static uint8_t scan_response[2 + DEVICE_NAME_SIZE - 1];

static btstack_packet_callback_registration_t hci_registration;
static btstack_packet_callback_registration_t sm_registration;

static bool ready;
static bool enabled;
// Bluetooth stops at this time if there is no connection. Only the button and a computer with a
// correct PIN can change it. Thus an unknown computer cannot keep Bluetooth on.
static absolute_time_t off_time;
// The user must type the PIN before this time.
static absolute_time_t pairing_end_time;
static int32_t pin = BLUETOOTH_NO_PIN;

static hci_con_handle_t connection = HCI_CON_HANDLE_INVALID;
// The page is connected and the connection is encrypted.
static bool page_connected;

// The received bytes. The callback functions of BTstack write them, and bluetooth_poll reads
// them. The two run in the main loop.
static setup_input_t input;
static uint8_t receive_storage[1024];
static btstack_ring_buffer_t receive_buffer;

static uint8_t send_storage[6144];
static btstack_ring_buffer_t send_buffer;

// Puts the name of the clock in the second packet.
static void set_advertised_name(void) {
    const char *name = device_name_get();
    size_t length = strlen(name);
    scan_response[0] = (uint8_t)(length + 1);
    scan_response[1] = BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME;
    memcpy(&scan_response[2], name, length);
    gap_scan_response_set_data((uint8_t)(length + 2), scan_response);
}

// Removes all data of the previous connection.
static void reset_connection(void) {
    connection = HCI_CON_HANDLE_INVALID;
    page_connected = false;
    pin = BLUETOOTH_NO_PIN;
    btstack_ring_buffer_init(&receive_buffer, receive_storage, sizeof(receive_storage));
    btstack_ring_buffer_init(&send_buffer, send_storage, sizeof(send_storage));
    setup_input_reset(&input);
}

// BTstack calls this function when it can send a packet.
static void send_next_packet(void) {
    if (!page_connected || btstack_ring_buffer_empty(&send_buffer)) {
        return;
    }
    uint8_t packet[512];
    uint32_t length;
    btstack_ring_buffer_read(&send_buffer, packet, MIN(sizeof(packet), bluetooth_max_write()), &length);
    att_server_notify(connection, TX_HANDLE, packet, (uint16_t)length);
    if (!btstack_ring_buffer_empty(&send_buffer)) {
        att_server_request_can_send_now_event(connection);
    }
}

void bluetooth_send_line(const char *text) {
    size_t length = strlen(text);
    if (!page_connected || btstack_ring_buffer_bytes_free(&send_buffer) < length + 1) {
        return;
    }
    btstack_ring_buffer_write(&send_buffer, (uint8_t *)text, length);
    btstack_ring_buffer_write(&send_buffer, (uint8_t *)"\n", 1);
    att_server_request_can_send_now_event(connection);
}

size_t bluetooth_max_write(void) {
    return (page_connected ? att_server_get_mtu(connection) : DEFAULT_MTU) - ATT_HEADER_SIZE;
}

// BTstack calls this function when the computer reads a characteristic. The page reads the
// second characteristic only to start the encryption. Thus there is no data.
static uint16_t read_callback(hci_con_handle_t handle, uint16_t attribute, uint16_t offset, uint8_t *buffer, uint16_t size) {
    (void)handle;
    if (attribute == ATT_CHARACTERISTIC_GAP_DEVICE_NAME_01_VALUE_HANDLE) {
        const char *name = device_name_get();
        return att_read_callback_handle_blob((const uint8_t *)name, (uint16_t)strlen(name), offset, buffer, size);
    }
    return 0;
}

// BTstack calls this function when the computer writes data. BTstack permits this only if the
// connection is encrypted and if the user typed the PIN. Refer to bluetooth_service.gatt.
static int write_callback(hci_con_handle_t handle, uint16_t attribute, uint16_t mode, uint16_t offset, uint8_t *data,
                          uint16_t size) {
    if (handle != connection || mode != ATT_TRANSACTION_MODE_NONE || offset != 0) {
        return mode == ATT_TRANSACTION_MODE_NONE ? 0 : ATT_ERROR_REQUEST_NOT_SUPPORTED;
    }
    if (attribute == TX_CONFIGURATION_HANDLE && size >= 2) {
        page_connected = little_endian_read_16(data, 0) == GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION;
        printf("bluetooth: the setup page %s\n", page_connected ? "is connected" : "stopped");
    } else if (attribute == RX_HANDLE) {
        if (btstack_ring_buffer_write(&receive_buffer, data, size) != ERROR_CODE_SUCCESS) {
            return ATT_ERROR_INSUFFICIENT_RESOURCES;
        }
    }
    return 0;
}

// BTstack calls this function when Bluetooth starts, when a computer connects or disconnects, and when it can
// send a packet.
static void handle_connection_event(uint8_t type, uint16_t channel, uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (type != HCI_EVENT_PACKET) {
        return;
    }
    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING && enabled) {
                set_advertised_name();
                bd_addr_t no_address = {0};
                // Send a packet each 100 ms (160 * 0.625 ms).
                gap_advertisements_set_params(160, 160, 0, 0, no_address, 0x07, 0x00);
                gap_advertisements_set_data(sizeof(ADVERTISEMENT), (uint8_t *)ADVERTISEMENT);
                gap_advertisements_enable(1);
                printf("bluetooth: on, the name is %s\n", device_name_get());
            }
            break;
        case HCI_EVENT_META_GAP:
            if (hci_event_gap_meta_get_subevent_code(packet) == GAP_SUBEVENT_LE_CONNECTION_COMPLETE &&
                gap_subevent_le_connection_complete_get_status(packet) == ERROR_CODE_SUCCESS) {
                reset_connection();
                connection = gap_subevent_le_connection_complete_get_connection_handle(packet);
                // The user must type the PIN before this time. The computer starts the pairing. If the
                // clock starts it, Windows does the pairing itself and Chrome cannot ask for the PIN.
                pairing_end_time = make_timeout_time_ms(BLUETOOTH_PAIRING_TIMEOUT_MS);
                printf("bluetooth: a computer is connected\n");
            }
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (connection != HCI_CON_HANDLE_INVALID) {
                printf("bluetooth: the connection stopped\n");
                if (page_connected) {
                    // Let the user connect again.
                    off_time = make_timeout_time_ms(BLUETOOTH_ON_TIME_MS);
                }
                reset_connection();
            }
            break;
        case ATT_EVENT_CAN_SEND_NOW:
            send_next_packet();
            break;
        default:
            break;
    }
}

// BTstack calls this function for each step of the pairing.
static void handle_pairing_event(uint8_t type, uint16_t channel, uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (type != HCI_EVENT_PACKET) {
        return;
    }
    switch (hci_event_packet_get_type(packet)) {
        case SM_EVENT_PASSKEY_DISPLAY_NUMBER:
            pin = (int32_t)sm_event_passkey_display_number_get_passkey(packet);
            printf("bluetooth: the display shows the PIN\n");
            break;
        case SM_EVENT_PASSKEY_DISPLAY_CANCEL:
            pin = BLUETOOTH_NO_PIN;
            break;
        case SM_EVENT_PAIRING_COMPLETE: {
            pin = BLUETOOTH_NO_PIN;
            uint8_t status = sm_event_pairing_complete_get_status(packet);
            if (status == ERROR_CODE_SUCCESS) {
                printf("bluetooth: the PIN is correct\n");
            } else {
                printf("bluetooth: pairing failed (status %u, reason %u)\n", status, sm_event_pairing_complete_get_reason(packet));
                gap_disconnect(sm_event_pairing_complete_get_handle(packet));
            }
            break;
        }
        default:
            break;
    }
}

void bluetooth_init(void) {
    l2cap_init();
    sm_init();
    // The clock can only show a PIN. Accept only connections with the newest type of encryption
    // and with a PIN.
    sm_set_io_capabilities(IO_CAPABILITY_DISPLAY_ONLY);
    // BTstack accepts all pairing methods by default. One of them ("out of band") uses a secret that
    // the clock does not have. BTstack then uses zeros, and a computer can connect without the PIN.
    sm_set_accepted_stk_generation_methods(SM_STK_GENERATION_METHOD_PASSKEY);
    sm_set_secure_connections_only_mode(true);
    sm_set_authentication_requirements(SM_AUTHREQ_SECURE_CONNECTION | SM_AUTHREQ_MITM_PROTECTION | SM_AUTHREQ_BONDING);
    att_server_init(profile_data, read_callback, write_callback);

    hci_registration.callback = handle_connection_event;
    hci_add_event_handler(&hci_registration);
    sm_registration.callback = handle_pairing_event;
    sm_add_event_handler(&sm_registration);
    att_server_register_packet_handler(handle_connection_event);

    reset_connection();
    ready = true;
}

void bluetooth_deinit(void) {
    if (!ready) {
        return;
    }
    ready = false;
    enabled = false;
    reset_connection();
    att_server_deinit();
    sm_deinit();
    l2cap_deinit();
}

void bluetooth_enable(bool enable) {
    if (!ready) {
        return;
    }
    off_time = make_timeout_time_ms(BLUETOOTH_ON_TIME_MS);
    if (enable == enabled) {
        return;
    }
    enabled = enable;
    if (enable) {
        hci_power_control(HCI_POWER_ON);
    } else {
        gap_advertisements_enable(0);
        hci_power_control(HCI_POWER_OFF);
        reset_connection();
        printf("bluetooth: off\n");
    }
}

bool bluetooth_is_enabled(void) {
    return enabled;
}

int32_t bluetooth_pin(void) {
    return pin;
}

void bluetooth_poll(void) {
    if (!btstack_ring_buffer_empty(&receive_buffer)) {
        // Read one character at a time, because a message can stop Bluetooth and clear the buffer.
        uint8_t c;
        uint32_t length;
        while (btstack_ring_buffer_read(&receive_buffer, &c, 1, &length), length == 1) {
            setup_input_add(&input, (char)c, bluetooth_send_line);
        }
        // The data can contain the WiFi password. Do not keep it.
        memset(receive_storage, 0, sizeof(receive_storage));
    }

    if (!enabled || page_connected) {
        return;
    }
    if (connection != HCI_CON_HANDLE_INVALID) {
        if (time_reached(pairing_end_time)) {
            // The user did not type the PIN. Give the connection some time to stop.
            pairing_end_time = make_timeout_time_ms(BLUETOOTH_PAIRING_TIMEOUT_MS);
            gap_disconnect(connection);
        }
    } else if (time_reached(off_time)) {
        bluetooth_enable(false);
    }
}
