/**
 * @file The two connections to the clock: USB and Bluetooth.
 *
 * The functions openUsb and openBluetooth do the same task. They ask the user to select a clock and return a
 * Port. Thus the other scripts do not have to know which connection is in use.
 */
'use strict';

/**
 * @typedef {object} Port
 * @property {function(string): Promise<void>} write Sends text to the clock.
 * @property {function(): Promise<void>} close Stops the connection.
 * @property {number} [maxWrite] The maximum number of bytes in one packet. Only for Bluetooth.
 */

// --- USB ---

/**
 * Connects through USB.
 * @param {function(string): void} onText Receives the text from the clock.
 * @param {function(boolean): void} onClose The connection stopped. The parameter is true if the page did this.
 * @returns {Promise<Port>}
 */
async function openUsb(onText, onClose) {
  const port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x2e8a }] });
  await port.open({ baudRate: 115200 });
  // The clock sends data only when this signal is on.
  await port.setSignals({ dataTerminalReady: true });
  const reader = port.readable.getReader();
  const writer = port.writable.getWriter();
  const decoder = new TextDecoder();
  let closing = false;
  const done = (async () => {
    try {
      for (;;) {
        const { value, done } = await reader.read();
        if (done) break;
        onText(decoder.decode(value, { stream: true }));
      }
    } catch {
      /* The user disconnected the cable. */
    }
    reader.releaseLock();
    writer.releaseLock();
    await port.close().catch(() => {});
    onClose(closing);
  })();
  return {
    write: (text) => writer.write(new TextEncoder().encode(text)),
    close: async () => {
      closing = true;
      await reader.cancel().catch(() => {});
      await done;
    },
  };
}

// --- Bluetooth ---

/** The identifiers in src/setup/bluetooth_service.gatt. */
const BLUETOOTH_SERVICE = '6e400001-b5a3-f393-e0a9-e50e24dcca9e';
const BLUETOOTH_WRITE = '6e400002-b5a3-f393-e0a9-e50e24dcca9e';
const BLUETOOTH_NOTIFY = '6e400003-b5a3-f393-e0a9-e50e24dcca9e';

/**
 * Connects through Bluetooth. The parameters are the same as for openUsb.
 * @param {function(string): void} onText
 * @param {function(boolean): void} onClose
 * @returns {Promise<Port>}
 */
async function openBluetooth(onText, onClose) {
  const device = await navigator.bluetooth.requestDevice({ filters: [{ services: [BLUETOOTH_SERVICE] }] });
  let closing = false;
  let opened = false;
  device.addEventListener(
    'gattserverdisconnected',
    () => {
      if (opened) onClose(closing);
    },
    { once: true },
  );
  showNotice('');
  $('pairing').hidden = false;
  try {
    const server = await device.gatt.connect();
    const service = await server.getPrimaryService(BLUETOOTH_SERVICE);
    const write = await service.getCharacteristic(BLUETOOTH_WRITE);
    const notify = await service.getCharacteristic(BLUETOOTH_NOTIFY);
    const decoder = new TextDecoder();
    notify.addEventListener('characteristicvaluechanged', (event) =>
      onText(decoder.decode(event.target.value, { stream: true })),
    );
    // This step needs an encrypted connection. Thus the browser asks for the PIN here.
    await notify.readValue();
    await notify.startNotifications();
    opened = true;

    // Bluetooth permits only one write operation at a time and a limited number of bytes.
    let queue = Promise.resolve();
    const port = {
      maxWrite: 20,
      write(text) {
        const bytes = new TextEncoder().encode(text);
        const next = queue.then(async () => {
          for (let i = 0; i < bytes.length; i += port.maxWrite)
            await write.writeValueWithResponse(bytes.slice(i, i + port.maxWrite));
        });
        queue = next.catch(() => {});
        return next;
      },
      async close() {
        closing = true;
        device.gatt.disconnect();
      },
    };
    return port;
  } catch (error) {
    device.gatt.disconnect();
    throw new Error(
      'It is not possible to connect with Bluetooth. Push the button on the Pico and try again. If this occurs again, remove the clock (“sensorclock-…”) from the Bluetooth devices of this computer.',
      { cause: error },
    );
  } finally {
    $('pairing').hidden = true;
  }
}
