# Wirelabs 0.2

An experimental LAN messenger based on Wireline. No accounts, passwords, internet service, message logs or notification sounds. All peers must use Wirelabs 0.2. There is no plaintext or earlier version fallback.

## Run

Windows 7 or newer (32-bit x86 build, untested on Windows). Run the downloaded EXE. This version cannot run on XP.

Linux x86-64 with glibc 2.39 or later, X11 or XWayland and standard X libraries. Make the standalone binary executable and launch it, or install the Debian package for a menu shortcut. Built on Debian 13. Void glibc is a testing target. No musl build.

1. Choose a nickname (1 to 24 ASCII letters, digits, dots, hyphens or underscores). Messages support up to 1,000 Unicode characters in UTF-8. Fonts determine which characters render.
2. Choose your LAN adapter if necessary. Click Copy IP to share your IP and TCP port with someone on the same private IPv4 subnet. TCP ports 42800 through 42899 are used. Allow only the displayed port on your trusted network. No port forwarding. A loopback address works for tests on one PC only.
3. For a DM, both people select Direct chat. One enters the other person's address and clicks Connect. The recipient accepts or declines.
4. For a group, select Host group or Verified host and click Host. Everyone else selects Join group and enters the host address. The host approves each request. The 15-person limit includes the host.
5. Enter sends. Disconnect clears your conversation. The host leaving ends a group. No offline delivery. Match each queued number with its Delivered line. A receipt means each recipient app accepted the message. It does not mean everyone read it. Missing receipts after 15 seconds, roster changes and disconnects leave delivery unconfirmed. Check with recipients before resending. Messages are never automatically resent to a different roster.

## Connection handling in 0.2

Direct chats use one connection. Accepting one closes competing requests. Starting an outgoing connection or hosting clears incomplete inbound handshakes. Only one pending request per source IP is allowed, with up to eight pending separately from group seats. A handshake stage expires after five seconds. Approve within 30 seconds (60 for verified groups). Declines pause new requests from that address for five seconds, timeouts for ten. Withdrawn and invalid requests also trigger a five-second pause. A shared admission limit applies across the subnet. Use Reserve to prioritise a specific LAN IPv4 address for 90 seconds, even with a full queue. This never approves a member or bypasses verification. Incoming DM controls remain separate from Connect, Host and Join. Devices sharing an IP should join one at a time.

## Verification and controls

Connections use fresh transport keys. Your signing identity for a given nickname and verified name/key pairs stay in memory until you quit. A different key needs fresh verification. Compare the 32-character codes in person or over an independently trusted channel. Open Verify, select a member and enter that person's code. Repeat in both directions. A verified label applies only to messages received after verification. Stop if a code does not match. Nicknames are unique within a room ignoring case. They are not permanent identities.

In Verified host mode, every applicant must give the host their joining code using Copy my code. The host enters that code before accepting. Members use Verify to check every other current member before sending. Messages from unchecked identities are suppressed locally in this mode and are not replayed. Verify new members when they join. Ordinary groups allow messaging before verification. DMs require verification on both sides. A previously verified group applicant with a matching key can be accepted with the code field left blank.

Use Hide members or Show members to toggle the sidebar. [+] marks a checked member. The host can select someone and press Remove. Lock blocks new connections, including pending requests. Removal is not a permanent ban. Keep the group locked or decline later requests. No password is used.

After an unexpected network loss, the connecting side retries with a fresh session and requires new approval. Matching verified identities retain verification while the app stays open. Automatic retries require the same host name, signing key and verification mode. A mismatch ends the retry. Check the host before starting a new connection. Up to three attempts, no history restored. A heartbeat runs every six seconds with a roughly 22-second timeout. Intentional disconnects send a best-effort close notice. There is an eight-message-per-second local send limit and an inbound per-link flood limit.

## Security boundaries

Use test data. Automated source review does not establish security. A home LAN can still contain compromised devices. Verify identities before sharing anything private. IP addresses, timing and traffic sizes are visible. A participant can always copy messages.

Direct connections use libsodium crypto_kx and XChaCha20-Poly1305 secretstream. Ed25519 signatures bind each in-memory identity to the connection and messages. The verification code covers the signing key and nickname. Group messages also use MLS via mls-rs with RustCrypto, with fresh epochs on additions and removals. Signed delivery receipts travel over encrypted links to the message author through the host. The host limits incoming messages per sender and forwards at most one receipt per recipient for each message. The host is a member and can read all group messages. It relays the same MLS ciphertext to other members, controls admission and ordering, and can suppress delivery. The app checks the advertised roster against MLS credentials. Verification is local and cannot force modified clients to follow the UI policy.

Session and stream keys are cleared on teardown, the current transcript is overwritten on disconnect, and MLS state is dropped. Copies can remain in OS memory, swap, clipboard, GUI buffers or crash dumps. No guarantee of forensic erasure.

## Source builds

The source archive includes Cargo.lock. Initial development builds need toolchains and dependencies. Runtime uses no internet services. On Linux install Rust 1.92, g++, FLTK 1.3 development files and libsodium development files. Run sh build-linux.sh. The packaged builds use FLTK 1.3.11 and libsodium 1.0.23 linked statically.

For Windows use an i686 MinGW-w64 toolchain and Rust with rust-src and support for Cargo build-std. Build FLTK and libsodium for that toolchain first. Set F to the FLTK source tree and S to the libsodium src/libsodium directory. Run sh build-windows.sh with a nightly Cargo supporting the i686-win7-windows-gnu target. The Windows executable was cross-built using Rust 1.92 with build-std enabled.

Wirelabs is derived from Wireline. GPL-3.0-only. See LICENSE, FLTK-LICENSE.txt, SODIUM-LICENSE.txt and THIRD-PARTY.txt.
