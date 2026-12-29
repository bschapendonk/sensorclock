/**
 * @file The messages between the page and the clock. Refer to src/setup/setup.h for the format.
 */
'use strict';

/** Changes a percent-encoded value into text. A network name can contain incorrect UTF-8. */
function decodeValue(value) {
  const bytes = [];
  for (let i = 0; i < value.length; i++) {
    if (value[i] === '%') {
      bytes.push(parseInt(value.substr(i + 1, 2), 16));
      i += 2;
    } else bytes.push(value.charCodeAt(i));
  }
  return new TextDecoder().decode(new Uint8Array(bytes));
}

/**
 * Reads the fields of a message, for example "key1=value1 key2=value2".
 * @param {string} text
 * @returns {Object<string, string>}
 */
function parseFields(text) {
  const fields = {};
  for (const part of text.split(' ')) {
    const equals = part.indexOf('=');
    if (equals > 0) fields[part.slice(0, equals)] = decodeValue(part.slice(equals + 1));
  }
  return fields;
}

/**
 * Sends commands and finds the answer to each command. "port" is an object with the
 * functions write(text) and close(). Thus a different type of connection is possible.
 */
class ClockLink {
  /** @param {Port} port Refer to connections.js. */
  constructor(port) {
    this.port = port;
    this.number = 0;
    this.waiting = new Map();
    this.buffer = '';
  }

  /**
   * Processes received text. The text can contain a part of a line.
   * @param {string} text
   */
  receive(text) {
    this.buffer += text;
    const lines = this.buffer.split(/\r?\n/);
    this.buffer = lines.pop();
    for (const line of lines) this.receiveLine(line);
  }

  /**
   * Gives an answer to the request with the same number. All other lines go to the log.
   * @param {string} line
   */
  receiveLine(line) {
    const match = /^@(\d+) (\w+) ?(.*)$/.exec(line);
    if (!match) {
      if (line) addLog(line);
      return;
    }
    const request = this.waiting.get(Number(match[1]));
    if (!request) return;
    const fields = parseFields(match[3]);
    if (match[2] === 'ok') request.resolve(fields);
    else if (match[2] === 'error')
      request.reject(new Error(fields.message || 'The clock refused the command'));
    else request.onItem?.(fields);
  }

  /**
   * Sends a command and waits for the answer.
   * @param {string} command
   * @param {Object<string, string>} [fields] The fields of the command.
   * @param {object} [options]
   * @param {number} [options.timeout] The maximum time in milliseconds.
   * @param {function(Object<string, string>): void} [options.onItem] Receives each line before the last line,
   *   for example each WiFi network.
   * @returns {Promise<Object<string, string>>} The fields of the answer.
   */
  request(command, fields = {}, { timeout = 4000, onItem } = {}) {
    const number = ++this.number;
    const text = Object.entries(fields)
      .map(([key, value]) => ` ${key}=${encodeURIComponent(value)}`)
      .join('');
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => finish(reject)(new Error('The clock does not answer')), timeout);
      const finish = (action) => (value) => {
        clearTimeout(timer);
        this.waiting.delete(number);
        action(value);
      };
      this.waiting.set(number, { resolve: finish(resolve), reject: finish(reject), onItem });
      this.port.write(`@${number} ${command}${text}\n`).catch(finish(reject));
    });
  }

  /** Stops all requests that wait for an answer. */
  stop() {
    for (const request of [...this.waiting.values()]) request.reject(new Error('The connection stopped'));
  }
}
