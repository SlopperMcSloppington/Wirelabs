WIRELINE 1.0  /  LAN direct chat

Final release. No updates or patches will ever be pushed, including security fixes.

Windows: extract and open Wireline.exe. 32-bit x86 build targeting XP and
later. Tested on Windows XP SP3 (x86) and Windows 7 SP1.
Linux: extract and run ./wireline (chmod +x wireline if needed).
Built on Debian 13 x86-64 with glibc. Requires X11 or XWayland, standard X
libraries and fontconfig. For musl, 32-bit or older systems build locally.

Both people enter a nickname (1-24 ASCII letters, digits, dots, - or _).
Pick your LAN adapter if more than one is shown. Share the address shown
beside Your IP. Only one person enters the other's IP:port and presses
Connect. The recipient clicks Accept or Decline. Requests expire in 60s.
Press Enter or Send to chat. Printable ASCII only, max 1000 characters.
Disconnect clears both screens once the connection closes. No log files.
A network outage may take time to detect. Local echo doesn't confirm receipt.

Trusted LAN only. Plaintext TCP, no identity verification. The app binds to
one private or link-local IPv4 interface on TCP 42700-42799 and checks the
subnet. Allow the displayed port only on your private network. No forwarding.
127.0.0.1 means same-machine testing only. Restart after network changes.
No secure erasure guarantee for RAM, clipboard, OS swap or crash dumps.

Source build on Linux with g++ and FLTK development files (1.3 tested):
  g++ -std=c++11 -Os $(fltk-config --cxxflags) main.cpp $(fltk-config --ldflags) -o wireline
Debian packages: g++ libfltk1.3-dev
Void packages: base-devel fltk-devel
Test on Linux: g++ -std=c++11 test.cpp -o test && ./test

Windows cross-build with i686 MinGW-w64 GCC 12 win32 and FLTK 1.3.8:
In the unpacked FLTK source tree:
  ./configure --host=i686-w64-mingw32 --disable-gl
  make -C src ../lib/libfltk.a
In this source folder set F to that tree, then run:
  i686-w64-mingw32-windres Wireline.rc -O coff -o icon.o
  i686-w64-mingw32-g++ -std=c++11 -Os -static -s -mwindows -D_WIN32_WINNT=0x0501 -I"$F" main.cpp icon.o "$F/lib/libfltk.a" -lws2_32 -liphlpapi -lole32 -luuid -lcomctl32 -lgdi32 -lcomdlg32 -lwinspool -o Wireline.exe

Includes FLTK (https://www.fltk.org/). See FLTK-LICENSE.txt.
Linux menu icon: run sh install-menu.sh in the extracted folder to install for your user.
