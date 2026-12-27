# MC-8 R14 • Browser guide

On the MC-8 desktop, select **OS Lite** with Alt+1. Type `browser` in the prompt, or choose **Browser** in the launcher. Press F12 to maximize the window. Type a URL including the scheme or try the following.

```text
browse https://example.org/
web status
```

The first request starts the adapter. Wait for a response in the strip below the address. A TLS version and HTTP status appear for a completed HTTPS request. If the site redirects, use `web status` to see the full target, check it, then enter `web follow`. A site may return an HTTP error document even when TLS worked.

## Reading and navigation

| Action | Control |
| --- | --- |
| Open an address | `browse https://example.org/` or paste the complete address into the Lite prompt if your host supports input |
| Follow a link | Click its text, or use `web links` and `web go 1` |
| Locate text | `web find chapter` and repeat for the next match |
| Move around | Page Up, Page Down, Home and End at an empty prompt, or `web up`, `web down`, `web top` and `web end` |
| Revisit an address | `web back`, `web forward`, `web reload` and `web history`. Navigation requests a fresh copy. |
| Inspect the response | `web status` and `web source`. Repeat the source command for the rendered view. |
| Bookmark | `bookmark example.url https://example.org/`, then `web bookmarks` or `browse example.url` |
| Save and open | `web save example.html` into a new file, then `web open example.html`. Use a .txt extension for plain text. |
| Disconnect | `web stop` cancels the pending page. `net off` also stops the network interface. A later request starts it again. |
| Go to start | `web home`, or `web clear` to also clear the 12-entry address history. Neither command erases the console transcript, files or disk. |

The six native applications share guest services. Browser windows share one active page. Saved pages and bookmarks stay in guest RAM until you enter `!save` with a writable MC-8 data disk. The save command commits the workspace. A saved document has no remembered network origin. Relative links in it cannot fetch other pages, but absolute links and in-page anchors work.

## Audio in R14

Open a direct file address with `browse` or select an **Open audio** link from an HTML `audio` or `source` element. Choose a trusted source. The browser waits for an explicit request and ignores autoplay. It accepts complete HTTP 200 responses up to 8,192,000 bytes with an audio MIME type such as `audio/mpeg`, `audio/mp3`, `audio/wav` or `audio/x-wav`. The text page limit remains 256 KiB.

Wait for the download, enter `web play` to start or resume, then try `web pause` or `web stop`. Use `web save clip.wav` or `web save clip.mp3` with a fresh name matching the file type. Try `web open clip.wav` for local playback. Commit new files with `!save`. Continuous streaming, scripted players and encrypted media are unsupported. See the [sound guide](AUDIO_R14.md).

## Connection requirements

**Solo for Windows 11 x64** includes a virtual Ethernet adapter. It forwards DNS and TCP through Windows sockets. Keep its built-in address settings. The adapter uses the host's IPv4 DNS server list by default. A firewall, VPN, captive portal or DNS policy may prevent access. Solo requires no QEMU, separate network driver installation or COM2 helper.

**Optical ISO** needs a legacy PCI RTL8139 with an assigned I/O BAR. Use the included launchers, or configure the equivalent user-mode NAT settings. The guest defaults to 10.0.2.15/24, gateway 10.0.2.2 and DNS 10.0.2.3. With other virtual networks, use `net config IP MASK GATEWAY DNS` with an unused address on your network. Run `net status` to see the settings and packet counters. For HTTPS, the guest needs RDRAND and an accurate UTC CMOS clock. The supplied QEMU launchers select `-cpu max`. Solo obtains random bytes from Windows BCrypt and supplies a virtual clock.

## Scope and limits

- The guest handles ARP, IPv4, UDP DNS A lookups, CNAMEs, TCP, HTTP/1.0 and HTTP/1.1 GET requests, TLS and document rendering. One outbound stream is active at a time. DNS queries are plaintext. There is no DHCP, IPv6, Wi-Fi, proxy login or inbound service.
- Ports 80 and 443 are supported for their respective schemes. The browser requests identity encoding. Supported responses include static HTML, XHTML, text and JSON up to 256 KiB. Content-Length, chunked and clean close-delimited bodies are handled. A server that insists on compressed content may fail. A truncated TLS stream cannot complete a close-delimited page.
- Inline and embedded CSS, text links and basic page layout work. JavaScript, image decoding, external style sheets, forms, cookies, file uploads, video and automatic resource fetching are unavailable. The renderer uses a small bitmap font and approximates some non-ASCII text.
- Use trusted test pages. This is experimental kernel code. It has no separate browser sandbox or site isolation. Avoid sign-ins, sensitive URLs and confidential information. Explicit HTTP is unencrypted. The client blocks redirects and links from HTTPS to HTTP.
- Certificate checks use the bundled public roots, the requested hostname and the clock. The client has no click-through override, automatic root updates or online revocation checks. Enterprise certificates installed only on the host are outside this trust set.

## Implementation and reproduction

The static build binds the three checksum-pinned x86-64 Mbed TLS 3.6.6 library inputs under `transport/` into each image. The adapter resolves imports, supplies memory, timing and random bytes, and adapts calling conventions, storage and stack guards. The original files serve as build inputs. No Linux runtime or dynamic library installation is required. The certificate list is a snapshot of the 148 public certificates distributed under the Mozilla directory in Debian's CA package. A new build is required to change the list. See `transport/ROOTS.txt`, `ROOTS-NOTICE`, `MPL-2.0`, `MBEDTLS-NOTICE` and `APACHE-2.0` in the kit for sources, attribution and terms. The library inputs are distributed under the Apache 2.0 option. The build does not embed test keys.

R14 offers TLS 1.2 and 1.3. A TLS 1.2 peer may select an incompatible signature scheme in response to a mixed-version greeting. If negotiation has already selected TLS 1.2 and the certificate passed verification, the browser can reconnect once with a TLS 1.2-only greeting. It repeats certificate verification and never retries with HTTP.

Linux x86-64 source tests use Python, GCC, GNU binutils and OpenSSL. Run the kernel tests in the OS source directory.

```sh
sh build.sh
sh tests/linked.sh --browser13
python3 -B tests/net13.py
python3 -B tests/http13.py
python3 -B tests/tls13.py
python3 -B tests/url13.py
python3 -B tests/render13.py --sanitize
```

For Solo, run `sh check.sh` in the Solo source directory. Its test-only socket adapter restricts test traffic to loopback servers. The positive HTTPS cases use temporary certificates in a separate guest test link. The release trust set must reject those certificates. The simulations exercise the guest code and virtual board. They cannot establish public Internet access, actual Windows desktop behavior or physical adapter compatibility.
