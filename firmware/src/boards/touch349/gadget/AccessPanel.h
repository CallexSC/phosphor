#pragma once
#include "DisplayAccess.h"
#include "Vfd.h"
#include "Settings.h"

namespace displayAccess {
inline void label(const char *s, int center, int y, int pitch, const vfd::Ink &ink)
{
  vfd::text(s,center-vfd::textWidth(s,pitch)/2,y,pitch,ink);
}

inline void lockPanel(const char *name, const char *clock, const char *date, int battery,
                      bool online, uint32_t now)
{
  using namespace vfd;
  clear();
  clip(19,5,220,63);
  text(name,22,12,textWidth(name,2)>192 ? 1 : 2,LIT_INK);
  text(date,22,38,2,DIM_INK);
  noClip();
  label(clock,320,18,textWidth(clock,4)>204 ? 3 : 4,HOT_INK);
  char status[32];
  snprintf(status,sizeof status,L("BAT %d%%","PİL %%%d"),battery);
  label(battery<0 ? L("BAT --","PİL --") : status,535,12,2,LIT_INK);
  label(online ? L("ONLINE","ÇEVRİMİÇİ") : L("OFFLINE","ÇEVRİMDIŞI"),535,38,2,DIM_INK);

  int dx = ui.position(now);
  frame(18,66,604,72,DIM);
  frame(21,69,598,66,GHOST);
  for (int i=0;i<dx;i+=8) rect(26+i,75,5,54,LIT);
  clip(126+dx,70,617,134);
  label(L("SWIPE TO UNLOCK","KİLİDİ AÇMAK İÇİN KAYDIR"),365,90,3,LIT_INK);
  noClip();
  frame(26+dx,74,96,56,LIT);
  for (int i=0;i<3;++i) {
    auto color = dx || int(now/240%3)==i ? HOT : DIM;
    for (int y=-16;y<=16;++y)
      rect(36+dx+i*26+(16-abs(y)),102+y,9,1,color);
  }
  if (ui.options.button)
    label(L("OR DOUBLE-CLICK BOOT","VEYA BOOT'A İKİ KEZ BASIN"),320,146,2,DIM_INK);
}

inline void brightness(int pct)
{
  using namespace vfd;
  clear();
  text(L("BRIGHTNESS","PARLAKLIK"),34,21,3,LIT_INK);
  char value[8];
  snprintf(value,sizeof value,L("%d%%","%%%d"),pct);
  label(value,381,21,3,HOT_INK);
  frame(476,10,140,51,LIT);
  label(L("DONE","TAMAM"),546,24,3,LIT_INK);
  frame(23,76,594,70,DIM);
  for (int i=0;i<57;++i) rect(36+i*10,88,7,46,i*100 < pct*57 ? LIT : GHOST);
}

inline void settingsPanel(bool error)
{
  using namespace vfd;
  const auto &o = ui.options;
  unsigned seconds = delays[o.delayIndex];
  char duration[18];
  snprintf(duration,sizeof duration,seconds<60 ? L("%u SEC","%u SN") : L("%u MIN","%u DK"),
           seconds<60 ? seconds : seconds/60);
  const char *names[] = {L("UNLOCK","KİLİT AÇ"), L("AUTO-LOCK","OTO KİLİT"),
                         L("DELAY","SÜRE"), L("BOOT UNLOCK","BOOT İLE AÇ")};
  const char *on = L("ON","AÇIK"), *off = L("OFF","KAPALI");
  const char *values[] = {L("SWIPE","KAYDIR"),o.automatic ? on : off,duration,o.button ? on : off};
  for (int i=0;i<4;++i) {
    int y = 12+i*39;
    text(names[i],226,y,2,DIM_INK);
    if (i) frame(454,y-8,168,34,DIM);
    label(values[i],538,y,2,i ? HOT_INK : LIT_INK);
  }
  if (error) text(L("SAVE FAILED","KAYIT HATASI"),226,152,1,HOT_INK);
}
} // namespace displayAccess
