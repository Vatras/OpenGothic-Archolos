#include "ui/stxt.h"

#include <cstdlib>

static void check(bool result) {
  if(!result)
    std::abort();
  }

int main() {
  using namespace Stxt;
  auto doc = parse("\xEF\xBB\xBF/* example\r\n\r\n[music=theme]\r\n[card=4000]\r\n"
                   "[font=title]Title[font\\]\r\nBody\r\n\r\n[card\\]\r\n"
                   "[background=land]\n\n[format=left]\n[card=1500]\n[image=logo]\n[card\\]\n"
                   "[format\\]\n[columns=3]\n[font=small]\nOne\nTwo\nThree\nFour\n[font\\]\n"
                   "[columns\\]\n[background=clear]\nEnd\n[music\\]\n[space=page]\n"
                   "[track=cue]\n[card=2000]\nFinal\n[card\\]");
  check(doc.size()==4);
  check(doc[0].duration==4000 && doc[0].lines.size()==3);
  check(doc[0].lines[0].kind==Kind::Music && doc[0].lines[0].value=="theme");
  check(doc[0].lines[1].value=="Title" && doc[0].lines[1].font=="title");
  check(doc[0].lines[2].font.empty() && doc[0].lines[2].value=="Body");
  check(doc[1].duration==1500 && doc[1].lines.size()==2);
  check(doc[1].lines[0].kind==Kind::Background && doc[1].lines[0].value=="land");
  check(doc[1].lines[1].kind==Kind::Image && doc[1].lines[1].left);
  const auto& roll = doc[2];
  check(roll.duration==0 && roll.lines.size()==8);
  check(roll.lines[3].columns==3 && !roll.lines[3].left && roll.lines[3].font=="small");
  check(roll.lines[5].columns==1 && roll.lines[5].font.empty());
  check(roll.lines[6].kind==Kind::Music && roll.lines[6].value.empty());
  check(roll.lines[7].kind==Kind::Space && roll.lines[7].value=="page");
  check(doc[3].duration==2000 && doc[3].lines[0].kind==Kind::Track);

  check(parse("/* comment\n\n[card\\]\n").empty());
  auto bad = parse("[columns=0]\n[card=99999999999999999]\n[broken");
  check(bad.size()==1 && bad[0].duration==4000 && bad[0].lines.size()==1);
  check(bad[0].lines[0].columns==1 && bad[0].lines[0].value=="[broken");
  check(fontBytes("\xC5\x81\xC4\x84\xC5\x9A")=="\xA3\xA5\x8C");
  check(fontBytes("\xC3\x98\xC4\xB1")=="Oi");
  check(fontBytes("\xC5")=="\xC5");
  check(fontBytes("\xE2\x82\xAC")=="\x80");
  check(fontBytes("\xF0\x9F\x8C\x8C")=="?");
  }
