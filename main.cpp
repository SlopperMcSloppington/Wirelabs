#include "peer.h"
#include <FL/Fl.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Output.H>
#include <FL/Fl_Text_Display.H>
#include <FL/fl_draw.H>
#include <signal.h>

static void panel(int x, int y, int w, int h, Fl_Color c) {
  fl_color(c);
  fl_rectf(x, y, w, h);
  fl_color(fl_rgb_color(188, 193, 199));
  fl_rect(x, y, w, h);
}
static void button(int x, int y, int w, int h, Fl_Color c) {
  panel(x, y, w, h, c);
  fl_color(FL_WHITE);
  fl_line(x + 1, y + 1, x + w - 2, y + 1);
  fl_color(fl_color_average(c, FL_BLACK, 0.96f));
  fl_rectf(x + 1, y + h / 2, w - 2, h - h / 2 - 1);
}
struct App : Peer {
  Fl_Text_Buffer history, styles;
  Fl_Text_Display::Style_Table_Entry palette[4] = {
      {fl_rgb_color(33, 37, 42), FL_HELVETICA, 14, 0},
      {fl_rgb_color(102, 111, 122), FL_HELVETICA, 14, 0},
      {fl_rgb_color(34, 91, 149), FL_HELVETICA_BOLD, 14, 0},
      {fl_rgb_color(58, 65, 72), FL_HELVETICA_BOLD, 14, 0}};
  Fl_Double_Window win{700, 420, "Wirelabs  /  0.2.2"};
  Fl_Input user{74, 8, 163, 25, "Nickname "};
  Fl_Choice local{350, 8, 187, 25, "Local address "};
  Fl_Button copy{543, 8, 72, 25, "Copy IP"};
  Fl_Button reserveBtn{618, 8, 74, 25, "Invite"};
  Fl_Button acceptDM{560, 392, 133, 24, "Accept DM"};
  Fl_Button declineDM{406, 392, 145, 24, "Decline DM"};
  Fl_Choice mode{397, 39, 140, 25};
  Fl_Input target{74, 39, 317, 25, "IP:port "};
  Fl_Button go{543, 39, 149, 25, "Connect"};
  Fl_Button no{388, 39, 149, 25, "Decline"};
  Fl_Button hang{543, 39, 149, 25, "Disconnect"};
  Fl_Box header{7, 72, 686, 25, "   Direct chat"};
  Fl_Text_Display view{7, 97, 686, 254};
  Fl_Input msg{7, 358, 592, 29};
  Fl_Button sendBtn{605, 358, 88, 29, "Send"};
  Fl_Box info{7, 392, 390, 24};
  Fl_Button members{560, 392, 133, 24, "Verify"};
  Fl_Button side{406, 392, 145, 24, "Members"};
  Fl_Hold_Browser people{493, 97, 200, 220};
  Fl_Button lockBtn{493, 322, 96, 29, "Lock"},
      removeBtn{593, 322, 100, 29, "Remove"};
  Fl_Input proof{74, 39, 302, 25, "Code "};
  Fl_Button copyCode{397, 39, 140, 25, "Copy my code"};
  bool expanded = true;
  string displayedHost;
  bool sidebarVisible = false, sidebarHost = false;
  std::set<string> displayedChecks;
  int oldW = 0, oldH = 0;
  std::vector<string> labels;
  void event(const string &s) override { line("*", s); }
  void sidebar() {
    bool show = group && state == Chat && expanded;
    int w = win.w(), h = win.h();
    // Compare displayed fields directly, without formatting public keys.
    bool same = show == sidebarVisible && oldW == w && oldH == h;
    if (same && !show) return;
    if (same && displayedHost == hostName && sidebarHost == hosting && labels.size() == roster.size() &&
        displayedChecks == checked) {
      size_t i = 0;
      for (const auto &m : roster)
        if (labels[i++] != m.first) { same = false; break; }
      if (same) return;
    }
    oldW = w;
    oldH = h;
    sidebarVisible = show;
    sidebarHost = hosting;
    displayedHost = show ? hostName : "";
    displayedChecks.clear();
    if (show) displayedChecks = checked;
    labels.clear();
    people.clear();
    if (show) {
      for (auto &m : roster) {
        labels.push_back(m.first);
        string row = (checked.count(m.first) ? "[+] " : "") + m.first +
                     (m.first == hostName ? " (host)" : "") +
                     (m.first == name ? " (you)" : "");
        people.add(row.c_str());
      }
      people.show();
      people.resize(w - 207, 97, 200, h - 166 - (hosting ? 34 : 0));
    } else
      people.hide();
    if (show && hosting) {
      lockBtn.show();
      removeBtn.show();
      lockBtn.resize(w - 207, h - 98, 96, 29);
      removeBtn.resize(w - 107, h - 98, 100, 29);
    } else {
      lockBtn.hide();
      removeBtn.hide();
    }
    view.resize(7, 97, w - 14 - (show ? 206 : 0), h - 166);
    win.redraw();
  }
  string banner;
  Link *shown = nullptr;
  void identities() {
    Fl_Double_Window d(548, 360, "Wirelabs  /  Verify members");
    Fl_Box top(12, 6, 524, 25,
               "Share your code in person or over a separate trusted channel.");
    Fl_Output mine(12, 34, 424, 26);
    mine.textfont(FL_COURIER);
    mine.value(code(name).c_str());
    Fl_Button cp(442, 34, 94, 26, "Copy");
    Fl_Hold_Browser list(12, 69, 524, 164);
    Fl_Box help(12, 237, 524, 25,
                "Select a member and enter the code from their screen.");
    Fl_Input entry(12, 265, 394, 26);
    entry.textfont(FL_COURIER);
    Fl_Button confirm(412, 265, 124, 26, "Verify");
    Fl_Box result(12, 306, 400, 26,
                  "Verification lasts until you quit.");
    Fl_Button done(430, 306, 106, 26, "Close");
    d.end();
    d.set_modal();
    d.show();
    std::vector<string> rows;
    auto populate = [&] {
      list.clear();
      rows.clear();
      for (auto &m : roster)
        if (m.first != name) {
          rows.push_back(m.first);
          string row =
              m.first + (m.first == hostName && group ? "  (host)" : "") +
              (checked.count(m.first) ? "    Verified" : "    Unverified");
          list.add(row.c_str());
        }
      if (list.size())
        list.value(1);
    };
    populate();
    entry.take_focus();
    auto original = roster;
    while (d.shown() && state == Chat && original == roster) {
      Fl::wait();
      Fl_Widget *w;
      while ((w = Fl::readqueue())) {
        if (w == &done)
          d.hide();
        if (w == &cp)
          Fl::copy(mine.value(), mine.size(), 1);
        if (w == &confirm && list.value() > 0 && original == roster &&
            state == Chat) {
          int i = list.value();
          string u = rows.at(i - 1);
          if (verify(u, entry.value())) {
            result.copy_label(("Verified " + u).c_str());
            populate();
            list.value(i);
          } else
            result.label("Code mismatch. Check the selected member.");
          entry.value("");
        }
      }
    }
    d.hide();
  }
  std::vector<Net> nets;
  int last = -1;
  string old;
  void line(const string &who, const string &text) override {
    time_t now = time(NULL);
    char stamp[20];
    strftime(stamp, sizeof stamp, "%H:%M    ", localtime(&now));
    string prefix = who == "*"
                        ? "*  "
                        : who + (checked.count(who) ? " [verified]: " : ": ");
    if (who == name && who != "*")
      prefix = who + " [#" + std::to_string(serial) + " queued]: ";
    string tags = string(strlen(stamp), 'B') +
                  string(prefix.size(), who == name ? 'C' : 'D') +
                  string(text.size() + 1, 'A');
    styles.append(tags.c_str());
    history.append((string(stamp) + prefix + text + "\n").c_str());
    if (history.length() > 48000) {
      int cut = history.line_end(history.utf8_align(8000)) + 1;
      styles.remove(0, cut);
      history.remove(0, cut);
    }
    view.insert_position(history.length());
    view.show_insert_position();
  }
  void note(const string &text) {
    styles.text(string(text.size(), 'B').c_str());
    history.text(text.c_str());
  }
  void clear() override {
    for (int i = 0; i < history.length(); i++)
      *history.address(i) = 0;
    note("");
    msg.value("");
    target.value("");
  }
  void refresh() {
    auto l = request();
    sidebar();
    if (locked != bool(lockBtn.label()[0] == 'U'))
      lockBtn.label(locked ? "Unlock" : "Lock");
    if (state == Chat && group)
      side.show();
    else
      side.hide();
    if (state == Chat && ready()) {
      msg.activate();
      sendBtn.activate();
    } else {
      msg.deactivate();
      sendBtn.deactivate();
    }

    bool idle = state == Idle, live = state == Chat, ask = l && live;
    bool incoming = idle && l;
    if (incoming) {
      acceptDM.show(); declineDM.show(); members.hide();
    } else {
      acceptDM.hide(); declineDM.hide(); members.show();
    }
    if (idle || (hosting && group)) reserveBtn.activate(); else reserveBtn.deactivate();
    string text =
        incoming ? l->user + " (" + l->ip + ") wants a DM" :
        ask && live ? l->user + " (" + l->ip +
                          (strict ? ") - enter their code" : ") wants to join")
                    : status;
    if (live && !ask && !ready())
      text = changing ? "Updating group membership..." :
             group && !hosting && !checked.count(hostName) ? "Open Verify and check the host code before sending." :
             group ? "Verify all members to enable sending." :
             checked.count(other) ? "Waiting for the other person to verify you." :
             status.find("Identity changed") == 0 ? status : "Open Verify and compare codes to enable direct messages.";
    if (old != text) {
      old = text;
      info.copy_label(("  " + text).c_str());
    }
    string title =
        live
            ? (group ? "Group   /   " + std::to_string(roster.size()) + " of 15"
                     : other)
        : ask ? "Incoming request"
              : "Direct chat";
    if (live)
      title += "    |    Encrypted    |    " + std::to_string(checked.size()) +
               " verified";
    if (live && group)
      title += string("    |    MLS") + (locked ? "    |    Locked" : "") +
               (strict ? "    |    Strict" : "");
    if (banner != title) {
      banner = title;
      header.copy_label(("   " + title).c_str());
    }
    if (last == state && shown == l)
      return;
    bool change = last != state;
    shown = l;
    last = state;
    auto enable = [](Fl_Widget &w, bool yes) {
      if (yes)
        w.activate();
      else
        w.deactivate();
    };
    auto visible = [](Fl_Widget &w, bool yes) {
      if (yes)
        w.show();
      else
        w.hide();
    };
    enable(user, idle);
    enable(local, idle && nets.size() > 1);
    enable(target, idle && mode.value() != 1 && mode.value() != 3);
    bool pendingCode = state == Joining && group;
    visible(mode, !ask && !pendingCode);
    visible(copyCode, pendingCode);
    visible(proof, ask && strict);
    proof.value("");
    if (ask && strict) {
      proof.label("Code ");
      proof.take_focus();
    }
    if (pendingCode)
      note("Share your session code with the host over a trusted channel.\n" +
           fingerprint(name, identity));

    enable(mode, idle);
    visible(go, idle || ask);
    go.label(ask                                        ? "Accept"
             : (mode.value() == 1 || mode.value() == 3) ? "Host"
             : mode.value() == 2                        ? "Join"
                                                        : "Connect");
    visible(no, ask);
    visible(target, !ask);
    visible(hang, !idle && !ask);
    enable(msg, live && ready());
    enable(sendBtn, live && ready());
    enable(members, live);
    if (live && change) {
      note("");
      if (group && !hosting)
        event("Joined " + hostName + "’s group");
      msg.take_focus();
    }
    if (idle) {
      string hint =
          mode.value() == 3 ? "Verified host: enter a nickname, then check "
                              "each joining member’s code before accepting."
          : mode.value() == 1 ? "Enter a nickname and click Host. Share your "
                                "address with up to 14 other people."
          : mode.value() == 2
              ? "Enter your nickname and the host's IP:port, then click Join."
              : "Enter a nickname. Share your address or connect to another "
                "Wirelabs user.";
      hint += "\nBefore receiving a connection, click Invite and enter the joining IP.";
      hint += "\nCompare codes in Verify before sharing private messages.";
      if (net.ip == 0x7f000001)
        hint += "\nNo LAN adapter found. Local testing only.";
      note(hint);
      user.take_focus();
    }
  }
  void action(Fl_Widget *w) {
    if (w == &reserveBtn) {
      const char *addr = fl_input("Allow one connection from this LAN IPv4 address (90 seconds).");
      if (addr && !reserve(addr)) status = "Enter an IPv4 address on this LAN.";
    } else if (w == &acceptDM && state == Idle && shown && shown == request()) {
      approve(user.value());
    } else if (w == &declineDM && state == Idle && shown && shown == request()) {
      decline();
    } else if (w == &side) {
      expanded = !expanded;
      side.label(expanded ? "Hide members" : "Show members");
    } else if (w == &lockBtn)
      lockRoom();
    else if (w == &removeBtn && people.value() > 0 &&
             people.value() <= (int)labels.size())
      kick(labels[people.value() - 1]);
    else if (w == &copyCode) {
      auto v = fingerprint(name, identity);
      Fl::copy(v.c_str(), v.size(), 1);
    } else if (w == &members && state == Chat)
      identities();
    else if (w == &mode) {
      last = -1;
    } else if (w == &copy) {
      auto s = address();
      Fl::copy(s.c_str(), s.size(), 1);
    } else if (w == &local && state == Idle) {
      start(nets[local.value()]);
      last = -1;
    } else if (w == &no)
      decline();
    else if (w == &hang)
      stop();
    else if (w == &user) {
      if ((mode.value() == 1 || mode.value() == 3))
        go.take_focus();
      else
        target.take_focus();
    } else if (w == &go || w == &target) {
      if (hosting && group && request() && request() == shown) {
        approve(user.value(), proof.value());
        if (strict && request() && request() == shown) {
          proof.value("");
          proof.label("Retry ");
        }
      } else if (state == Idle) {
        if ((mode.value() == 1 || mode.value() == 3))
          host(user.value(), mode.value() == 3);
        else
          dial(target.value(), user.value(), mode.value() == 2);
      }
    } else if (state == Chat && (w == &sendBtn || w == &msg)) {
      if (say(msg.value()))
        msg.value("");

      msg.take_focus();
    }
    refresh();
  }
  static void timer(void *p) {
    auto a = (App *)p;
    a->tick();
    a->refresh();
    Fl::repeat_timeout(a->state == Idle && a->links.empty() ? .10 : .05, timer, p);
  }
  App() {
    win.end();
    win.resizable(view);
    win.size_range(700, 300);
    for (int i = 0; i < win.children(); i++) {
      auto w = win.child(i);
      w->labelsize(13);
      w->labelcolor(fl_rgb_color(42, 46, 51));
      w->selection_color(fl_rgb_color(64, 120, 181));
    }
    for (Fl_Button *b : {&reserveBtn, &acceptDM, &declineDM, &copy, &go, &no, &hang, &sendBtn, &members, &removeBtn,
                         &lockBtn, &side, &copyCode}) {
      b->box(FL_FREE_BOXTYPE);
      b->down_box((Fl_Boxtype)(FL_FREE_BOXTYPE + 1));
      b->color(fl_rgb_color(249, 249, 249), fl_rgb_color(217, 231, 246));
    }
    Fl_Boxtype field = (Fl_Boxtype)(FL_FREE_BOXTYPE + 1);
    for (Fl_Input *i : {&user, &target, &msg}) {
      i->box(field);
      i->textsize(14);
    }
    mode.add("Direct chat|Host group|Join group|Verified host");
    side.label("Hide members");
    people.box(field);
    people.textsize(13);
    people.color(FL_WHITE);
    people.format_char(0);
    proof.box(field);
    proof.maximum_size(32);
    proof.textsize(13);
    mode.value(0);
    mode.textsize(13);
    mode.box(field);
    mode.color(FL_WHITE);
    local.box(field);
    local.color(FL_WHITE);
    local.textsize(13);
    header.box(FL_FLAT_BOX);
    header.color(fl_rgb_color(224, 228, 233));
    header.labelfont(FL_HELVETICA_BOLD);
    for (Fl_Box *b : {&header, &info})
      b->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
    history.canUndo(0);
    styles.canUndo(0);
    view.box((Fl_Boxtype)(FL_FREE_BOXTYPE + 2));
    view.buffer(history);
    view.highlight_data(&styles, palette, 4, 0, nullptr, nullptr);
    view.wrap_mode(Fl_Text_Display::WRAP_AT_BOUNDS, 0);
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
    stop();
    view.buffer(nullptr);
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
  Fl::background(242, 243, 245);
  Fl::set_boxtype(FL_FREE_BOXTYPE, button, 1, 1, 2, 2);
  Fl::set_boxtype((Fl_Boxtype)(FL_FREE_BOXTYPE + 1), panel, 4, 1, 8, 2);
  Fl::set_boxtype((Fl_Boxtype)(FL_FREE_BOXTYPE + 2), panel, 10, 8, 20, 16);
  Fl::background2(255, 255, 255);
  Fl::set_color(FL_INACTIVE_COLOR, 95, 102, 110);
  if (sodium_init() < 0)
    return 2;
  App app;
  return Fl::run();
}
