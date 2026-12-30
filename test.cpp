#include "peer.h"
#include <cstdlib>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "CHECK failed at %d: %s\n", __LINE__, #x);               \
      std::abort();                                                            \
    }                                                                          \
  } while (false)
#include <signal.h>
struct T : Peer {
  string log, events;
  void event(const string &s) override { events += s + "\n"; }
  void clear() override { log.clear(); }
  void line(const string &u, const string &t) override {
    log += u + ":" + t + "\n";
  }
};
int main() {
  signal(SIGPIPE, SIG_IGN);
  CHECK(sodium_init() >= 0);
  MessageBudget rate;
  auto now = rate.last;
  for (int i = 0; i < 8; ++i) CHECK(rate.allow(now));
  CHECK(!rate.allow(now + std::chrono::milliseconds(124)));
  CHECK(rate.allow(now + std::chrono::milliseconds(125)));
  Link limits(INVALID_SOCKET, true, "127.0.0.1");
  CHECK(limits.withinBudget('W', 256) && !limits.withinBudget('W', 256));
  CHECK(!limits.withinBudget('Z', 8193) && !limits.withinBudget('R', 859));
  limits.commits.tokens = 0;
  CHECK(!limits.withinBudget('C', 512) && limits.withinBudget('Y', 161));
  T admission;
  CHECK(!admission.admit("127.0.0.1"));
  CHECK(admission.reserve("127.0.0.1"));
  for (int i=1; i<=32; ++i)
    CHECK(!admission.admit("192.168.1." + std::to_string(i)));
  CHECK(admission.admit("127.0.0.1"));
  admission.reservationEnd = 0;
  CHECK(!admission.admit("127.0.0.1"));
  T p[17];
  for (auto &t : p) {
    t.start(t.net);
    CHECK(t.port);
  }
  auto pump = [&] {
    for (int i = 0; i < 70; i++) {
      for (auto &t : p)
        t.tick();
      usleep(1000);
    }
  };
  auto &h = p[0];
  auto &a = p[1];
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  a.dial(h.address(), "Early");
  pump();
  CHECK(h.request() && h.state == Peer::Idle);
  a.stop();
  pump();
  CHECK(!h.request() && !h.admit("127.0.0.1"));
  // Model a distinct source awaiting the handshake before starting a DM.
  a.links.emplace_back(new Link(INVALID_SOCKET, false, "192.168.1.42"));
  CHECK(!a.admit("192.168.1.42"));
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  a.dial(h.address(), "Hugo");
  CHECK(a.links.size() == 1 && a.links.front()->client);
  pump();
  CHECK(h.request());
  CHECK(!h.admit("127.0.0.1"));
  h.links.emplace_back(new Link(INVALID_SOCKET, false, "192.168.1.43"));
  h.approve("Marisa");
  CHECK(h.directBound() && h.links.size() == 1);
  pump();
  CHECK(h.state == Peer::Chat && a.state == Peer::Chat);
  CHECK(!h.verify("Hugo", "bad") && h.verify("Hugo", a.code("Hugo")));
  CHECK(!a.say("blocked") && !h.say("blocked"));
  CHECK(a.verify("Marisa", h.code("Marisa")));
  pump();
  string prior = a.code("Hugo");
  CHECK(a.directBound());
  a.links.emplace_back(new Link(INVALID_SOCKET, false, "192.168.1.44"));
  a.links.back()->phase = Link::Live;
  CHECK(!a.say("blocked on ambiguous transport") && a.links.back()->output.size() == 36);
  a.links.pop_back();
  CHECK(a.say("secret message"));
  CHECK(a.links.front()->output.find("secret message") == string::npos);
  pump();
  CHECK(a.pendingMessages.empty() && a.events.find("Delivered") != string::npos);
  CHECK(h.log == "Hugo:secret message\n");
  CHECK(h.say("reply"));
  pump();
  CHECK(a.log == h.log);
  CHECK(a.say("timeout"));
  a.pendingMessages.begin()->second.until = 0;
  pump();
  CHECK(a.events.find("Delivery unconfirmed") != string::npos);
  a.links.front()->heard = time(nullptr) - 25;
  pump();
  CHECK(a.state == Peer::Retry);
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  a.retryAt = 0;
  pump();
  CHECK(h.request());
  h.approve("Marisa");
  pump();
  CHECK(a.ready() && h.ready() && a.code("Hugo") == prior);
  CHECK(a.say("tamper"));
  a.links.front()->output.back() ^= 1;
  pump();
  CHECK(h.state == Peer::Idle && a.log.empty() && h.log.empty());
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  a.dial(h.address(), "Hugo");
  pump();
  CHECK(a.code("Hugo").empty());
  h.decline();
  pump();
  CHECK(a.state == Peer::Idle);
  CHECK(!h.admit("127.0.0.1"));
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  p[3].dial(h.address(), "Hugo");
  pump();
  h.approve("Marisa");
  pump();
  CHECK(h.status.find("Identity changed") == 0 && !h.ready());
  p[3].stop();
  pump();
  h.links.emplace_back(new Link(INVALID_SOCKET, false, "192.168.1.42"));
  h.host("Host");
  CHECK(h.links.empty());
  h.links.emplace_back(new Link(INVALID_SOCKET, false, "192.168.1.42"));
  h.links.front()->until = 0;
  h.tick();
  CHECK(!h.admit("192.168.1.42"));
  CHECK(h.links.empty() && h.state == Peer::Chat);
  for (int i = 1; i <= 14; i++) {
    if (!h.locked) CHECK(h.reserve("127.0.0.1"));
    p[i].dial(h.address(), i == 1 ? "Hugo" : "User" + std::to_string(i), true);
    pump();
    CHECK(h.request());
    if (i == 2) {
      // A failed admission must not disturb the existing two-member group.
      auto applicant = h.request();
      string member = applicant->key + applicant->user;
      string prefix = char(member.size()) + member;
      string proposal = prefix + applicant->package;
      string before, after, unused;
      CHECK(h.mls.run('R', "", before));
      CHECK(!h.mls.run('A', prefix + string(1025, 'x'), unused));
      Byte tiny[1];
      CHECK(room_call(h.mls.p, 'A', readBytes(proposal), proposal.size(), tiny, 1) < 0);
      CHECK(h.mls.run('R', "", after) && before == after);
    }
    h.approve("Host");
    pump();
    CHECK(p[i].state == Peer::Chat);
    CHECK(!p[i].ready() && !p[i].say("before host verification"));
    CHECK(!p[i].verify("Host", "wrong"));
    CHECK(p[i].verify("Host", h.code("Host")) && p[i].ready());
    if (i == 1) {
      CHECK(prior == a.code("Hugo"));
      if (!h.locked) CHECK(h.reserve("127.0.0.1"));
      p[16].dial(h.address(), "HUGO", true);
      pump();
      CHECK(!h.request() && p[16].state == Peer::Idle);
      CHECK(!h.admit("127.0.0.1"));
    }
  }
  for (int i = 0; i < 15; i++) {
    CHECK(p[i].roster.size() == 15);
    CHECK(p[i].code("Hugo") == a.code("Hugo"));
    CHECK(p[i].say("hello"));
  }
  pump();
  for (int i = 0; i < 15; i++)
    CHECK(std::count(p[i].log.begin(), p[i].log.end(), '\n') == 15);
  pump();
  for (int i = 0; i < 15; i++)
    CHECK(p[i].pendingMessages.empty() && p[i].events.find("Delivered") != string::npos);
  CHECK(h.tickets.empty());
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  p[15].dial(h.address(), "Extra", true);
  pump();
  CHECK(p[15].state == Peer::Idle && !h.request());
  CHECK(p[2].verify("Hugo", prior));
  CHECK(p[2].verify("Hugo", a.code("Hugo")));
  a.stop();
  pump();
  CHECK(p[2].checked.size() == 1 && p[2].checked.count("Host") && p[2].roster.size() == 14);
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  p[15].dial(h.address(), "Hugo", true);
  pump();
  h.approve("Host");
  pump();
  CHECK(p[15].log.empty());
  CHECK(p[2].verify("Hugo", p[15].code("Hugo")));
  CHECK(p[15].verify("Host", h.code("Host")));
  CHECK(p[15].say("rejoined"));
  pump();
  CHECK(p[2].log.find("rejoined") != string::npos);
  h.stop();
  pump();
  for (auto &t : p)
    CHECK(t.state == Peer::Idle && t.log.empty());
  CHECK(plain(u8"Olá 世界 Ελληνικά Привет"));
  CHECK(!plain("\xc0\x80") && !plain("\xed\xa0\x80") &&
        !plain("\xf4\x90\x80\x80"));
  h.host("Owner", true);
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  a.dial(h.address(), "Hugo", true);
  pump();
  CHECK(h.request());
  h.approve("Owner", "wrong");
  pump();
  CHECK(h.request() && h.roster.size() == 1);
  h.approve("Owner", a.fingerprint(a.name, a.identity));
  pump();
  CHECK(a.strict && !a.ready() && h.ready() && !a.say("blocked"));
  CHECK(a.verify("Owner", h.code("Owner")));
  CHECK(a.say(u8"Olá 世界"));
  pump();
  CHECK(h.log.find(u8"Olá 世界") != string::npos);
  auto &b = p[2];
  h.lockRoom();
  pump();
  CHECK(a.locked);
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  b.dial(h.address(), "Bob", true);
  pump();
  CHECK(!h.request() && b.state == Peer::Idle);
  h.lockRoom();
  pump();
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  b.dial(h.address(), "Bob", true);
  pump();
  CHECK(h.request());
  CHECK(a.say("in flight"));
  h.approve("Owner", b.fingerprint(b.name, b.identity));
  pump();
  CHECK(a.events.find("unconfirmed") != string::npos);
  CHECK(h.roster.size() == 3 && !a.ready());
  CHECK(a.verify("Bob", b.code("Bob")));
  CHECK(a.ready());
  string stale;
  CHECK(b.mls.run('E', "stale", stale));
  h.kick("Bob");
  pump();
  CHECK(b.state == Peer::Idle && a.roster.size() == 2 && h.roster.size() == 2);
  string clear;
  CHECK(h.mls.run('M', stale, clear) && clear.empty());
  CHECK(a.say("after kick"));
  pump();
  CHECK(h.log.find("after kick") != string::npos);
  auto old = a.identity;
  a.links.front()->heard = time(nullptr) - 25;
  pump();
  CHECK(a.state == Peer::Retry && h.roster.size() == 1);
  if (!h.locked) CHECK(h.reserve("127.0.0.1"));
  a.retryAt = 0;
  pump();
  CHECK(h.request() && a.identity == old);
  h.approve("Owner", a.fingerprint(a.name, a.identity));
  pump();
  CHECK(a.ready());
  CHECK(a.verify("Owner", h.code("Owner")));
  int sent = 0;
  for (int i = 0; i < 40; i++)
    if (a.say("slow"))
      sent++;
  CHECK(sent <= 8);
  pump();
  CHECK(h.roster.size() == 2);
  for (int changed = 0; changed < 2; ++changed) {
    a.links.front()->heard = time(nullptr) - 25;
    pump();
    CHECK(a.state == Peer::Retry && a.expectedStrict);
    h.stop();
    if (changed) h.seeded = false;
    h.host("Owner", changed != 0);
    if (!h.locked) CHECK(h.reserve("127.0.0.1"));
    a.retryAt = 0;
    pump();
    CHECK(h.request());
    h.approve("Owner", a.fingerprint(a.name, a.identity));
    pump();
    CHECK(a.state == Peer::Idle);
    CHECK(a.status.find("Reconnect blocked") == 0);
    CHECK(!a.say("blocked"));
    h.stop();
    if (!changed) {
      h.host("Owner", true);
      if (!h.locked) CHECK(h.reserve("127.0.0.1"));
      a.dial(h.address(), "Hugo", true);
      pump();
      h.approve("Owner", a.fingerprint(a.name, a.identity));
      pump();
      CHECK(a.ready());
    }
  }
  puts("PASS");
}
