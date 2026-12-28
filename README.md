# Wireline v1.0

A silent, one-to-one LAN messenger for Windows and Linux, written in C++ with FLTK. No accounts, central server, internet connection or message logs.

**v1.0 is the final release. No updates or patches will ever be pushed, including security fixes.**

## Downloads

[Windows x86](https://github.com/SlopperMcSloppington/Wireline/releases/download/v1.0/Wireline-1.0-Windows.zip) · [Linux x86-64 glibc](https://github.com/SlopperMcSloppington/Wireline/releases/download/v1.0/Wireline-1.0-Linux.tar.gz) · [Source code](https://github.com/SlopperMcSloppington/Wireline/releases/download/v1.0/Wireline-1.0-Source.zip)

Tested across Windows 7 SP1, Debian and Void Linux glibc. The Windows build targets XP, which remains untested.

## Start a chat

1. Extract the archive and run `Wireline.exe` on Windows or `./wireline` on Linux.
2. Enter a nickname on both computers. Choose the correct local adapter if you have several.
3. One person shares their displayed IP and port. The other enters it in the **IP:port** field and clicks **Connect**.
4. Click **Accept** on the receiving computer. Press Enter to send a message.

Use Wireline only on a trusted local subnet. Messages travel in plain text and nicknames are unverified. Disconnecting clears the chat window. Wireline writes no message logs.

See [README.txt](README.txt) for build instructions, limits and Linux menu setup. FLTK is distributed under [its own license](FLTK-LICENSE.txt).

## License

Wireline v1.0, including the source code and Windows and Linux executables published under the v1.0 tag, is licensed under the [GNU General Public License, version 3 only](LICENSE) (GPL-3.0-only). Wireline comes without warranty. FLTK retains [its own license](FLTK-LICENSE.txt).
