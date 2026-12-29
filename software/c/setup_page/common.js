/**
 * @file The items that more than one script uses. This script must be the first script after time_zones.js.
 */
'use strict';

/** Returns the element with this id. */
const $ = (id) => document.getElementById(id);
const NTP_FIELDS = ['ntp_server1', 'ntp_server2'];
const DNS_FIELDS = ['dns_ipv6_1', 'dns_ipv6_2', 'dns_ipv4_1', 'dns_ipv4_2'];
/** The settings in the form. The id of each element is the same as the key in settings_text.c. */
const FIELDS = [
  'wifi_ssid',
  'wifi_security',
  'time_zone_name',
  ...NTP_FIELDS,
  ...DNS_FIELDS,
  'brightness_day',
  'brightness_night',
  'night_begin_hour',
  'night_end_hour',
  'led_brightness_day',
  'led_brightness_night',
  'led_wait_effect',
  'led_sync_effect',
  'led_hour_effect',
];
/** The text for each condition of WiFi. The keys come from network.c. */
const WIFI_TEXT = {
  connecting: 'The clock connects to WiFi…',
  not_configured: 'Select a WiFi network',
  not_found: 'The clock cannot find the WiFi network',
  wrong_password: 'The clock cannot connect to WiFi. Examine the password.',
  chip_error: 'The WiFi part of the clock does not start',
};
let link = null; // The connection with the clock, or null.
let saved = {}; // The settings that are in the clock.
/** The timer for the next status message. */
let statusTimer = 0;

/**
 * Shows a message at the top of the page. Without a text, the message goes away.
 * @param {string} [text]
 */
function showNotice(text) {
  $('notice').hidden = !text;
  $('notice').textContent = text || '';
}

/**
 * Adds a line to the log in "Technical details". The log keeps the last 300 lines.
 * @param {string} line
 */
function addLog(line) {
  const log = $('log');
  log.append(`${new Date().toISOString().slice(11, 19)} UTC  ${line}\n`);
  while (log.childNodes.length > 300) log.firstChild.remove();
  log.scrollTop = log.scrollHeight;
}
