/**
 * @file The check of the DNS servers and the time servers, with a green or a red border.
 *
 * The clock does the check, because this computer can have a different network.
 */
'use strict';

const checks = new Map(); // For each text field: the examined value and the result.
let checkActive = false;
let clockAddresses = ''; // After a change of the network, the results are not correct.

/** Returns the type of an IP address as text. */
const addressType = (address) =>
  !address.includes(':') ? 'IPv4' : /^f[cd]/i.test(address) ? 'IPv6, local (ULA)' : 'IPv6, public (GUA)';
/** Returns true if the text is a name and not an IP address. */
const isHostName = (value) => /[a-z]/i.test(value) && !value.includes(':');
/** Returns the name that a DNS server must know: the name of a time server, if there is one. */
const checkedName = () => NTP_FIELDS.map(readField).find(isHostName) || 'pool.ntp.org';

/** The items that a result depends on. If one of them changes, the result is not valid. */
function checkKey(id) {
  const other = NTP_FIELDS.includes(id) ? DNS_FIELDS.map((field) => saved[field]).join() : checkedName();
  return [readField(id), other, clockAddresses].join('|');
}

/** The text for each result. The keys come from server_check.c. */
const CHECK_TEXT = {
  no_answer: 'no answer',
  refused: 'answers, but does not give the time',
  no_network: 'the clock has no address of this type',
  unknown_name: 'DNS does not know this name',
  no_dns: 'the DNS servers do not answer',
};

/**
 * Changes a result into lines of text.
 * @param {string} id The field of the server.
 * @param {string} result The result of the full check.
 * @param {Object<string, string>[]} addresses The result of each address.
 * @returns {[('ok' | 'bad'), string][]} The type and the text of each line.
 */
function checkLines(id, result, addresses) {
  if (DNS_FIELDS.includes(id)) {
    if (result === 'ok') return [['ok', 'Answers']];
    if (result === 'unknown_name') return [['bad', `Answers, but does not know ${checkedName()}`]];
    return [['bad', result === 'no_dns' ? 'No answer' : 'The clock has no address of this type']];
  }
  if (result !== 'ok') return [['bad', CHECK_TEXT[result] || result]];
  const own = readField(id).toLowerCase();
  return addresses.map((item) => {
    const address = item.address.toLowerCase();
    return [
      item.result === 'ok' ? 'ok' : 'bad',
      `${addressType(address)}${isHostName(own) ? ` ${address}` : ''}: ${item.result === 'ok' ? `answers in ${item.milliseconds} ms` : CHECK_TEXT[item.result] || item.result}`,
    ];
  });
}

/** Shows the results that are still valid. A field without a valid result has no color. */
function showChecks() {
  for (const id of [...NTP_FIELDS, ...DNS_FIELDS]) {
    const check = checks.get(id);
    const current = readField(id) && check?.key === checkKey(id) ? check : null;
    const lines = current?.lines || [];
    const works = lines.some(([type]) => type === 'ok');
    const fails = !works && lines.some(([type]) => type === 'bad');
    $(id).classList.toggle('works', works);
    $(id).classList.toggle('fails', fails);
    const text = JSON.stringify(lines);
    const list = $(`${id}_check`);
    if (list.dataset.lines === text) continue;
    list.dataset.lines = text;
    list.replaceChildren(
      ...lines.map(([type, line]) => {
        const item = document.createElement('li');
        item.className = type;
        item.textContent = line;
        return item;
      }),
    );
  }
}

/**
 * Lets the clock examine the server in one field.
 * @param {string} id
 */
async function checkField(id) {
  const value = readField(id);
  const key = checkKey(id);
  const finish = (lines) => {
    checks.set(id, { key, lines });
    showChecks();
  };
  if (DNS_FIELDS.includes(id) && id.includes('ipv6') !== value.includes(':')) {
    finish([['bad', `This is not an ${id.includes('ipv6') ? 'IPv6' : 'IPv4'} address`]]);
    return;
  }
  finish([['busy', 'The clock examines this server…']]);
  const addresses = [];
  try {
    const fields = NTP_FIELDS.includes(id) ? { ntp: value } : { dns: value, name: checkedName() };
    const { result } = await link.request('check', fields, {
      timeout: 25000,
      onItem: (item) => addresses.push(item),
    });
    finish(checkLines(id, result, addresses));
  } catch (error) {
    finish([['bad', error.message]]);
  }
}

/**
 * Examines the servers that are visible and do not have a result, one after the other. A value that the
 * user types is complete when the user goes to a different control.
 */
async function runChecks() {
  if (checkActive) return;
  checkActive = true;
  const current = link;
  const next = () =>
    [...NTP_FIELDS, ...DNS_FIELDS].find(
      (id) =>
        $(id).closest('details').open &&
        readField(id) &&
        (document.activeElement !== $(id) || readField(id) === saved[id]) &&
        checks.get(id)?.key !== checkKey(id),
    );
  for (let id; link && link === current && clockAddresses && (id = next());) await checkField(id);
  checkActive = false;
}
