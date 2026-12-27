# Solo R14 networking

The Windows executable runs the guest IPv4, DNS, TCP, TLS, HTTP and page
rendering code. A virtual Ethernet adapter in `nic13.c` connects that code
to Windows through nonblocking Winsock sockets. It does not launch a Windows
browser, use a separate helper or require a virtual switch. The adapter
starts without opening a socket. A guest DNS request or connection attempt
can cause network traffic.

## Routes and privacy

The default guest address is `10.0.2.15/24`. The virtual gateway is
`10.0.2.2`. The adapter answers ARP for the gateway, resolver and reachable
on-link addresses. This is a private, in-process link. There is no LAN bridge,
server mode or packet capture.

* The default resolver `10.0.2.3` forwards the guest UDP question to an IPv4
  DNS server listed by Windows. The adapter cycles through at most 16 such
  addresses. A separately configured guest DNS address is used directly.
  DNS queries use plaintext UDP port 53. Windows DNS-over-HTTPS settings,
  browser proxy settings, the hosts file and the system DNS cache may differ
  from this route. A network that blocks ordinary DNS may prevent lookups.
* The adapter supports one active IPv4 web connection to port 80 or 443.
  Public sites and local intranet servers can be reached through the host's
  routes. The adapter excludes TCP destinations in `0.0.0.0/8`,
  `127.0.0.0/8`, `169.254.0.0/16`, the guest's address, multicast and
  higher reserved addresses. Network firewalls still apply.
* HTTP sends page contents in cleartext. For HTTPS the guest uses Mbed TLS
  and the bundled certificate roots. The Windows board supplies entropy
  from BCryptGenRandom and UTC through the virtual RTC. A private
  certificate installed only in Windows may fail guest verification.
* IPv6, fragmented IPv4, other UDP services and inbound connections are
  outside this adapter's scope. It emulates one browser connection, with
  16 KiB of queued data in each direction. Requests above the available
  receive window pause until the guest consumes data.

## Reproducing the adapter tests

On x86-64 Linux, run these commands in the Solo source directory.

```sh
python3 -B test/nic13.py
ASAN_OPTIONS=detect_leaks=0 SANITIZE=1 python3 -B test/nic13.py
```

The first run compiles the guest network and Solo adapter with the Win64
calling convention. The second run uses the Linux ABI for sanitizer
instrumentation and retains the Win64 boundary at the Winsock calls.
Both run the same traffic with normal buffers and forced transfers of at
most 71 bytes. They exercise ARP, UDP DNS and transaction ID filtering,
closed ports, TCP transfers, receive window reopening, both close orders
and restart. Port 443 in this adapter-only check carries known test bytes.

The Linux tests implement Winsock calls with `test/nic13_winshim.c`.
`MC8_TEST_DNS_PORT`, `MC8_TEST_HTTP_PORT` and `MC8_TEST_HTTPS_PORT` select
local UDP and TCP fixtures bound to 127.0.0.1. An unset fixture is
unavailable. The test shim has no route to a public destination. Set
`MC8_TEST_CLOCK=1` in the full Linux host harness to use the host's UTC
date for certificate validity checks. The default deterministic clock
remains in use for desktop regressions. A second argument to
`test/host.py` can provide a test trust bundle for a temporary Linux
build. The Windows release always embeds `transport/roots.derlist`.

The loopback harness checks the guest transport and virtual adapter on
Linux. Native Windows socket, DNS configuration, firewall and display
behavior require a separate Windows run.

After running `python3 -B build.py`, use `python3 -B test/nic13_browser.py`
to exercise the full Linux host harness with a loopback DNS server and
HTTP and HTTPS pages. This test uses the OpenSSL command-line tool to
generate a temporary CA and server certificate. It checks that the
release trust store rejects that CA and repeats the retrieval with the
temporary CA added to the test harness. The test also checks a hostname
mismatch. Keys, temporary root bundle and test X7 disk are removed when
the test ends.
