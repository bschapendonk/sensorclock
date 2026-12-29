/**
 * @file The time, the condition of the clock and the technical details.
 */
'use strict';

/**
 * Changes a number of seconds into a text, for example "5 minutes".
 * @param {number} seconds
 * @returns {string}
 */
function duration(seconds) {
  if (seconds < 90) return `${seconds} seconds`;
  if (seconds < 5400) return `${Math.round(seconds / 60)} minutes`;
  if (seconds < 129600) return `${Math.round(seconds / 3600)} hours`;
  return `${Math.round(seconds / 86400)} days`;
}

/** Changes the signal level in dBm into a text. */
const signalText = (rssi) => (rssi >= -60 ? 'strong signal' : rssi >= -75 ? 'good signal' : 'weak signal');

/** The text for each part of the firmware. The keys come from monitor.c. */
const PART_TEXT = {
  startup: 'the start of the clock',
  network: 'WiFi or Bluetooth',
  setup: 'the messages of the setup page',
  button: 'the button',
  display: 'the display',
};

/**
 * Tells why the clock started.
 * @param {Object<string, string>} status
 * @returns {string}
 */
function startText(status) {
  if (status.restart !== 'watchdog') return 'Normal';
  return `Automatic restart after an error\nThis part stopped: ${PART_TEXT[status.stopped] || 'not known'}`;
}

/**
 * Shows the answer to the command "status".
 * @param {Object<string, string>} status
 */
function showStatus(status) {
  clockHour = status.time ? Number(status.time.slice(11, 13)) : null;
  $('time').textContent = status.time ? status.time.slice(11, 19) : '--:--:--';

  const connected = status.wifi === 'connected';

  const failed = ['wrong_password', 'not_found', 'chip_error'].includes(status.wifi);
  $('wifi_state').className = connected ? '' : failed || status.wifi === 'not_configured' ? 'bad' : 'busy';
  $('wifi_state').textContent = connected
    ? `Connected to ${saved.wifi_ssid}`
    : WIFI_TEXT[status.wifi] || status.wifi;
  $('time_state').className = status.time ? '' : 'busy';
  $('time_state').textContent = !status.time
    ? 'The clock does not have the time yet'
    : connected
      ? 'The time is correct'
      : 'The clock keeps the time without WiFi';
  $('wifi_name').textContent = saved.wifi_ssid || 'No network';
  $('wifi_quality').textContent = connected
    ? `Connected, ${signalText(Number(status.rssi))}`
    : WIFI_TEXT[status.wifi] || '';

  const night = clockHour !== null && isNight(clockHour);
  for (const [id, current] of [
    ['day', clockHour !== null && !night],
    ['night', night],
  ]) {
    $(id).classList.toggle('current', current);
    $(id).querySelector('.tag').hidden = !current;
  }

  const rows = [
    ['Name', status.name || 'Not available'],
    ['Date and time', status.time || 'Not available'],
  ];
  if (status.sync_age) rows.push(['Last time check', `${duration(Number(status.sync_age))} ago`]);
  if (status.ntp_server) {
    const address = status.ntp_address.toLowerCase();
    rows.push([
      'Time server',
      `${status.ntp_server.toLowerCase() === address ? '' : `${status.ntp_server}\n`}${address}\n${addressType(address)}`,
    ]);
  }
  if (status.dns_servers) rows.push(['DNS servers', status.dns_servers.toLowerCase().split(' ').join('\n')]);
  if (status.rssi) rows.push(['WiFi signal', `${status.rssi} dBm`]);
  if (status.addresses) rows.push(['Addresses', status.addresses.toLowerCase().split(' ').join('\n')]);
  rows.push(['On since', `${duration(Number(status.uptime))} ago`]);
  if (status.restart) rows.push(['Last start', startText(status)]);
  if (status.version)
    rows.push([
      'Firmware',
      `${status.version.replace('-dirty', ' with changes that are not in a commit')}\nBuilt on ${status.built}`,
    ]);
  if (status.sdk) rows.push(['Pico SDK', status.sdk]);
  $('details').replaceChildren(
    ...rows.flatMap(([name, value]) => {
      const dt = document.createElement('dt');
      const dd = document.createElement('dd');
      dt.textContent = name;
      dd.textContent = value;
      return [dt, dd];
    }),
  );
}

/** Gets the status each second while there is a connection. */
async function pollStatus() {
  const current = link;
  if (!current) return;
  try {
    const status = await current.request('status');
    if (link !== current) return;
    showStatus(status);
    checkNewNetwork(status);
    clockAddresses = status.wifi === 'connected' ? status.addresses : '';
    showChecks();
    runChecks();
  } catch {
    /* Try again later. */
  }
  keepBrightness();
  if (link === current) statusTimer = setTimeout(pollStatus, 1000);
}

// After a change of the network, tell the user if the clock can connect to it.
let newNetworkEnd = 0;
function checkNewNetwork(status) {
  if (!newNetworkEnd) return;
  if (status.wifi === 'connected') {
    showResult(`Saved. The clock is connected to ${saved.wifi_ssid}.`, 'ok');
  } else if (status.wifi === 'wrong_password' || status.wifi === 'not_found' || Date.now() > newNetworkEnd) {
    openWifi(true);
    showResult(
      status.wifi === 'not_found'
        ? `Saved, but the clock cannot find ${saved.wifi_ssid}.`
        : `Saved, but the clock cannot connect to ${saved.wifi_ssid}. Examine the password.`,
      'bad',
    );
    $('wifi_password').focus();
  } else {
    showResult(`Saved. The clock connects to ${saved.wifi_ssid}…`);
    return;
  }
  newNetworkEnd = 0;
}
