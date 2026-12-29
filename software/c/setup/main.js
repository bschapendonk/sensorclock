/**
 * @file The start of the page, the connection to the clock and the functions of the buttons.
 *
 * This script must be the last script, because it uses all other scripts.
 */
'use strict';

// --- Connection ---

/**
 * Shows the settings, or the instructions to connect.
 * @param {boolean} connected
 */
function showConnected(connected) {
  $('intro').hidden = connected;
  $('form').hidden = $('disconnect').hidden = !connected;
}

/**
 * Connects to a clock and gets its settings.
 * @param {typeof openUsb} open The function openUsb or openBluetooth.
 */
async function connect(open) {
  showNotice('');
  let newLink = null;
  let port;
  try {
    port = await open(
      (text) => newLink?.receive(text),
      (closing) => {
        if (link !== newLink) return;
        clearTimeout(statusTimer);
        newLink?.stop();
        link = null;
        showConnected(false);
        showNotice(
          closing
            ? ''
            : `The connection with the clock stopped. ${open === openUsb ? 'Examine the USB cable' : 'Push the button on the Pico'} and connect again.`,
        );
      },
    );
  } catch (error) {
    // NotFoundError: the user closed the list and did not select a device.
    if (error.name === 'NotFoundError') return;
    showNotice(
      open === openUsb
        ? 'It is not possible to connect. Close other programs and pages that use the clock, and try again.'
        : error.message,
    );
    return;
  }

  newLink = new ClockLink(port);
  try {
    // This character (CAN) removes an incomplete message of a previous connection.
    await port.write('\x18\n');
    for (let attempt = 1; ; attempt++) {
      try {
        saved = await newLink.request('get', {}, { timeout: 2000 });
        break;
      } catch (error) {
        if (attempt === 3) throw error;
      }
    }
  } catch {
    showNotice(
      'This device does not answer as a clock. Select a different device, or install the clock firmware.',
    );
    await port.close();
    return;
  }
  if (saved.max_write) port.maxWrite = Math.min(500, Number(saved.max_write));
  link = newLink;
  checks.clear();
  clockAddresses = '';
  fillForm();
  showConnected(true);
  pollStatus();
  if (!saved.wifi_ssid) scan();
}

/**
 * Prevents changes while the clock saves the settings. The page then shows the settings of the clock again, and a
 * new change goes away.
 * @param {boolean} locked
 */
function lockForm(locked) {
  $('save').disabled = $('undo').disabled = locked;
  for (const section of $('form').querySelectorAll('section')) section.inert = locked;
}

/**
 * Sends the changes to the clock.
 * @param {Event} event
 */
async function save(event) {
  event.preventDefault();
  const changes = changedFields();
  if (Object.keys(changes).length === 0) return;
  const newNetwork = 'wifi_ssid' in changes || 'wifi_password' in changes || 'wifi_security' in changes;
  if (
    'wifi_ssid' in changes &&
    changes.wifi_ssid &&
    readField('wifi_security') !== '0' &&
    !changes.wifi_password
  ) {
    showResult(`Type the password of ${changes.wifi_ssid}.`, 'bad');
    $('wifi_password').focus();
    return;
  }
  lockForm(true);
  showNotice('');
  showResult('The clock saves the settings…');
  try {
    await link.request('set', changes);
    saved = await link.request('get', {}, { timeout: 8000 });
    fillForm();
    sliderEnd = 0;
    newNetworkEnd = newNetwork && saved.wifi_ssid ? Date.now() + 40000 : 0;
    if (newNetworkEnd) showResult(`Saved. The clock connects to ${saved.wifi_ssid}…`);
    else showResult('✓ Saved', 'ok');
  } catch (error) {
    showResult(`Not saved. ${error.message}.`, 'bad');
    if (/time server/.test(error.message)) $('servers').open = true;
    if (/DNS/.test(error.message)) $('dns').open = true;
  }
  lockForm(false);
}

/** Removes the changes that are not saved. */
function discard() {
  fillForm();
  sliderEnd = 0;
  preview({});
}

/** Erases all settings of the clock. */
async function factoryReset() {
  try {
    await link.request('factory_reset', {}, { timeout: 8000 });
    if (link.port.maxWrite) {
      // The clock restarts Bluetooth and forgets this computer.
      await link.port.close();
      showNotice(
        'The clock has its factory settings again. Remove the clock (“sensorclock-…”) from the Bluetooth devices of this computer before you connect again.',
      );
      return;
    }
    saved = await link.request('get', {}, { timeout: 8000 });
    newNetworkEnd = sliderEnd = 0;
    fillForm();
    showNotice('The clock has its factory settings again. Select a WiFi network to start.');
    $('notice').scrollIntoView({ block: 'center' });
    scan();
  } catch (error) {
    showResult(`${error.message}.`, 'bad');
  }
}

// --- Start ---

for (const name of [...zoneRules.keys()].sort())
  $('time_zone_name').add(new Option(name.replaceAll('_', ' '), name));
for (let hour = 0; hour < 24; hour++)
  for (const id of ['night_begin_hour', 'night_end_hour']) $(id).add(new Option(hourText(hour), hour));

$('connect_usb').onclick = () => connect(openUsb);
$('connect_bluetooth').onclick = () => connect(openBluetooth);
$('disconnect').onclick = () => {
  if (
    Object.keys(changedFields()).length &&
    !confirm('You have changes that are not saved. Disconnect and lose them?')
  )
    return;
  link?.port.close();
};
$('form').onsubmit = save;
$('form').oninput = updateForm;
$('undo').onclick = discard;
$('reset').onclick = () => $('reset_dialog').showModal();
$('reset_confirm').onclick = factoryReset;
$('scan').onclick = scan;
$('wifi_change').onclick = () => {
  openWifi(true);
  scan();
};
$('wifi_cancel').onclick = () => {
  for (const id of ['wifi_ssid', 'wifi_security']) writeField(id, saved[id]);
  $('wifi_password').value = '';
  hidePassword(true);
  openWifi(false);
  updateForm();
};
$('show').onclick = () => hidePassword($('wifi_password').type === 'text');
$('use_pool').onclick = () => {
  writeServers(NTP_FIELDS, POOL_SERVERS);
  updateForm();
};
$('use_quad9').onclick = () => {
  writeServers(DNS_FIELDS, QUAD9_SERVERS);
  updateForm();
};
$('detect').onclick = () => {
  $('time_zone_name').value = Intl.DateTimeFormat().resolvedOptions().timeZone;
  updateForm();
};
for (const button of document.querySelectorAll('[data-check]'))
  button.onclick = () => {
    for (const field of button.closest('details').querySelectorAll('input')) checks.delete(field.id);
    showChecks();
    runChecks();
  };
for (const button of document.querySelectorAll('[data-effect]'))
  button.onclick = () => toggleEffect(button.dataset.effect);
for (const id of SLIDERS) {
  $(id).addEventListener('input', () => moveSlider(id));
  // With the keyboard, one step is one level of brightness.
  $(id).addEventListener('keydown', (event) => {
    const step = { ArrowRight: 1, ArrowUp: 1, ArrowLeft: -1, ArrowDown: -1, PageUp: 10, PageDown: -10 }[
      event.key
    ];
    if (!step) return;
    event.preventDefault();
    writeField(id, Math.min(255, Math.max(Number($(id).dataset.min), Number(readField(id)) + step)));
    $(id).dispatchEvent(new Event('input', { bubbles: true }));
  });
}
addEventListener('beforeunload', (event) => {
  if (link && Object.keys(changedFields()).length) event.preventDefault();
});
const hasUsb = 'serial' in navigator;
const hasBluetooth = 'bluetooth' in navigator;
$('connect_usb').disabled = !hasUsb;
$('no_usb').hidden = hasUsb;
const showBluetooth = (available) => {
  $('connect_bluetooth').disabled = !available;
  $('no_bluetooth').hidden = available;
};
showBluetooth(hasBluetooth);
if (hasBluetooth) navigator.bluetooth.getAvailability().then(showBluetooth, () => {});
if (!hasUsb && !hasBluetooth)
  showNotice('This browser cannot connect to the clock. Open this page in Chrome or Edge.');
