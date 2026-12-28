#include "peer.h"
#include <cassert>
struct Test : Peer {
  string log;
  void clear() override { log.clear(); }
  void line(const string &u, const string &t) override { log += u + " " + t; }
};
int main() {
  Test a, b, c;
  a.start(a.net);
  b.start(b.net);
  c.start(c.net);
  assert(a.port && b.port && a.port != b.port);
  auto pump = [&] {
    for (int i = 0; i < 40; i++) {
      a.tick();
      b.tick();
      c.tick();
      usleep(2000);
    }
  };
  a.dial("8.8.8.8:1234", "Alice");
  assert(a.state == Peer::Idle);
  a.dial(b.address(), "Alice");
  pump();
  assert(b.state == Peer::Ask);
  b.stop();
  pump();
  assert(a.state == Peer::Idle);
  a.dial(b.address(), "Alice");
  pump();
  b.approve("Bob");
  pump();
  assert(a.state == Peer::Chat && b.state == Peer::Chat);
  c.dial(b.address(), "Eve");
  pump();
  assert(c.state == Peer::Idle);
  assert(!a.say("abc\nxyz"));
  assert(a.say("Hello"));
  pump();
  assert(b.log == "Alice Hello");
  assert(b.say("Hi"));
  pump();
  assert(a.log == "Alice HelloBob Hi");
  a.stop();
  pump();
  assert(a.log.empty() && b.log.empty() && b.state == Peer::Idle);
  puts("PASS");
}
