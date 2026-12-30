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
  App a;
  a.host("Host");
  for (int i=0;i<14;++i) a.roster["Member"+std::to_string(i)]=string(32, char(i));
  a.sidebar();
  for(int j=0;j<3;j++) {
    auto begin=clock();
    for(int i=0;i<100000;i++) a.sidebar();
    printf("%.1f ms\n",1000.0*(clock()-begin)/CLOCKS_PER_SEC);
  }
}
