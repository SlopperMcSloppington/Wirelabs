#pragma once
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <iphlpapi.h>
#include <winsock2.h>
typedef int Len;
#else
#include <arpa/inet.h>
#include <errno.h>
#include <ifaddrs.h>
#include <sys/ioctl.h>
#include <unistd.h>
typedef int SOCKET;
typedef socklen_t Len;
#define INVALID_SOCKET (-1)
#define closesocket close
#endif
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
using std::string;
inline bool pending() {
#ifdef _WIN32
  int e = WSAGetLastError();
  return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
#else
  return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS ||
         errno == EINTR;
#endif
}
inline bool asyncSocket(SOCKET s) {
#ifdef _WIN32
  u_long on = 1;
  return !ioctlsocket(s, FIONBIO, &on);
#else
  int on = 1;
  return !ioctl(s, FIONBIO, &on) && s < FD_SETSIZE;
#endif
}
inline bool privateIP(unsigned ip) {
  return ip >> 24 == 10 || ip >> 20 == 0xac1 || ip >> 16 == 0xc0a8 ||
         ip >> 16 == 0xa9fe || ip == 0x7f000001;
}
struct Net {
  unsigned ip, mask;
};
inline std::vector<Net> networks() {
  std::vector<Net> v;
#ifdef _WIN32
  ULONG size = 0;
  GetIpAddrTable(NULL, &size, FALSE);
  std::vector<unsigned char> buf(size);
  auto t = (PMIB_IPADDRTABLE)buf.data();
  if (size && !GetIpAddrTable(t, &size, FALSE))
    for (unsigned i = 0; i < t->dwNumEntries; i++)
      v.push_back({ntohl(t->table[i].dwAddr), ntohl(t->table[i].dwMask)});
#else
  ifaddrs *head = nullptr;
  if (!getifaddrs(&head)) {
    for (auto p = head; p; p = p->ifa_next)
      if (p->ifa_addr && p->ifa_netmask && p->ifa_addr->sa_family == AF_INET)
        v.push_back({ntohl(((sockaddr_in *)p->ifa_addr)->sin_addr.s_addr),
                     ntohl(((sockaddr_in *)p->ifa_netmask)->sin_addr.s_addr)});
    freeifaddrs(head);
  }
#endif
  return v;
}
inline bool nick(const string &s) {
  return s.size() && s.size() <= 24 &&
         s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVW"
                             "XYZ0123456789._-") == string::npos;
}
inline bool plain(const string &s) {
  if (s.empty() || s.size() > 1000)
    return false;
  for (unsigned char c : s)
    if (c < 32 || c > 126)
      return false;
  return true;
}
struct Peer {
  enum State { Idle, Dial, Hello, Ask, Wait, Chat };
  State state = Idle;
  SOCKET server = INVALID_SOCKET, fd = INVALID_SOCKET;
  Net net = {0x7f000001, 0xffffffff};
  unsigned port = 0;
  string name, other, ip, in, out, status;
  time_t deadline = 0;
  virtual void line(const string &, const string &) = 0;
  virtual void clear() = 0;
  bool allowed(unsigned addr) {
    return privateIP(addr) && net.mask && ((addr ^ net.ip) & net.mask) == 0;
  }
  string address() {
    in_addr a;
    a.s_addr = htonl(net.ip);
    char b[40];
    sprintf(b, "%s:%u", inet_ntoa(a), port);
    return b;
  }
  void start(Net n) {
    if (server != INVALID_SOCKET)
      closesocket(server);
    net = n;
    port = 0;
    server = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(n.ip);
#ifdef _WIN32
    int one = 1;
    setsockopt(server, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&one,
               sizeof one);
#endif
    if (server != INVALID_SOCKET && asyncSocket(server)) {
      for (unsigned p = 42700; p < 42800; p++) {
        a.sin_port = htons(p);
        if (!bind(server, (sockaddr *)&a, sizeof a) && !listen(server, 4)) {
          port = p;
          status = "Ready";
          return;
        }
      }
    }
    if (server != INVALID_SOCKET)
      closesocket(server);
    server = INVALID_SOCKET;
    status = "Cannot listen on this interface";
  }
  void stop(string why = "Disconnected") {
    if (fd != INVALID_SOCKET)
      closesocket(fd);
    fd = INVALID_SOCKET;
    state = Idle;
    in.clear();
    out.clear();
    other.clear();
    ip.clear();
    clear();
    status = why;
  }
  void dial(string target, string me) {
    unsigned a, b, c, d, p;
    char extra;
    if (!nick(me)) {
      status = "Use 1-24 letters, digits, dots, underscores or hyphens";
      return;
    }
    if (target.size() > 21 ||
        target.find_first_not_of("0123456789.:") != string::npos ||
        sscanf(target.c_str(), "%3u.%3u.%3u.%3u:%5u%c", &a, &b, &c, &d, &p,
               &extra) != 5 ||
        a > 255 || b > 255 || c > 255 || d > 255 || !p || p > 65535) {
      status = "Enter an IPv4 address and port";
      return;
    }
    unsigned dest = (a << 24) | (b << 16) | (c << 8) | d;
    if (!allowed(dest) || (dest == net.ip && p == port)) {
      status = "Choose another endpoint on this subnet";
      return;
    }
    sockaddr_in remote = {};
    remote.sin_family = AF_INET;
    remote.sin_port = htons(p);
    remote.sin_addr.s_addr = htonl(dest);
    sockaddr_in local = {};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(net.ip);
    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == INVALID_SOCKET || !asyncSocket(fd) ||
        bind(fd, (sockaddr *)&local, sizeof local) ||
        (connect(fd, (sockaddr *)&remote, sizeof remote) && !pending()))
      return stop("Connection failed");
    name = me;
    state = Dial;
    ip = target;
    status = "Connecting...";
    deadline = time(NULL) + 10;
  }
  void chat() {
    state = Chat;
    status = "Chat with " + other + "  /  " + ip;
  }
  void approve(string me) {
    if (state != Ask)
      return;
    if (!nick(me)) {
      status = "Enter your nickname to accept";
      return;
    }
    name = me;
    out = "OK " + me + "\n";
    chat();
  }
  bool say(string s) {
    if (state != Chat || !plain(s) || out.size() > 16000)
      return false;
    out += "M " + s + "\n";
    line(name, s);
    return true;
  }
  void parse(string s) {
    if (state == Hello && s.substr(0, 4) == "DM1 " && nick(s.substr(4))) {
      other = s.substr(4);
      state = Ask;
      status = other + " (" + ip + ") wants to chat";
      deadline = time(NULL) + 60;
    } else if (state == Wait && s.substr(0, 3) == "OK " && nick(s.substr(3))) {
      other = s.substr(3);
      chat();
    } else if (state == Chat && s.substr(0, 2) == "M " && plain(s.substr(2)))
      line(other, s.substr(2));
    else
      stop("Invalid message");
  }
  void tick() {
    if (server != INVALID_SOCKET) {
      sockaddr_in a = {};
      Len len = sizeof a;
      SOCKET s = accept(server, (sockaddr *)&a, &len);
      if (s != INVALID_SOCKET) {
        if (state != Idle || !allowed(ntohl(a.sin_addr.s_addr)) ||
            !asyncSocket(s))
          closesocket(s);
        else {
          fd = s;
          state = Hello;
          ip = inet_ntoa(a.sin_addr);
          deadline = time(NULL) + 5;
          status = "Incoming connection...";
        }
      }
    }
    if (state == Idle)
      return;
    if (state != Chat && time(NULL) > deadline)
      return stop("Request timed out");
    if (state == Dial) {
      fd_set w, e;
      FD_ZERO(&w);
      FD_ZERO(&e);
      FD_SET(fd, &w);
      FD_SET(fd, &e);
      timeval tv = {};
      int r = select((int)fd + 1, NULL, &w, &e, &tv);
      if (!r)
        return;
      int err = 0;
      Len len = sizeof err;
      if (r < 0 || FD_ISSET(fd, &e) ||
          getsockopt(fd, SOL_SOCKET, SO_ERROR, (char *)&err, &len) || err)
        return stop("Connection failed");
      state = Wait;
      deadline = time(NULL) + 65;
      status = "Waiting for acceptance...";
      out = "DM1 " + name + "\n";
    }
    if (!out.empty()) {
      int n = send(fd, out.data(), (int)out.size(), 0);
      if (n > 0)
        out.erase(0, n);
      else if (!n || !pending())
        return stop("Send failed");
    }
    char buf[2048];
    int n = recv(fd, buf, sizeof buf, 0);
    if (n < 0 && pending())
      return;
    if (n <= 0)
      return stop(state == Wait ? "Declined, busy or disconnected"
                                : "Connection closed");
    in.append(buf, n);
    size_t pos;
    while ((pos = in.find('\n')) != string::npos) {
      string s = in.substr(0, pos);
      in.erase(0, pos + 1);
      parse(s);
      if (state == Idle)
        return;
    }
    if (in.size() > 1002)
      stop("Message too long");
  }
};
