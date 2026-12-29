/**
 * @file The form with the settings, and the bar with the changes that are not saved.
 */
'use strict';

/** The name of each setting in the list of changes. */
const LABELS = {
  wifi_ssid: 'WiFi',
  wifi_password: 'WiFi',
  wifi_security: 'WiFi',
  time_zone_name: 'time zone',
  ntp_server1: 'time servers',
  ntp_server2: 'time servers',
  dns_ipv6_1: 'DNS',
  dns_ipv6_2: 'DNS',
  dns_ipv4_1: 'DNS',
  dns_ipv4_2: 'DNS',
  brightness_day: 'brightness',
  brightness_night: 'brightness',
  led_brightness_day: 'brightness',
  led_brightness_night: 'brightness',
  night_begin_hour: 'night hours',
  night_end_hour: 'night hours',
  led_wait_effect: 'light effects',
  led_sync_effect: 'light effects',
  led_hour_effect: 'light effects',
};
const DISPLAY_SLIDERS = ['brightness_day', 'brightness_night'];
const LED_SLIDERS = ['led_brightness_day', 'led_brightness_night'];
const SLIDERS = [...DISPLAY_SLIDERS, ...LED_SLIDERS];
// The NTP Pool: only the names that start with 2 have IPv6 addresses.
const POOL_SERVERS = ['2.pool.ntp.org', '0.pool.ntp.org'];
const QUAD9_SERVERS = ['2620:fe::fe', '2620:fe::9', '9.9.9.9', '149.112.112.112'];
/** Changes an hour into a text, for example 8 into "08:00". */
const hourText = (hour) => `${String(hour).padStart(2, '0')}:00`;

// The eye sees small changes better when the light is weak. Thus the first part of a slider
// has smaller steps: the brightness (0 to 255) is the square of the position (0 to 1000).
const toBrightness = (position, min) => Math.max(min, Math.round(255 * (position / 1000) ** 2));
const toPosition = (brightness) => Math.round(1000 * Math.sqrt(brightness / 255));

/**
 * Returns the value of a field in the format of the clock.
 * @param {string} id
 * @returns {string}
 */
function readField(id) {
  const e = $(id);
  if (e.type === 'range') return String(toBrightness(e.value, Number(e.dataset.min)));
  if (e.type === 'checkbox') return e.checked ? '1' : '0';
  return /^(ntp|dns)_/.test(id) ? e.value.trim() : e.value;
}

/**
 * Shows a value from the clock in a field.
 * @param {string} id
 * @param {string} [value]
 */
function writeField(id, value) {
  const e = $(id);
  if (e.type === 'range') e.value = toPosition(Number(value));
  else if (e.type === 'checkbox') e.checked = value === '1';
  else e.value = value ?? '';
}

/**
 * Returns the settings that are different from the settings in the clock.
 * @returns {Object<string, string>}
 */
function changedFields() {
  const changes = {};
  for (const id of FIELDS) if (readField(id) !== saved[id]) changes[id] = readField(id);
  if ('time_zone_name' in changes)
    changes.time_zone = zoneRules.get(changes.time_zone_name) || saved.time_zone;
  if (readField('wifi_security') === '0') {
    if (saved.wifi_password_set === '1') changes.wifi_password = '';
  } else if ($('wifi_password').value) changes.wifi_password = $('wifi_password').value;
  return changes;
}

/**
 * Returns true if the hour is part of the night in the form. is_night in clock.c does the same.
 * @param {number} hour
 * @returns {boolean}
 */
function isNight(hour) {
  const begin = Number($('night_begin_hour').value);
  const end = Number($('night_end_hour').value);
  return begin <= end ? hour >= begin && hour < end : hour >= begin || hour < end;
}

// --- The bar with the unsaved changes ---

let resultTimer = 0;
/**
 * Shows a text in the bar.
 * @param {string} text
 * @param {'ok' | 'bad'} [type] A text of the type "ok" goes away after 4 seconds.
 */
function showResult(text, type) {
  clearTimeout(resultTimer);
  $('result').textContent = text;
  $('result').className = type || '';
  $('bar').hidden = false;
  if (type === 'ok') resultTimer = setTimeout(updateForm, 4000);
}

/** Updates all texts that depend on the fields. The page calls this function after each change. */
function updateForm() {
  for (const id of SLIDERS) {
    const value = readField(id);
    document.querySelector(`output[for=${id}]`).textContent = value === '0' ? 'Off' : value;
    $(id).setAttribute('aria-valuetext', value === '0' ? 'Off' : value);
  }
  $('day_hours').textContent =
    `${hourText($('night_end_hour').value)} to ${hourText($('night_begin_hour').value)}`;
  $('password_block').hidden = readField('wifi_security') === '0';
  const keep = saved.wifi_password_set === '1' && readField('wifi_ssid') === saved.wifi_ssid;
  $('wifi_password').placeholder = keep ? '••••••••' : '';
  $('password_hint').textContent = keep
    ? 'The clock keeps the saved password if you do not type a new one.'
    : '';
  for (const button of $('networks').querySelectorAll('button'))
    button.setAttribute('aria-pressed', String(button.dataset.ssid === readField('wifi_ssid')));

  const listText = (...ids) => ids.map(readField).filter(Boolean).join(', ');
  $('servers_now').textContent = listText(...NTP_FIELDS) || 'none';
  $('dns_now').textContent =
    QUAD9_SERVERS.join() === DNS_FIELDS.map(readField).join() ? 'Quad9' : listText(...DNS_FIELDS);

  showChecks();

  const zone = Intl.DateTimeFormat().resolvedOptions().timeZone;
  $('zone_suggestion').hidden = !zoneRules.has(zone) || $('time_zone_name').value === zone;
  $('zone_suggestion').firstElementChild.textContent = `This computer uses ${zone.replaceAll('_', ' ')}.`;

  const names = [
    ...new Set(
      Object.keys(changedFields())
        .map((key) => LABELS[key])
        .filter(Boolean),
    ),
  ];
  $('save').hidden = $('undo').hidden = $('bar').hidden = names.length === 0;
  clearTimeout(resultTimer);
  $('result').className = '';
  $('result').textContent = names.length ? `Not saved: ${names.join(', ')}` : '';
}

/** Shows the settings of the clock in the form. This removes all changes that are not saved. */
function fillForm() {
  if (
    !zoneRules.has(saved.time_zone_name) &&
    ![...$('time_zone_name').options].some((o) => o.value === saved.time_zone_name)
  ) {
    $('time_zone_name').add(new Option(saved.time_zone_name || saved.time_zone, saved.time_zone_name));
  }
  for (const id of FIELDS) writeField(id, saved[id]);
  $('wifi_password').value = '';
  hidePassword(true);
  playEffect('0');
  openWifi(!saved.wifi_ssid);
  // A new clock has no time server. Suggest the public servers.
  if (!saved.ntp_server1 && !saved.ntp_server2) writeServers(NTP_FIELDS, POOL_SERVERS);
  updateForm();
}

/**
 * Shows a list of servers in a list of fields.
 * @param {string[]} ids
 * @param {string[]} servers
 */
function writeServers(ids, servers) {
  ids.forEach((id, i) => writeField(id, servers[i]));
}
