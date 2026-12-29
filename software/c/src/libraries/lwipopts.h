#pragma once

// This file contains the settings of the lwIP network stack. The values are the same as in the
// official Pico examples (lwipopts_examples_common.h), if there is no comment.

#include <stdint.h>

// There is no operating system. The firmware uses only the callback functions of lwIP.
#define NO_SYS 1
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0

// The memory for network data, in bytes, and the number of buffers and timers. The NTP
// client needs more timers than the default.
#define MEM_ALIGNMENT 4
#define MEM_SIZE 4000
#define PBUF_POOL_SIZE 24
#define MEMP_NUM_SYS_TIMEOUT (LWIP_NUM_SYS_TIMEOUT_INTERNAL + 3)
#define MEMP_NUM_UDP_PCB 8

#define LWIP_IPV4 1
#define LWIP_IPV6 1
// One link-local address and a maximum of three addresses from the router.
#define LWIP_IPV6_NUM_ADDRESSES 4

// DHCP and NTP use UDP. Thus TCP is not necessary.
#define LWIP_TCP 0
#define LWIP_DHCP 1
// Do not examine if a different device uses the address. This check takes some seconds.
#define LWIP_DHCP_DOES_ACD_CHECK 0
#define LWIP_CHKSUM_ALGORITHM 3
// The firmware has its own DNS client (dns_client.c), because the client of lwIP gives only one
// address of a name.
#define LWIP_DNS 0
#define LWIP_NETIF_HOSTNAME 1
// The WiFi driver needs each packet in one buffer.
#define LWIP_NETIF_TX_SINGLE_PBUF 1

// The NTP client calls these functions in timekeeping.c.
void timekeeping_set_utc(uint32_t seconds, uint32_t microseconds);
void timekeeping_get_utc(uint32_t *seconds, uint32_t *microseconds);

// ntp.c starts each sync. Thus lwIP does not have to repeat it.
#define SNTP_UPDATE_DELAY (24 * 60 * 60 * 1000)
// If there is no answer, wait 5 seconds and send a new request. Each time, the wait is two
// times longer.
#define SNTP_RECV_TIMEOUT 5000
#define SNTP_RETRY_TIMEOUT 5000
#define SNTP_RETRY_TIMEOUT_MAX 150000
// Send the first request immediately.
#define SNTP_STARTUP_DELAY 0
// Accept an answer only if it comes from the server and agrees with the request.
#define SNTP_CHECK_RESPONSE 2
// Correct the time for the delay of the network.
#define SNTP_COMP_ROUNDTRIP 1
#define SNTP_SET_SYSTEM_TIME_US(sec, us) timekeeping_set_utc(sec, us)
#define SNTP_GET_SYSTEM_TIME(sec, us) timekeeping_get_utc(&(sec), &(us))

// Examine each packet before lwIP uses it. Refer to ntp_filter.h.
#define LWIP_HOOK_FILENAME "network/ntp_filter.h"
#define LWIP_HOOK_IP4_INPUT(packet, netif) ntp_filter_input(packet)
#define LWIP_HOOK_IP6_INPUT(packet, netif) ntp_filter_input(packet)
