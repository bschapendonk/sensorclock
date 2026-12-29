/**
 * @file The selection of the WiFi network.
 */
'use strict';

/**
 * Hides or shows the password.
 * @param {boolean} hidden
 */
function hidePassword(hidden) {
  $('wifi_password').type = hidden ? 'password' : 'text';
  $('show').title = hidden ? 'Show the password' : 'Hide the password';
  $('show').setAttribute('aria-label', $('show').title);
}

/**
 * Shows the fields for a new network, or only the name of the current network.
 * @param {boolean} open
 */
function openWifi(open) {
  $('wifi_edit').hidden = !open;
  $('wifi_current').hidden = open;
  $('wifi_cancel').hidden = !saved.wifi_ssid;
}

/** Lets the clock search for networks and shows them. The strongest signal is the first one. */
async function scan() {
  const found = [];
  $('scan').disabled = true;
  $('scan_state').textContent = 'The clock searches for networks…';
  try {
    await link.request('scan', {}, { timeout: 20000, onItem: (item) => found.push(item) });
    found.sort((a, b) => b.rssi - a.rssi);
    $('networks').replaceChildren(
      ...found.map((network) => {
        const item = document.createElement('li');
        const choose = document.createElement('button');
        const name = document.createElement('span');
        const info = document.createElement('span');
        const open = network.open === '1';
        choose.type = 'button';
        choose.dataset.ssid = network.ssid;
        name.textContent = network.ssid;
        info.textContent = `${open ? 'no password, ' : ''}${signalText(Number(network.rssi))}`;
        info.className = 'hint';
        choose.append(name, info);
        choose.onclick = () => {
          $('wifi_ssid').value = network.ssid;
          if (open) $('wifi_security').value = '0';
          else if (readField('wifi_security') === '0') $('wifi_security').value = '1';
          updateForm();
          if (!open) $('wifi_password').focus();
        };
        item.append(choose);
        return item;
      }),
    );
    $('networks').hidden = found.length === 0;
    $('scan_state').textContent = found.length
      ? ''
      : 'The clock did not find a network. Search again or type the name.';
    updateForm();
  } catch (error) {
    $('scan_state').textContent = error.message;
  }
  $('scan').disabled = false;
}
