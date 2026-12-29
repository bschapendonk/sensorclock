# Network

## WiFi

- The clock uses the worldwide country setting. With the setting for the Netherlands, the WiFi chip permits only the
  channels 1 to 11. A test showed the same for five other countries. On 2026-12-29, the access point changed to
  channel 13, and the clock did not find the network. With the worldwide setting, the channels 1 to 13 are available.
- The WiFi driver does not tell when a scan stops with an error. Thus a scan ends after 15 seconds. The clock does not
  connect during a scan.
- The clock tries to connect every 30 seconds. The display continues to operate without WiFi.
- If there is no sync for 3 hours, the firmware restarts the WiFi chip. This corrects a connection that shows as
  active but does not transmit data.
- When the WiFi settings change, the firmware connects again without a restart of the chip. Thus a Bluetooth
  connection stays active.
- WiFi and Bluetooth use the same name: `sensorclock-` with the last 6 characters of the WiFi address.

## NTP

- The user can set two servers. Each server is a host name, an IPv6 address or an IPv4 address.
- A host name can have more than one address. The clock uses this sequence for each server:
  1. A local IPv6 address (ULA)
  2. A public IPv6 address (GUA)
  3. An IPv4 address
- If there is no answer for 30 seconds, the clock uses the next address or server. After one hour, it tries the
  better one again. If there is more than one address of the same type, the clock uses the first one.
- If no server answers, the clock waits. The first pause is 1 minute. Each pause is two times longer, up to
  16 minutes.
- The clock does a sync every 5 minutes. Before each sync, it gets the address of a host name from DNS.
- For the NTP Pool, the clock does a sync every 15 minutes and a DNS request every hour. The rules of the NTP Pool
  permit a maximum of 4 or 5 requests each hour.
- The rules of the NTP Pool do not permit its general names as a default in firmware. Thus there is no default
  server. The setup page suggests `2.pool.ntp.org` and `0.pool.ntp.org`. Only the names that start with 2 have
  IPv6 addresses.
- The NTP client of lwIP also uses the time of a server that tells that its time is not correct, for example a router
  after a restart. `ntp_filter.c` removes such an answer. Then the clock uses the next address or server.
- A server can refuse a request that comes immediately after a different request. The clock then waits before it
  tries again.

### Why a ULA is first

If DNS gives a ULA, that address is for this network. It stays the same when the internet provider changes the
public addresses. RFC 10076 prefers a ULA only if it is in a known local prefix. The clock does not do this check,
because it uses the next address if the ULA does not answer. A test with an incorrect ULA was successful.

## DNS

- The clock uses only the DNS servers in the settings. It ignores the servers from DHCP and from the router
  advertisements (RDNSS). The default servers are the servers of Quad9.
- If the clock has an IPv6 address, it uses the IPv6 servers first. If not, it uses the IPv4 servers first.
- The clock asks each server a maximum of two times. If a server has an error or does not know the name, the clock
  asks the next server. If no server answers, the clock uses the last correct address.
- The clock keeps an address until its lifetime in DNS ends.
- Quad9 does not know the names on a local network. For such a name, set the address of the local DNS server.
- The firmware has its own DNS client (`dns_client.c`, `dns_message.c`), because the client of lwIP gives only the
  first address of a name. Many DNS servers change the sequence of the addresses. Thus the client
  of lwIP selects a ULA or a GUA at random.

## Check of the servers

The setup page shows if the DNS servers and the time servers answer. `server_check.c` does the check on the clock,
because the computer can have a different network.

- For a time server, the clock sends a request to one address of each type. The field is green if one address or
  more answers. The check uses the DNS servers that are saved in the clock.
- For a DNS server, the clock asks for the name of the time server. The field is red if the server does not know
  this name.
- The page starts a check only when the list of the servers is open. A result stays valid until the value, the
  other servers or the addresses of the clock change.
