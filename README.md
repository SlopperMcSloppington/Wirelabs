# Wirelabs 0.2.2

Encrypted LAN chat for two people or groups of up to 15, including the host. No accounts, internet connection, sounds or saved chat history.

## Run

- **Windows 7+** — run the 32-bit EXE. Windows XP is unsupported.
- **Linux x86-64** — install the Debian package or make the binary executable and run it. Requires glibc 2.39+ and X11 or XWayland.

## Chat

Before connecting, the recipient or group host must click **Invite** and enter the joining device’s LAN IPv4 address. Each invitation allows one connection within 90 seconds. Invite again after a disconnect.

Use 0.2.2 on every device. Pick a nickname and share your LAN address with **Copy IP**. Enter the other person's IP and port to connect. For DMs, both people must compare codes in **Verify** over a separate trusted channel.

For groups, choose **Host group** or **Verified host**. Others select **Join group**. The host approves requests and can read group messages. Verify the host before sending. Verified groups require checking every member. Verification lasts until you quit.

Experimental software for trusted LANs. Avoid port forwarding.

Based on Wireline. Licensed under [GPL-3.0-only](LICENSE). See THIRD-PARTY.txt and the bundled licence notices.
