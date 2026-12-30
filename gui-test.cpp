#define main oldmain
#include "main.cpp"
#undef main
#include <cstdlib>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "CHECK failed at %d: %s\n", __LINE__, #x);               \
      std::abort();                                                            \
    }                                                                          \
  } while (false)
int main() {
  signal(SIGPIPE, SIG_IGN);
  CHECK(sodium_init() >= 0);
  Fl::set_boxtype(FL_FREE_BOXTYPE, button, 1, 1, 2, 2);
  Fl::set_boxtype((Fl_Boxtype)(FL_FREE_BOXTYPE + 1), panel, 4, 1, 8, 2);
  Fl::set_boxtype((Fl_Boxtype)(FL_FREE_BOXTYPE + 2), panel, 10, 8, 20, 16);
  App a, b, c;
  auto pump = []() {
    for (int i = 0; i < 25; i++)
      Fl::wait(.04);
  };
  a.user.value("Host");
  b.user.value("Guest");
  b.target.value(a.address().c_str());
  CHECK(a.reserve("127.0.0.1"));
  b.go.do_callback();
  pump();
  CHECK(a.request() && a.mode.active() && a.target.visible() && a.acceptDM.visible());
  a.mode.value(1);
  a.mode.do_callback();
  a.go.do_callback();
  CHECK(a.state == Peer::Chat);
  pump();
  CHECK(b.state == Peer::Idle);
  for (auto t : {&b, &c}) {
    t->user.value(t == &b ? "Hugo" : "Marisa");
    t->mode.value(2);
    t->mode.do_callback();
    t->target.value(a.address().c_str());
    CHECK(a.reserve("127.0.0.1"));
    t->go.do_callback();
    pump();
    CHECK(a.request() && a.go.visible());
    a.go.do_callback();
    pump();
    CHECK(t->state == Peer::Chat && !t->sendBtn.active());
    CHECK(t->verify("Host", a.code("Host")));
    t->refresh();
    CHECK(t->sendBtn.active());
  }
  CHECK(c.verify("Hugo", b.code("Hugo")));
  c.refresh();
  b.msg.value("Testing");
  b.sendBtn.do_callback();
  pump();
  CHECK(b.pendingMessages.empty());
  auto sent = b.history.text();
  CHECK(strstr(sent, "#1 queued") && strstr(sent, "Delivered #1"));
  free(sent);
  auto s = c.history.text();
  puts(s);
  CHECK(strstr(s, "Hugo [verified]: Testing"));
  free(s);
  a.hang.do_callback();
  pump();
  CHECK(c.history.length() == c.styles.length() && c.state == Peer::Idle);
}
