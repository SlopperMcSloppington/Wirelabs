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
#include <chrono>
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
  if (s.empty() || s.size() > 4000)
    return false;
  int count = 0;
  for (size_t i = 0; i < s.size();) {
    unsigned v = (unsigned char)s[i++];
    int n = 0;
    if (v >= 128) {
      if (v < 194 || v > 244)
        return false;
      n = v < 224 ? 1 : v < 240 ? 2 : 3;
      v &= (1u << (6 - n)) - 1;
      for (int j = 0; j < n; j++) {
        if (i >= s.size())
          return false;
        unsigned b = (unsigned char)s[i++];
        if ((b & 192) != 128)
          return false;
        v = (v << 6) | (b & 63);
      }
      if ((n == 2 && v < 2048) || (n == 3 && v < 65536))
        return false;
    }
    if (++count > 1000 || v < 32 || (v >= 127 && v <= 159) ||
        (v >= 0xd800 && v <= 0xdfff) || v > 0x10ffff ||
        (v >= 0x2028 && v <= 0x202e) || (v >= 0x2066 && v <= 0x2069))
      return false;
  }
  return true;
}
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <sodium.h>

using Byte = unsigned char;
inline Byte *bytes(string &s) { return reinterpret_cast<Byte *>(&s[0]); }
inline const Byte *readBytes(const string &s) {
  return reinterpret_cast<const Byte *>(s.data());
}
inline string lower(string s) {
  for (char &c : s)
    c = std::tolower((unsigned char)c);
  return s;
}
inline string hex(const string &s) {
  std::vector<char> b(2 * s.size() + 1);
  sodium_bin2hex(b.data(), b.size(), readBytes(s), s.size());
  return b.data();
}
inline string counter(uint64_t n) {
  string b(8, 0);
  for (int i = 7; i >= 0; i--) {
    b[i] = char(n);
    n >>= 8;
  }
  return b;
}
inline string frame(const string &s) {
  return string(1, char(s.size() >> 8)) + char(s.size()) + s;
}
inline bool validSig(const string &pk, const string &sig, const string &body) {
  return pk.size() == 32 && sig.size() == 64 &&
         !crypto_sign_verify_detached(readBytes(sig), readBytes(body),
                                      body.size(), readBytes(pk));
}
extern "C" {
void *room_new(const Byte *, const Byte *, size_t);
int room_call(void *, Byte, const Byte *, size_t, Byte *, size_t);
void room_free(void *);
}
struct Room {
  void *p = nullptr;
  ~Room() { reset(); }
  void reset() {
    room_free(p);
    p = nullptr;
  }
  bool run(char op, const string &x, string &out) {
    std::vector<Byte> b(64000);
    int n = room_call(p, op, readBytes(x), x.size(), b.data(), b.size());
    if (n < 0)
      return false;
    out.assign((char *)b.data(), n);
    sodium_memzero(b.data(), b.size());
    return true;
  }
  bool apply(char op, const string &x) {
    string tmp;
    return run(op, x, tmp);
  }
};
struct Rate {
  time_t window = 0;
  unsigned count = 0;
  bool allow(unsigned limit) {
    time_t now = time(nullptr);
    if (now != window) {
      count = 0;
      window = now;
    }
    return ++count <= limit;
  }
};
struct MessageBudget {
  using Clock = std::chrono::steady_clock;
  Clock::time_point last = Clock::now();
  double tokens, capacity, perSecond;
  MessageBudget(double burst = 8, double rate = 8)
      : tokens(burst), capacity(burst), perSecond(rate) {}
  bool allow(Clock::time_point now = Clock::now()) {
    tokens = std::min(capacity, tokens + perSecond * std::chrono::duration<double>(now-last).count());
    last = now;
    if (tokens < 1) return false;
    tokens -= 1;
    return true;
  }
};
inline string messageId(const string &wire) {
  string id(32, 0);
  crypto_generichash(bytes(id), id.size(), readBytes(wire), wire.size(), nullptr, 0);
  return id;
}
struct Link {
  MessageBudget incoming;
  MessageBudget updates{20, 5}, commits{16, 4}, receipts{160, 128}, messages{128, 120};
  std::map<string, MessageBudget> bySender;
  string lastRoster;
  bool welcomed = false;
  bool withinBudget(char type, size_t size) {
    switch (type) {
      case 'R': return size <= 858 && updates.allow();
      case 'C': return size <= 30001 && commits.allow();
      case 'W':
        if (welcomed || size > 30001) return false;
        welcomed = true;
        return true;
      case 'Y': return size == 161 && receipts.allow();
      case 'Z': return size <= 8192 && messages.allow();
      default: return true;
    }
  }
  string package;
  Rate traffic;
  time_t heard = time(nullptr), ping = time(nullptr);
  bool lost = false;
  void bye() {
    if (phase == Live && !dead) {
      put("X");
      if (!output.empty())
        send(fd, output.data(), (int)output.size(), 0);
    }
    dead = true;
  }

  enum Phase { Connecting, Keys, Request, Pending, Waiting, Live };
  SOCKET fd;
  bool client;
  Phase phase;
  time_t until;
  string ip, input, output, user, key, context;
  string pub = string(32, 0), remote;
  Byte sk[32] = {};
  crypto_secretstream_xchacha20poly1305_state tx = {}, rx = {};
  Byte inbound[32] = {};
  bool first = true, dead = false;
  explicit Link(SOCKET s, bool dial, const string &addr)
      : fd(s), client(dial), phase(dial ? Connecting : Keys),
        until(time(nullptr) + (dial ? 12 : 5)), ip(addr) {
    crypto_kx_keypair(bytes(pub), sk);
    output = "W021" + pub;
  }
  ~Link() {
    closesocket(fd);
    sodium_memzero(sk, sizeof sk);
    sodium_memzero(inbound, sizeof inbound);
    sodium_memzero(&tx, sizeof tx);
    sodium_memzero(&rx, sizeof rx);
  }
  bool handshake() {
    remote = input.substr(4, 32);
    if (input.compare(0, 4, "W021") || remote == pub)
      return false;
    input.erase(0, 36);
    context = "Wirelabs/0.2.1/" + (client ? pub + remote : remote + pub);
    Byte outbound[32] = {};
    int r = (client ? crypto_kx_client_session_keys
                    : crypto_kx_server_session_keys)(
        inbound, outbound, readBytes(pub), sk, readBytes(remote));
    sodium_memzero(sk, sizeof sk);
    if (r)
      return false;
    string h(crypto_secretstream_xchacha20poly1305_HEADERBYTES, 0);
    crypto_secretstream_xchacha20poly1305_init_push(&tx, bytes(h), outbound);
    sodium_memzero(outbound, sizeof outbound);
    output += h;
    phase = client ? Waiting : Request;
    until = time(nullptr) + (client ? 75 : 5);
    return true;
  }
  void put(const string &s) {
    if (dead || output.size() > 131072 || s.size() > 32000) {
      dead = true;
      return;
    }
    string data(s.size() + crypto_secretstream_xchacha20poly1305_ABYTES, 0);
    crypto_secretstream_xchacha20poly1305_push(
        &tx, bytes(data), nullptr, readBytes(s), s.size(), nullptr, 0, 0);
    output += frame(data);
  }
  bool pump() {
    if (dead || (phase != Live && time(nullptr) >= until))
      return false;
    if (phase == Connecting) {
      fd_set w, e;
      FD_ZERO(&w);
      FD_ZERO(&e);
      FD_SET(fd, &w);
      FD_SET(fd, &e);
      timeval tv = {};
      int r = select((int)fd + 1, nullptr, &w, &e, &tv);
      if (!r)
        return true;
      int err = 0;
      Len len = sizeof err;
      if (r < 0 || FD_ISSET(fd, &e) ||
          getsockopt(fd, SOL_SOCKET, SO_ERROR, (char *)&err, &len) || err)
        return false;
      phase = Keys;
    }
    if (!output.empty()) {
      int n = send(fd, output.data(), (int)output.size(), 0);
      if (n > 0)
        output.erase(0, n);
      else if (!n || !pending()) {
        lost = true;
        return false;
      }
    }
    char b[32768];
    int n = recv(fd, b, sizeof b, 0);
    if (n > 0)
      input.append(b, n);
    else if (!n || !pending()) {
      lost = true;
      return false;
    }
    return input.size() <= 98304;
  }
  // Return 0 for a partial record, -1 on any authentication or framing error.
  int pull(string &s) {
    if (first) {
      unsigned h = crypto_secretstream_xchacha20poly1305_HEADERBYTES;
      if (input.size() < h)
        return 0;
      if (crypto_secretstream_xchacha20poly1305_init_pull(&rx, readBytes(input),
                                                          inbound))
        return -1;
      sodium_memzero(inbound, sizeof inbound);
      input.erase(0, h);
      first = false;
    }
    if (input.size() < 2)
      return 0;
    unsigned n = 256 * (Byte)input[0] + (Byte)input[1];
    if (n < 18 || n > 32017)
      return -1;
    if (input.size() < n + 2)
      return 0;
    s.resize(n);
    unsigned long long len = 0;
    Byte tag = 0;
    if (crypto_secretstream_xchacha20poly1305_pull(
            &rx, bytes(s), &len, &tag, readBytes(input) + 2, n, nullptr, 0) ||
        tag || !len)
      return -1;
    input.erase(0, n + 2);
    s.resize(len);
    return 1;
  }
};
struct Peer {
  enum State { Idle, Joining, Chat, Retry };
  Room mls;
  MessageBudget sendRate;
  std::map<string, Rate> attempts;
  std::map<string, time_t> cooldown;
  string reserved;
  time_t reservationEnd = 0;
  MessageBudget subnet;
  bool priority(const string &addr) const {
    return addr == reserved && time(nullptr) < reservationEnd;
  }
  bool reserve(const string &addr) {
    if (!(state == Idle || (hosting && group))) return false;
    in_addr value = {};
    value.s_addr = inet_addr(addr.c_str());
    if (!allowed(ntohl(value.s_addr)) || addr != inet_ntoa(value)) return false;
    reserved = addr;
    reservationEnd = time(nullptr) + 90;
    cooldown.erase(addr);
    status = "Reserved for " + addr + " for 90 seconds";
    return true;
  }
  // Incomplete handshakes and approval requests share a bounded queue.
  bool admit(const string &addr) {
    if (locked || !(state == Idle ||
        (hosting && group && state == Chat && roster.size() < 15)))
      return false;
    const auto now = time(nullptr);
    for (auto it = attempts.begin(); it != attempts.end(); )
      if (it->second.window != now) it = attempts.erase(it); else ++it;
    for (auto it = cooldown.begin(); it != cooldown.end(); )
      if (it->second <= now) it = cooldown.erase(it); else ++it;
    if (cooldown.count(addr)) return false;
    unsigned pendingCount = 0;
    for (const auto &link : links) {
      if (link->phase == Link::Live || link->dead) continue;
      if (link->ip == addr) return false;
      ++pendingCount;
    }
    if (!attempts[addr].allow(16)) return false;
    if (!priority(addr)) return pendingCount < 8 && subnet.allow();
    // Displace only an unapproved request, never a live connection.
    if (pendingCount >= 8) {
      for (auto it = links.begin(); it != links.end(); ++it) {
        if ((*it)->phase == Link::Live || (*it)->dead) continue;
        cooldown[(*it)->ip] = now + 5;
        links.erase(it);
        break;
      }
    }
    return true;
  }
  bool directBound() const {
    if (state != Chat || group || links.size() != 1 || roster.size() != 2)
      return false;
    const Link &l = *links.front();
    auto peer = roster.find(other);
    return !l.dead && l.phase == Link::Live && l.user == other &&
           peer != roster.end() && peer->second == l.key && other != name;
  }
  bool changing = false;
  bool locked = false, strict = false;
  unsigned retries = 0;
  time_t retryAt = 0;
  string retryName, retryIP, expectedKey, expectedName;
  bool expectedStrict = false, identityMismatch = false;
  bool retryGroup = false;
  virtual void event(const string &) {}
  // Only keep identity continuity while this instance is open.
  Byte seed[32] = {};
  bool seeded = false, mutual = false;
  std::map<string,string> pins;
  struct Receipt {
    string digest;
    std::set<string> waiting;
    time_t until;
  };
  std::map<uint64_t,Receipt> pendingMessages;
  // A relay ticket permits one signed receipt per recipient of that packet.
  std::map<string, Receipt> tickets;
  void restoreTrust() {
    for (auto &m : roster) {
      if (m.first == name || checked.count(m.first)) continue;
      auto it = pins.find(m.first);
      if (it == pins.end()) continue;
      if (it->second == m.second) checked.insert(m.first);
      else status = "Identity changed for " + m.first + ". Verify again.";
    }
    if (!group && checked.count(other))
      links.front()->put("V");
  }
  void finishPending(const string &reason) {
    for (auto &p : pendingMessages)
      event("#" + std::to_string(p.first) + " unconfirmed: " + reason);
    pendingMessages.clear();
    tickets.clear();
  }
  bool ready() const {
    return !changing && (group ? (!strict || checked.size()+1 == roster.size())
                               : (directBound() && mutual && checked.count(other)));
  }
  void lockRoom() {
    if (!group || !hosting)
      return;
    locked = !locked;
    if (locked)
      for (auto &l : links)
        if (l->phase != Link::Live)
          l->dead = true;
    event(locked ? "Group locked" : "Group unlocked");
    rosterUpdate();
  }
  void kick(const string &who) {
    if (!group || !hosting || who == name)
      return;
    for (auto &l : links)
      if (l->user == who && l->phase == Link::Live) {
        l->bye();
        status = who + " removed";
      }
  }

  State state = Idle;
  SOCKET server = INVALID_SOCKET;
  Net net = {0x7f000001, 0xffffffff};
  unsigned port = 0;
  string name, other, ip, status;
  bool group = false, hosting = false;
  std::list<std::unique_ptr<Link>> links;
  std::map<string, string> roster;
  std::map<string, uint64_t> seen;
  std::set<string> checked;
  string identity, hostKey, hostName;
  Byte signing[64] = {};
  uint64_t serial = 0;
  virtual void line(const string &, const string &) = 0;
  virtual void clear() = 0;
  virtual ~Peer() {
    sodium_memzero(seed, sizeof seed);
    if (server != INVALID_SOCKET)
      closesocket(server);
    sodium_memzero(signing, sizeof signing);
  }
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
    if (state != Idle) return;
    reserved.clear();
    links.clear();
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
      for (unsigned p = 42800; p < 42900; p++) {
        a.sin_port = htons(p);
        if (!bind(server, (sockaddr *)&a, sizeof a) && !listen(server, 20)) {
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
  string sign(const string &s) {
    string sig(64, 0);
    crypto_sign_detached(bytes(sig), nullptr, readBytes(s), s.size(), signing);
    return sig;
  }
  void init(string me, bool room, bool host) {
    name = me;
    group = room;
    hosting = host;
    identity.resize(32);
    if (!seeded) {
      randombytes_buf(seed, sizeof seed);
      seeded = true;
    }
    Byte localSeed[32];
    crypto_generichash(localSeed, sizeof localSeed, readBytes(me), me.size(),
                       seed, sizeof seed);
    crypto_sign_seed_keypair(bytes(identity), signing, localSeed);
    sodium_memzero(localSeed, sizeof localSeed);
    if (group)
      mls.p = room_new(signing, readBytes(name), name.size());
    if (host) {
      hostKey = identity;
      hostName = me;
      roster[me] = identity;
    }
  }
  string fingerprint(const string &who, const string &k) const {
    string input = "Wirelabs identity 1/" + k + who;
    string digest(16, 0);
    crypto_generichash(bytes(digest), 16, readBytes(input), input.size(),
                       nullptr, 0);
    return hex(digest);
  }
  string code(const string &who) const {
    auto it = roster.find(who);
    if (it == roster.end())
      return "";
    return fingerprint(who, it->second);
  }
  bool verify(const string &who, const string &value) {
    if (!roster.count(who) || who == name || lower(value) != code(who))
      return false;
    pins[who] = roster.at(who);
    if (checked.insert(who).second && !group)
      links.front()->put("V");
    status = "Verified " + who;
    return true;
  }
  void stop(const string &why = "Disconnected") {
    for (auto &l : links)
      l->bye();
    reserved.clear();
    links.clear();
    mls.reset();
    changing = locked = strict = false;
    retries = 0;
    expectedKey.clear();
    expectedName.clear();
    expectedStrict = identityMismatch = false;
    retryName.clear();
    retryIP.clear();
    roster.clear();
    seen.clear();
    bool uncertain = !pendingMessages.empty();
    pendingMessages.clear();
    tickets.clear();
    mutual = false;
    checked.clear();

    serial = 0;
    sodium_memzero(signing, sizeof signing);
    identity.clear();
    hostKey.clear();
    hostName.clear();
    name.clear();
    other.clear();
    ip.clear();
    group = hosting = false;
    state = Idle;
    clear();
    status = uncertain ? why + " Delivery unconfirmed." : why;
  }
  void host(const string &me, bool require = false) {
    if (state != Idle || !port || !nick(me)) {
      status = "Choose a valid nickname and local address";
      return;
    }
    reserved.clear();
    links.clear();
    init(me, true, true);
    strict = require;
    if (!mls.apply('H', ""))
      return stop("MLS initialization failed");
    state = Chat;
    status = "Hosting group. Share your local address.";
  }
  void dial(const string &target, const string &me, bool room = false) {
    if (state != Idle)
      return;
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
    SOCKET fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == INVALID_SOCKET || !asyncSocket(fd) ||
        bind(fd, (sockaddr *)&local, sizeof local) ||
        (connect(fd, (sockaddr *)&remote, sizeof remote) && !pending())) {
      if (fd != INVALID_SOCKET)
        closesocket(fd);
      status = "Connection failed";
      return;
    }
    reserved.clear();
    links.clear();
    init(me, room, false);
    links.emplace_back(new Link(fd, true, target));
    ip = target;
    state = Joining;
    status = "Connecting...";
  }
  Link *request() {
    for (auto &l : links)
      if (l->phase == Link::Pending && !l->dead && priority(l->ip))
        return l.get();
    for (auto &l : links)
      if (l->phase == Link::Pending && !l->dead)
        return l.get();
    return nullptr;
  }
  bool occupied(const string &who, const string &pk) {
    for (auto &m : roster)
      if (lower(m.first) == lower(who) || m.second == pk)
        return true;
    return false;
  }
  void rosterUpdate() {
    string update = string("R") + char(locked) + char(strict);
    for (auto &m : roster)
      update += char(m.first.size()) + m.first + m.second;
    for (auto &l : links)
      if (l->phase == Link::Live)
        l->put(update);
  }
  void approve(const string &me, const string &proof = "") {
    Link *l = request();
    if (!l)
      return;
    if (time(nullptr) >= l->until) return;
    if (!group && state != Idle) return;
    if (!group) {
      if (!nick(me) || lower(me) == lower(l->user)) {
        status = "Choose a valid, different nickname";
        return;
      }
      links.remove_if([l](const std::unique_ptr<Link> &x) { return x.get() != l; });
      init(me, false, true);
    }
    if (!hosting || locked || roster.size() >= 15 ||
        occupied(l->user, l->key)) {
      l->dead = true;
      return;
    }
    string welcome;
    if (group) {
      if (strict && !(proof.empty() && pins.count(l->user) && pins.at(l->user) == l->key) && lower(proof) != fingerprint(l->user, l->key)) {
        status = "Verification required";
        return;
      }
      string result;
      string member = l->key + l->user;
      if (!mls.run('A', char(member.size()) + member + l->package, result) ||
          result.size() < 3) {
        l->dead = true;
        status = "Invalid MLS invitation";
        return;
      }
      unsigned len = 256 * (Byte)result[0] + (Byte)result[1];
      welcome = result.substr(2 + len);
      for (auto &peer : links)
        if (peer->phase == Link::Live)
          peer->put("C" + result.substr(2, len));
      finishPending("membership changed");
      if (strict) {
        pins[l->user] = l->key;
        checked.insert(l->user);
      }
    }
    string intro = string(group ? "G" : "D") + identity + name;
    l->put("A" + sign(l->context + "accept" + intro) + intro);
    if (group) {
      l->put("W" + welcome);
      event(l->user + " joined");
    }
    if (priority(l->ip)) reserved.clear();
    roster[l->user] = l->key;
    l->heard = time(nullptr);
    l->phase = Link::Live;
    state = Chat;
    other = l->user;
    rosterUpdate();
    status = other + " joined. Compare identity codes.";
    restoreTrust();
  }
  void decline() {
    if (auto l = request()) {
      cooldown[l->ip] = time(nullptr) + 5;
      l->dead = true;
      status = "Request declined";
    }
  }
  bool update(const string &s) {
    std::map<string, string> fresh;
    std::set<string> keys, nicks;
    if (s.size() < 3 || (Byte)s[1] > 1 || (Byte)s[2] > 1 ||
        (!group && (s[1] || s[2])) || (state == Chat && strict != bool(s[2])))
      return false;
    if (retries && bool(s[2]) != expectedStrict) {
      identityMismatch = true;
      return false;
    }
    locked = s[1];
    strict = s[2];
    for (size_t i = 3; i < s.size();) {
      unsigned n = (Byte)s[i++];
      if (i + n + 32 > s.size() || fresh.size() >= 15)
        return false;
      string u = s.substr(i, n), k = s.substr(i + n, 32);
      i += n + 32;
      if (!nick(u) || !keys.insert(k).second ||
          !nicks.insert(lower(u)).second)
        return false;
      if (roster.count(u) && roster.at(u) != k)
        return false;
      fresh[u] = k;
    }
    if (fresh.size() < 2 || (!group && fresh.size() != 2) ||
        fresh[name] != identity || fresh[hostName] != hostKey)
      return false;
    if (group) {
      string ids;
      if (!mls.run('R', "", ids))
        return false;
      size_t count = 0;
      for (size_t i = 0; i < ids.size();) {
        unsigned len = (Byte)ids[i++];
        if (len <= 32 || i + len > ids.size())
          return false;
        string u = ids.substr(i + 32, len - 32);
        if (!fresh.count(u) || fresh.at(u) != ids.substr(i, 32))
          return false;
        i += len;
        ++count;
      }
      if (count != fresh.size())
        return false;
      for (auto &m : fresh)
        if (!roster.count(m.first) && state == Chat)
          event(m.first + " joined");
    }
    for (auto &m : roster)
      if (!fresh.count(m.first)) {
        event(m.first + " left");
        seen.erase(m.second);
        checked.erase(m.first);
        if (keys.count(m.second))
          return false;
      }
    roster.swap(fresh);
    changing = false;
    retries = 0;
    state = Chat;
    status = "Encrypted. Compare identity codes in Verify.";
    restoreTrust();
    return true;
  }
  string scope() const {
    return group ? "W021/group/" + hostKey : "W021/dm/" + links.front()->context;
  }
  bool say(const string &text) {
    auto fail = [&](const string &why) { status = why; return false; };
    if (state != Chat || roster.size() < 2) return fail("Waiting for another member.");
    if (!plain(text)) return fail("Enter 1-1000 printable characters.");
    if (!ready()) return fail("Verification or group update pending.");
    if (!sendRate.allow()) return fail("Slow down. Limit is 8 messages per second.");
    for (auto &l : links)
      if (l->phase == Link::Live && (l->dead || l->output.size() > 120000))
        return fail("Connection busy. Try again.");
    string body = counter(++serial) + char(name.size()) + name + text;
    string packet = "M" + sign(scope() + body) + body;
    if (group) {
      string enc;
      if (!mls.run('E', packet, enc))
        return fail("Group encryption failed. Rejoin the group.");
      packet = "Z" + enc;
    }
    if (!group) {
      links.front()->put(packet);
    } else {
      for (auto &l : links)
        if (l->phase == Link::Live) l->put(packet);
    }
    auto &receipt = pendingMessages[serial];
    receipt.digest = messageId(packet);
    receipt.until = time(nullptr) + 15;
    for (auto &m : roster)
      if (m.first != name) receipt.waiting.insert(m.second);
    line(name, text);
    status = "Awaiting delivery confirmation";
    return true;
  }
  bool parse(Link &l, const string &wire) {
    if (wire.empty() || !l.traffic.allow(group ? (l.client ? 540 : 180) : 32) ||
        (group && l.client && !l.withinBudget(wire[0], wire.size())))
      return false;
    l.heard = time(nullptr);
    string s = wire;
    if (!group && state == Chat && (!directBound() || links.front().get() != &l))
      return false;
    if (!group && state == Chat && l.phase == Link::Live && s == "V") {
      mutual = true;
      status = "Peer verified your identity.";
      return true;
    }
    if (l.phase == Link::Live && s == "P")
      return true;
    if (l.phase == Link::Live && s == "X")
      return false;
    if (l.phase == Link::Live && l.client && group) {
      if (s[0] == 'W' && state == Joining)
        return mls.apply('W', s.substr(1));
      if (s[0] == 'C' && state == Chat && !changing) {
        finishPending("membership changed");
        changing = true;
        return mls.apply('C', s.substr(1));
      }
    }
    if (l.phase == Link::Request && group) {
      if (s.size() < 3 || s[0] != 'J')
        return false;
      unsigned n = (Byte)s[1];
      if (n < 99 || n > 122 || s.size() <= n + 2 || s.size() - n - 2 > 1024)
        return false;
      l.package = s.substr(n + 2);
      s = s.substr(2, n);
    }

    if (l.phase == Link::Request || l.phase == Link::Waiting) {
      if (l.client && state != Joining) return false;
      if (!l.client && !group && state != Idle) return false;
      bool client = l.client;
      if (s.size() < 99 || s.size() > 122 || s[0] != (client ? 'A' : 'Q'))
        return false;
      string intro = s.substr(65), u = intro.substr(33),
             k = intro.substr(1, 32);
      if (!nick(u) || intro[0] != (group ? 'G' : 'D') || occupied(u, k) ||
          lower(name) == lower(u) || k == identity)
        return false;
      if (!validSig(k, s.substr(1, 64),
                    l.context + (client ? "accept" : "request") + intro))
        return false;
      l.user = u;
      l.key = k;
      if (client) {
        if (retries && (k != expectedKey || u != expectedName)) {
          identityMismatch = true;
          return false;
        }
        hostKey = k;
        hostName = other = u;
        l.phase = Link::Live;
        l.until = time(nullptr) + 10;
      } else {
        if (locked || roster.size() >= 15)
          return false;
        l.phase = Link::Pending;
        l.until = time(nullptr) + (group && strict ? 60 : 30);

      }
      return true;
    }
    if (l.phase != Link::Live)
      return false;
    if (l.client && s[0] == 'R') {
      if (group && !l.welcomed) return false;
      if (!changing && s == l.lastRoster) return true;
      if (!update(s)) return false;
      l.lastRoster = s;
      for (auto it = l.bySender.begin(); it != l.bySender.end(); )
        if (!roster.count(it->first)) it = l.bySender.erase(it); else ++it;
      return true;
    }
    if (state == Chat && s[0] == 'Y') {
      if (changing || s.size() != 161) return false;
      const string from = s.substr(1,32), to = s.substr(33,32), id = s.substr(65,32);
      if ((!l.client && from != l.key) || from == to ||
          !validSig(from, s.substr(97), "Wirelabs receipt 0.2.1/" + s.substr(1,96)))
        return false;
      if (to == identity) {
        for (auto it = pendingMessages.begin(); it != pendingMessages.end(); ++it) {
          auto &receipt = it->second;
          if (receipt.digest != id) continue;
          if (receipt.waiting.erase(from) && receipt.waiting.empty()) {
            status = "Delivered #" + std::to_string(it->first);
            pendingMessages.erase(it);
            event(status);
          }
          break;
        }
      } else if (hosting && group) {
        auto ticket = tickets.find(id);
        if (ticket == tickets.end() || ticket->second.digest != to ||
            ticket->second.until <= time(nullptr) || !ticket->second.waiting.erase(from))
          return true;
        for (auto &peer : links)
          if (peer->phase == Link::Live && peer->key == to) peer->put(wire);
        if (ticket->second.waiting.empty()) tickets.erase(ticket);
      }
      return true;
    }
    string sender;
    if (group) {
      if (changing || s[0] != 'Z' || state != Chat)
        return false;
      string dec;
      if (!mls.run('M', s.substr(1), dec))
        return false;
      if (dec.empty())
        return true;
      if (dec.size() < 33)
        return false;
      sender = dec.substr(0, 32);
      s = dec.substr(32);
    }
    if (!group && !ready()) return false;
    if (state != Chat || s[0] != 'M' || s.size() < 76)
      return false;
    string body = s.substr(65);
    unsigned n = (Byte)body[8];
    if (n + 9 >= body.size())
      return false;
    string who = body.substr(9, n), text = body.substr(n + 9);
    if (!plain(text) || !roster.count(who) || who == name ||
        (!l.client && who != l.user))
      return false;
    if (group && sender != roster.at(who))
      return false;
    if (!validSig(roster.at(who), s.substr(1, 64), scope() + body))
      return false;
    uint64_t seq = 0;
    for (int i = 0; i < 8; i++)
      seq = seq * 256 + (Byte)body[i];
    if (seq <= seen[roster.at(who)])
      return false;
    if (group && l.client) {
      if (!l.bySender.emplace(who, MessageBudget(12, 8)).first->second.allow()) return false;
    } else if (!l.incoming.allow()) return false;
    seen[roster.at(who)] = seq;
    if (strict && !checked.count(who))
      return true;
    line(who, text);
    const string id = messageId(wire);
    const string data = identity + roster.at(who) + id;
    l.put("Y" + data + sign("Wirelabs receipt 0.2.1/" + data));
    if (hosting && group) {
      Receipt ticket;
      ticket.digest = sender;
      ticket.until = time(nullptr) + 15;
      for (auto &peer : links) {
        if (peer.get() == &l || peer->phase != Link::Live || peer->dead) continue;
        peer->put(wire);
        ticket.waiting.insert(peer->key);
      }
      if (!ticket.waiting.empty()) tickets[id] = std::move(ticket);
    }
    return true;
  }
  bool step(Link &l) {
    if (l.phase == Link::Live && !l.dead) {
      auto now = time(nullptr);
      if (now - l.heard > 22) {
        l.lost = true;
        return false;
      }
      if (now - l.ping >= 6) {
        l.ping = now;
        l.put("P");
      }
    }
    if (!l.pump())
      return false;
    if (l.phase == Link::Connecting)
      return true;
    if (l.phase == Link::Keys) {
      if (l.input.size() < 36)
        return true;
      if (!l.handshake())
        return false;
      if (l.client) {
        string intro = string(group ? "G" : "D") + identity + name;
        string q = "Q" + sign(l.context + "request" + intro) + intro;
        if (group) {
          string package;
          if (!mls.run('K', "", package))
            return false;
          q = string("J") + char(q.size()) + q + package;
        }
        l.put(q);
        status = "Waiting for approval...";
      }
    }
    if (l.client && state == Joining && time(nullptr) > l.until)
      return false;
    // Bound work between GUI events even if the group host never stops writing.
    const auto deadline = MessageBudget::Clock::now() + std::chrono::milliseconds(5);
    size_t processed = 0;
    for (int i = 0; i < 24 && processed < 32768; i++) {
      if (i && MessageBudget::Clock::now() >= deadline) break;
      string s;
      int r = l.pull(s);
      if (!r)
        return true;
      processed += s.size();
      bool valid = r > 0 && parse(l, s);
      if (!s.empty())
        sodium_memzero(bytes(s), s.size());
      if (!valid)
        return false;
    }
    return true;
  }
  void tick() {
    for (auto it = tickets.begin(); it != tickets.end(); )
      if (it->second.until <= time(nullptr)) it = tickets.erase(it); else ++it;
    while (!pendingMessages.empty() && pendingMessages.begin()->second.until <= time(nullptr)) {
      status = "Delivery unconfirmed #" + std::to_string(pendingMessages.begin()->first);
      event(status);
      pendingMessages.erase(pendingMessages.begin());
    }
    if (state == Retry && time(nullptr) >= retryAt) {
      state = Idle;
      dial(retryIP, retryName, retryGroup);
      if (state == Idle)
        stop("Reconnect failed");
      return;
    }

    if (server != INVALID_SOCKET) {
      sockaddr_in a = {};
      Len len = sizeof a;
      // Drain a bounded batch so one noisy source cannot use every tick.
      for (int i = 0; i < 16; ++i) {
        len = sizeof a;
        SOCKET s = accept(server, (sockaddr *)&a, &len);
        if (s == INVALID_SOCKET) break;
        string addr = inet_ntoa(a.sin_addr);
        if (!allowed(ntohl(a.sin_addr.s_addr)) || !asyncSocket(s) || !admit(addr))
          closesocket(s);
        else
          links.emplace_back(new Link(s, false, addr));
      }
    }
    for (auto it = links.begin(); it != links.end();) {
      Link &l = **it;
      if (step(l)) {
        ++it;
        continue;
      }
      if (identityMismatch)
        return stop("Reconnect blocked. Host or verification mode changed.");
      if (!l.client && l.phase != Link::Live) {
        cooldown[l.ip] = time(nullptr) + (time(nullptr) >= l.until ? 10 : 5);
        it = links.erase(it);
        continue;
      }
      if (!hosting && l.client && retries < 3 &&
          ((state == Chat && l.lost) ||
           (state == Joining && retries && l.phase == Link::Connecting))) {
        auto addr = ip, me = name;
        bool room = group;
        string originalKey = retries ? expectedKey : hostKey;
        string originalName = retries ? expectedName : hostName;
        bool originalStrict = retries ? expectedStrict : strict;
        unsigned n = retries + 1;
        stop("Connection lost. Reconnecting...");
        expectedKey = originalKey;
        expectedName = originalName;
        expectedStrict = originalStrict;
        retryIP = addr;
        retryName = me;
        retryGroup = room;
        retries = n;
        retryAt = time(nullptr) + 2 * n;
        state = Retry;
        return;
      }
      if (!hosting || !group) {
        if (state == Chat) return stop(l.lost ? "Connection lost." : "Chat closed or invalid data received.");
        if (time(nullptr) > l.until) return stop("Connection or approval timed out.");
        if (l.phase == Link::Connecting) return stop("Cannot connect. Check IP, port and firewall.");
        if (l.phase == Link::Keys) return stop("Handshake failed. Both sides need Wirelabs 0.2.1.");
        if (l.phase == Link::Pending) return stop("Request withdrawn.");
        return stop("Join failed or declined. Check mode, nickname and room capacity.");
      }
      bool active = l.phase == Link::Live;
      if (active) {
        string commit;
        if (!mls.run('D', l.key + l.user, commit))
          return stop("Group closed: key update failed");
        for (auto &peer : links)
          if (peer.get() != &l && peer->phase == Link::Live)
            peer->put("C" + commit);
        finishPending("membership changed");
        event(l.user + " left");
        seen.erase(l.key);
        checked.erase(l.user);
        roster.erase(l.user);
        status = l.user + " left";
      }
      it = links.erase(it);
      if (active)
        rosterUpdate();
    }
  }
};
