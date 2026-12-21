"""Phase A only. Run from repository root with an output directory argument."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from saver_fixture import png

out = Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=True)
g = Path("firmware/src/boards/touch349/gadget")


def part(file, start="", end=""):
    s = re.sub(r"^#(?:include|pragma).*", "", (g/file).read_text(encoding="utf8"), flags=re.M)
    a = s.index(start)
    return s[a:s.index(end, a) if end else None]


fixture = Path("tools/saver_contracts.cpp").read_text().split("uint32_t esp_random")[0]
fixture = fixture.replace("} prefs;", "void begin(const char*,bool){} void end(){} };")
fixture = fixture.replace("using std::string::string;", """
  using std::string::string;
  void toUpperCase(){for(auto &c:*this)c=toupper(c);}
  String substring(int i,int n){return substr(i,n-i);}
""")
src = "\n".join([
    fixture, part("Vfd.h"), part("VfdFont.h"), part("Vfd.cpp"),
    "namespace px {", part("Px.h","constexpr uint16_t rgb","\n"),
    part("Px.h","enum class Theme","\n"), "void setTheme(Theme) {} }",
    part("Theme.h","namespace theme","Id fromName"), "}",
    part("Theme.cpp","namespace theme","void begin("),
    part("Theme.cpp","Id current()", "Id fromName("), part("Theme.cpp","void decorate()", "#endif"),
    """
    enum class RadioState {Off,Playing,Connecting,Failed};
    RadioState Radio_State(){return RadioState::Playing;}
    struct RadioBeat {bool on; int bpm,count; float phase;};
    RadioBeat beat{true,116,8,0.42f};
    RadioBeat Radio_Beat(){return beat;}
    constexpr int RADIO_BANDS=14,RADIO_TRACE=128;
    void Radio_Levels(uint8_t *v){uint8_t a[]={5,7,9,6,4,5,8,7,3,4,6,4,3,2}; memcpy(v,a,14);}
    void Radio_Vu(float&,float&){}
    void Radio_Trace(int8_t*){}
    namespace settings {
      struct Group{String key;};
      Group group(int i){const char *a[]={"POP","ROCK","JAZZ","DANCE","CHILL","NEWS","MIX"};return {a[i]};}
      int stationCount(){return 24;} int groupCount(){return 7;}
    }
    """,
    part("RadioFace.h","","void RadioFace_Command"),
    part("RadioFace.cpp","","void RadioFace_Command"), "#endif",
    """
    String Radio_Title(){return "Night Drive - Afterglow";}
    String two(int){return "08";}
    String hhmm(int){return "21:45";}
    void drawVolumeBar(int,int){}
    void screen(){
      int now=0,st=7,volume_shown_ms=0,VOLUME_SHOW_MS=0;
      auto rs=Radio_State();
      struct {String name;int group;} s{"NEON FM",3};
      String gname=settings::group(s.group).key;
    """,
    part("Gadget.cpp",'  clear();\n  text(("CH "',"// The sky over"),
    """
    """, Path("tools/radio_proposals.h").read_text(), """
    uint16_t pixels[W*H], reference[W*H];
    int main(){
      vfd::begin(pixels); theme::apply();
      const char *names[]={"classic.raw","male.raw","female.raw","slay.raw","cat.raw"};
      for(int d=0;d<5;d++){
        if(d){
          Cells g;
          proposal(g,d,0);
          for(int y=0;y<CH;y++){
            poses[STEP_A][y]=0;
            for(int x=0;x<CW;x++) if(g.v[y][x]) poses[STEP_A][y]|=1u<<x;
          }
        }
        screen();
        if(!d) memcpy(reference,pixels,sizeof pixels);
        int lit=0,changed=0;
        for(auto &row:cells.v) for(auto v:row) lit+=!!v;
        for(int i=0;i<W*H;i++) if(reference[i]!=pixels[i]){
          assert(i%W>=342 && i%W<=420 && i/W>=27 && i/W<=123);
          changed++;
        }
        assert(lit && (!d || changed));
        printf("%s %d lit cells, %d changed pixels\\n",names[d],lit,changed);
        auto f=fopen(names[d],"wb"); assert(f && fwrite(pixels,sizeof pixels,1,f)==1); fclose(f);
      }
    }
    """
])
vc = sorted((Path(os.environ["ProgramFiles"])/"Microsoft Visual Studio").glob("*/*/VC/Tools/MSVC/*"))[-1]
kits = Path(os.environ["ProgramFiles(x86)"])/"Windows Kits/10"
sdk = sorted((kits/"Include").glob("10.*"))[-1]
lib = kits/"Lib"/sdk.name
with tempfile.TemporaryDirectory() as work:
    Path(work,"test.cpp").write_text(src, encoding="utf8")
    subprocess.run([vc/"bin/Hostx64/x64/cl.exe","/nologo","/utf-8","/EHsc","/std:c++17","/DBOARD_TOUCH349",
                    f"/I{vc}/include",f"/I{sdk}/ucrt",f"/I{sdk}/shared",f"/I{sdk}/um","test.cpp",
                    "kernel32.lib","/link",f"/LIBPATH:{vc}/lib/x64",f"/LIBPATH:{lib}/ucrt/x64",
                    f"/LIBPATH:{lib}/um/x64"],cwd=work,check=True)
    subprocess.run([Path(work,"test.exe")],cwd=work,check=True)
    for path in Path(work).glob("*.raw"):
        png(out/(path.stem+".png"),path.read_bytes())
