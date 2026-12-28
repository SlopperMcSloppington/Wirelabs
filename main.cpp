#include "peer.h"
#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Text_Display.H>
#include <signal.h>
#include <FL/fl_draw.H>

static void panel(int x,int y,int w,int h,Fl_Color c) {
  fl_color(c);
  fl_rectf(x,y,w,h);
  fl_color(fl_rgb_color(188,193,199));
  fl_rect(x,y,w,h);
}
static void button(int x,int y,int w,int h,Fl_Color c) {
  panel(x,y,w,h,c);
  fl_color(FL_WHITE);
  fl_line(x+1,y+1,x+w-2,y+1);
  fl_color(fl_color_average(c,FL_BLACK,0.96f));
  fl_rectf(x+1,y+h/2,w-2,h-h/2-1);
}
struct App : Peer {
  Fl_Text_Buffer history, styles;
  Fl_Text_Display::Style_Table_Entry palette[4] = {
    {fl_rgb_color(33,37,42),FL_HELVETICA,14,0},
    {fl_rgb_color(102,111,122),FL_HELVETICA,14,0},
    {fl_rgb_color(34,91,149),FL_HELVETICA_BOLD,14,0},
    {fl_rgb_color(58,65,72),FL_HELVETICA_BOLD,14,0}
  };
  Fl_Double_Window win{700, 420, "Wireline"};
  Fl_Input user{74,8,163,25,"Nickname "};
  Fl_Choice local{350,8,187,25,"Local address "};
  Fl_Button copy{543,8,149,25,"Copy address"};
  Fl_Input target{74,39,463,25,"IP:port "};
  Fl_Button go{543,39,149,25,"Connect"};
  Fl_Button no{388,39,149,25,"Decline"};
  Fl_Button hang{543,39,149,25,"Disconnect"};
  Fl_Box header{7,72,686,25,"   Direct chat"};
  Fl_Text_Display view{7,97,686,254};
  Fl_Input msg{7,358,592,29};
  Fl_Button sendBtn{605,358,88,29,"Send"};
  Fl_Box info{7,392,686,24};
  std::vector<Net> nets;
  int last = -1;
  string old;
  void line(const string &who, const string &text) override {
    time_t now = time(NULL);
    char stamp[20];
    strftime(stamp, sizeof stamp, "%H:%M    ", localtime(&now));
    string prefix = who+": ";
    string tags = string(strlen(stamp),'B') + string(prefix.size(),who==name?'C':'D') + string(text.size()+1,'A');
    styles.append(tags.c_str());
    history.append((string(stamp)+prefix+text+"\n").c_str());
    if (history.length() > 48000) {
      int cut=history.line_end(8000)+1;
      styles.remove(0,cut);
      history.remove(0,cut);
    }
    view.insert_position(history.length());
    view.show_insert_position();
  }
  void note(string text) {
    styles.text(string(text.size(),'B').c_str());
    history.text(text.c_str());
  }
  void clear() override {
    note("");
    msg.value("");
    target.value("");
  }
  void refresh() {
    if (old != status) {
      old = status;
      info.copy_label(("  " + status).c_str());
    }
    if (last == state)
      return;
    last = state;
    auto enable = [](Fl_Widget &w, bool on) {
      if (on)
        w.activate();
      else
        w.deactivate();
    };
    enable(user, state == Idle || state == Ask);
    enable(local, state == Idle && nets.size() > 1);
    enable(target, state == Idle);
    if (state==Idle || state==Ask) go.show(); else go.hide();
    go.label(state==Ask?"Accept":"Connect");
    if(state==Ask) { target.hide(); no.show(); } else { target.show(); no.hide(); }
    if(state!=Idle && state!=Ask) hang.show(); else hang.hide();
    header.copy_label(state==Chat?("   "+other).c_str():state==Ask?"   Incoming request":"   Direct chat");
    enable(msg, state == Chat);
    enable(sendBtn, state == Chat);
    if (state == Ask) {
      note(other+" ("+ip+") wants to chat. Enter your nickname and choose Accept or Decline.");
      user.take_focus();
    }
    if (state == Chat) {
      note("");
      msg.take_focus();
    }
    if (state == Idle) {
      string hint="Enter a nickname, then share your local address or connect to a peer.\n";
      if(net.ip==0x7f000001) hint+="No LAN adapter found. Local testing only.";
      note(hint);
      user.take_focus();
    }
  }
  void action(Fl_Widget *w) {
    if (w == &copy) {
      auto s = address();
      Fl::copy(s.c_str(), s.size(), 1);
    } else if (w == &local) {
      start(nets[local.value()]);
      last = -1;
    } else if (w == &hang || w == &no)
      stop();
    else if (w == &user) {
      if (state == Ask)
        go.take_focus();
      else
        target.take_focus();
    } else if (w == &go || w == &target) {
      if (state == Ask)
        approve(user.value());
      else if (state == Idle)
        dial(target.value(), user.value());
    } else if (state == Chat) {
      if (say(msg.value())) {
        msg.value("");
        chat();
      } else
        status = "Use 1-1000 printable ASCII characters. If busy, try again.";
      msg.take_focus();
    }
    refresh();
  }
  static void timer(void *p) {
    auto a = (App *)p;
    a->tick();
    a->refresh();
    Fl::repeat_timeout(.05, timer, p);
  }
  App() {
    win.end();
    win.resizable(view);
    win.size_range(700,300);
    for(int i=0;i<win.children();i++) {
      auto w=win.child(i);
      w->labelsize(13);
      w->labelcolor(fl_rgb_color(42,46,51));
      w->selection_color(fl_rgb_color(64,120,181));
    }
    for(Fl_Button *b:{&copy,&go,&no,&hang,&sendBtn}) {
      b->box(FL_FREE_BOXTYPE);
      b->down_box((Fl_Boxtype)(FL_FREE_BOXTYPE+1));
      b->color(fl_rgb_color(249,249,249),fl_rgb_color(217,231,246));
    }
    Fl_Boxtype field=(Fl_Boxtype)(FL_FREE_BOXTYPE+1);
    for(Fl_Input *i:{&user,&target,&msg}) {
      i->box(field);
      i->textsize(14);
    }
    local.box(field);
    local.color(FL_WHITE);
    local.textsize(13);
    header.box(FL_FLAT_BOX);
    header.color(fl_rgb_color(224,228,233));
    header.labelfont(FL_HELVETICA_BOLD);
    for(Fl_Box *b:{&header,&info})
      b->align(FL_ALIGN_LEFT|FL_ALIGN_INSIDE|FL_ALIGN_CLIP);
    history.canUndo(0);
    styles.canUndo(0);
    view.box((Fl_Boxtype)(FL_FREE_BOXTYPE+2));
    view.buffer(history);
    view.highlight_data(&styles,palette,4,0,nullptr,nullptr);
    view.wrap_mode(Fl_Text_Display::WRAP_AT_BOUNDS,0);
    view.textfont(FL_HELVETICA);
    view.textsize(14);
    view.color(FL_WHITE);
    user.maximum_size(24);
    target.maximum_size(21);
    msg.maximum_size(1000);
    for (Fl_Input *i : {&user, &target, &msg})
      i->when(FL_WHEN_ENTER_KEY_ALWAYS);
    for (int i = 0; i < win.children(); i++) {
      auto w = win.child(i);
      if (w != &view)
        w->callback([](Fl_Widget *w, void *p) { ((App *)p)->action(w); }, this);
    }
    for (auto n : networks())
      if (privateIP(n.ip) && n.ip != 0x7f000001 && n.mask)
        nets.push_back(n);
    if (nets.empty())
      nets.push_back(net);
    for (auto n : nets) {
      start(n);
      local.add(address().c_str());
    }
    local.value(0);
    if (nets.size() > 1)
      start(nets[0]);
    refresh();
    win.show();
    Fl::add_timeout(.05, timer, this);
  }
  ~App() {
    Fl::remove_timeout(timer, this);
    view.buffer(nullptr);
    if (fd != INVALID_SOCKET)
      closesocket(fd);
    if (server != INVALID_SOCKET)
      closesocket(server);
  }
};
int main() {
#ifdef _WIN32
  WSADATA data;
  if (WSAStartup(MAKEWORD(2, 2), &data))
    return 1;
#else
  signal(SIGPIPE, SIG_IGN);
#endif
  Fl::background(242,243,245);
  Fl::set_boxtype(FL_FREE_BOXTYPE,button,1,1,2,2);
  Fl::set_boxtype((Fl_Boxtype)(FL_FREE_BOXTYPE+1),panel,4,1,8,2);
  Fl::set_boxtype((Fl_Boxtype)(FL_FREE_BOXTYPE+2),panel,10,8,20,16);
  Fl::background2(255, 255, 255);
  Fl::set_color(FL_INACTIVE_COLOR,95,102,110);
  App app;
  return Fl::run();
}
