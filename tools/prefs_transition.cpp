namespace recovery {
std::map<std::string,unsigned> store;
int attempts,reads,writes;
bool unavailable=true,reject;
struct Preferences {
 std::string space;
 bool begin(const char* name,bool){++attempts;if(unavailable)return false;space=name;return true;}
 unsigned getUInt(const char* key,unsigned){
   ++reads;assert(!space.empty());return store.at(space+key);
 }
 unsigned getUChar(const char* key,unsigned v){return getUInt(key,v);}
 float getFloat(const char* key,float){return getUInt(key,0);}
 unsigned putUInt(const char* key,unsigned v){
   ++writes;assert(!space.empty());if(reject)return 0;store.at(space+key)=v;return 4;
 }
 unsigned putUChar(const char* key,unsigned v){return putUInt(key,v)?1:0;}
 unsigned putFloat(const char* key,float v){return putUInt(key,unsigned(v));}
};
// PREFS
RetryPrefs prefs;
int cycle_min=-1,xmas=-1;
radioDancers::Style dancerDraft;
// UI
void cycle(int dir){
 switch(CYCLE){
 // CYCLE
 }
}
namespace games {
 RetryPrefs prefs;
 uint32_t score_hi;
 void score(uint32_t);
 // GAME
}
namespace level {
 enum class ToneSource{ToolTap};
 void Radio_Beep(ToneSource,int,int){}
 void levelAngles(float&x,float&y,bool&){x=1;y=2;}
 // LEVEL
}
void check(){
 auto original=nowMs;
 store={{"uistartup",5},{"uicycle",5},{"uixmas",2},{"uidancers",2},
        {"uisaver",saver::Config{}.encode()|1},{"uilockUI",0x1305},
        {"gamesrun_hi2",700},{"toolslvx",4},{"toolslvy",7}};
 auto saved=store;
 for(int i=0;i<10000;++i){
   SettingsUi_LoadSaver();startupTap(60);SettingsUi_SetHolidays(1);cycle(1);
   games::score(500);level::levelEnter();level::levelGesture(Gesture::Tap,0,0);
   ++nowMs;
 }
 assert(!prefs.ready && !games::prefs.ready && !level::tools_prefs.ready);
 assert(!reads && !writes && attempts==6 && store==saved);
 unavailable=false;
 SettingsUi_LoadSaver();games::score(500);level::levelEnter();
 assert(prefs.ready && games::score_hi==700 && level::zero_x==4 && level::zero_y==7);
 assert(startupOptions==5 && cycle_min==5 && xmasMode()==2 && saver::engine.config.enabled);
 assert(displayAccess::ui.options.encode()==0x1305 && dancerDraft==2 && radioDancers::selection.saved==2);
 reject=true;cycle(1);SettingsUi_SetHolidays(1);startupTap(60);games::score(800);
 level::levelGesture(Gesture::Tap,0,0);
 assert(store==saved && startupError && startupOptions==5 && cycle_min==5 && xmas==2);
 assert(games::score_hi==700 && level::zero_x==4 && !level::level_note_until);
 reject=false;
 tapDancers(PX0+5,10);tapDancers(PX0+5,146);assert(dancerDraft==2);
 tapDancers(PX0+5,10);tapDancers(PX0+240,146);navigate(0,false);
 assert(store.at("uistartup")==5 && store.at("uidancers")==0);
 auto edited=store;edited["uistartup"]=1;startupTap(60);assert(store==edited);
 prefs=RetryPrefs{};startupOptions=0;assert(SettingsUi_Startup()==1);
 nowMs=original;saver::engine.config={};displayAccess::ui={};radioDancers::selection={};
}
}
