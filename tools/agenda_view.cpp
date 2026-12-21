// Device time and transport stubs. Civil conversion uses UTC for this fixture.
#include <ctime>
static tm *gmtime_r(const time_t *s,tm *t){return gmtime_s(t,s)?nullptr:t;}
static tm *localtime_r(const time_t *s,tm *t){return gmtime_r(s,t);}
namespace settings { bool use24=true; bool h24(){return use24;} }
void mbedtls_platform_zeroize(void *p,size_t n){memset(p,0,n);}
bool Clock_Usable(){return true;}
time_t wall;
#define time(ptr) wall
namespace wifiui { void drawTitleKeys(const char *,int,const char *const *){} }
// VIEW
#undef time

extern uint16_t pixels[];
void agendaView(){
  agenda::Session book{};
  agenda::session=&book;
  book.listener=-1;
  book.ready=true;
  auto &b=book.store.current;
  auto render=[](const char *name){
    agenda::draw({2027,1,7});
    theme::decorate();
    if(!name)return;
    FILE *f=fopen((string("agenda-")+name+".raw").c_str(),"wb");
    CHECK(f && fwrite(pixels,640*172*2,1,f)==1);
    fclose(f);
  };
  theme::cur=theme::VFD;
  theme::apply();
  settings::turkish=false;
  wall=agenda::instant("2027-01-07T08:30");
  render("empty-en");
  CHECK(agenda::interval()==1000);
  b.count=3;
  b.rows[0]={"2027-01-07T08:30","Morning rehearsal at the concert hall"};
  b.rows[1]={"2027-01-07T14:15","Studio session"};
  b.rows[2]={"2027-01-09T12:00","Lunch"};
  now=UINT32_MAX-900;
  render("long-en");
  int excess=vfd::textWidth(b.rows[0].title,3)-592;
  CHECK(excess>0 && agenda::interval()==1000);
  now+=1999;
  CHECK(!agenda::titleOffset(now,excess));
  now+=401;
  CHECK(agenda::titleOffset(now,excess)==10 && agenda::interval()==80);
  now=agenda::started+2000+40*excess;
  render("end-en");
  CHECK(agenda::titleOffset(now,excess)==excess && agenda::interval()==1000);
  now+=2000;
  CHECK(!agenda::titleOffset(now,excess));
  agenda::gesture(Gesture::SwipeDown,0,0);
  agenda::gesture(Gesture::Tap,200,95);
  agenda::gesture(Gesture::SwipeUp,0,0); // no second advance before redraw
  render("multiple-en");
  CHECK(agenda::selection==1 && agenda::interval()==1000);
  agenda::gesture(Gesture::Tap,180,120);
  render(nullptr);
  agenda::gesture(Gesture::SwipeUp,0,0);
  CHECK(agenda::selection==2);
  agenda::gesture(Gesture::Tap,30,120);
  render(nullptr);
  agenda::gesture(Gesture::SwipeDown,0,0);
  theme::cur=theme::C64;
  theme::apply();
  settings::turkish=true;
  settings::use24=false;
  strcpy(b.rows[0].title,"Konser salonunda orkestra provasi 2027");
  strcpy(b.rows[1].title,"Radyo programi");
  render("long-tr");
  CHECK(!agenda::selection && agenda::started==now);
  auto replaceVisible=[&](agenda::Item row){
    b.rows[0]=row;
    ++b.generation;
    now+=2400;
    agenda::gesture(Gesture::SwipeUp,0,0);
    CHECK(!agenda::selection);
    render(nullptr);
    CHECK(agenda::started==now);
    now+=2400;
    render(nullptr);
    CHECK(agenda::started==now-2400);
  };
  auto original=b.rows[0];
  replaceVisible({"2027-01-07T08:30","New appointment title at the same time"});
  replaceVisible(b.rows[1]); // deletion shifts next row into slot zero
  replaceVisible(original); // insertion or reorder
  wall+=60;
  agenda::gesture(Gesture::SwipeUp,0,0);
  CHECK(!agenda::selection);
  render("multiple-tr");
  CHECK(agenda::selection==1);
  wall+=86400*4;
  render("past-tr");
  CHECK(agenda::interval()==1000);
  b.count=0;
  render("empty-tr");
  CHECK(book.store.open());
  auto press=[&](int x,int y=130){
    CHECK(editorDispatch::Apps_Gesture(Gesture::Tap,x,y));
    render(nullptr);
  };
  using agenda::View;
  auto &e=book.editor;
  press(320); CHECK(e.view==View::All);
  press(310); CHECK(e.view==View::Form);
  press(540); CHECK(e.error && !b.count);
  press(210); CHECK(e.view==View::Keys);
  auto swipe=[](Gesture g){return editorDispatch::Apps_Gesture(g,25,49);};
  press(25,49);
  CHECK(swipe(Gesture::SwipeRight) && swipe(Gesture::SwipeLeft));
  CHECK(swipe(Gesture::SwipeUp) && swipe(Gesture::SwipeDown));
  CHECK(e.view==View::Keys && !strcmp(e.input,"q"));
  press(150,150); press(80,50);
  press(590,150); CHECK(!strcmp(e.draft.title,"qW"));
  press(210); press(25,49); press(40,150);
  CHECK(!strcmp(e.draft.title,"qW"));
  strcpy(e.draft.when,"2028-01-31T23:59");
  press(245,72); press(480,72); press(600,72);
  CHECK(!strcmp(e.draft.when,"2028-02-29T00:00"));
  press(125,72); CHECK(!strcmp(e.draft.when,"2029-02-28T00:00"));
  failRename=true; press(530); CHECK(e.error && !b.count);
  CHECK(swipe(Gesture::SwipeLeft) && e.view==View::Form && !strcmp(e.draft.title,"qW"));
  failRename=false; press(530);
  CHECK(!swipe(Gesture::SwipeLeft));
  CHECK(e.view==View::All && b.count==1 && !strcmp(b.rows[0].title,"qW"));
  press(410); press(125,72); press(90);
  CHECK(!strcmp(b.rows[0].when,"2029-02-28T00:00"));
  press(410); press(125,72); press(530);
  agenda::Store reopened{};
  CHECK(reopened.open() && reopened.current.count==1);
  CHECK(!strcmp(reopened.current.rows[0].when,"2030-02-28T00:00"));
  press(310); press(210);
  for(int i=0;i<42;++i)press(25,49);
  CHECK(strlen(e.input)==38);
  press(590,150); press(530);
  CHECK(b.count==2 && !agenda::selection);
  press(410); press(360);
  CHECK(e.view==View::Confirm && swipe(Gesture::SwipeRight));
  press(70); CHECK(e.view==View::Form && b.count==2);
  press(360); failRename=true; press(530);
  CHECK(e.error && b.count==2);
  failRename=false;
  agenda::gesture(Gesture::Tap,530,130);
  agenda::gesture(Gesture::Tap,530,130);
  CHECK(b.count==1 && e.view==View::All);
  render(nullptr);
  CHECK(reopened.open() && reopened.current.count==1 && !strcmp(reopened.current.rows[0].title,"qW"));
  press(410); press(360);
  ++b.generation;
  press(530);
  CHECK(b.count==1 && e.view==View::All);
  press(410); press(360); press(530);
  CHECK(!b.count && reopened.open() && !reopened.current.count);
  agenda::session=nullptr;
  puts("Agenda production view, navigation and marquee passed.");
}
