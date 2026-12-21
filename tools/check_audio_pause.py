"""Compile the vendored pause and clear bodies with guarded host storage."""
from pathlib import Path
import os
import subprocess
import tempfile

base = Path(__file__).resolve().parents[1]/"libraries/ESP32-audioI2S/src"
audio = (base/"Audio.cpp").read_text(encoding="utf8")
ptr = (base/"psram_unique_ptr.hpp").read_text(encoding="utf8")
pause = audio.split("bool Audio::pauseResume()",1)[1].split("\n}",1)[0]
clear = ptr.split("void clear() {",1)[1].split("\n    }",1)[0]
sizes = "\n".join(line for line in audio.splitlines() if line.startswith(
    ("constexpr size_t m_outbuffSize ", "constexpr size_t m_samplesBuff48KSize ")))
alloc = "\n".join(line for line in audio.splitlines() if line.strip().startswith(
    ("m_outBuff.alloc(", "m_samplesBuff48K.alloc(")))
src = r"""
#include <cassert>
#include <cstdint>
#include <cstring>
#include <memory>

bool available=true,held=false;
bool take(){assert(!held);return held=available;}
#define xSemaphoreTake(...) take()
#define pdTRUE true
#define xSemaphoreGive(...) do {assert(held);held=false;} while(0)
enum {AUDIO_LOCALFILE=1,ST_WEBSTREAM,ST_WEBFILE};
struct Buffer {

  std::unique_ptr<uint8_t[]> mem;
  size_t allocated_size;
  void alloc(size_t n,const char* = nullptr){
    allocated_size=n;
    mem.reset(new uint8_t[2*n]);
    memset(mem.get(),0x55,2*n);
  }
  uint8_t *get(){return mem.get();}
  void clear(){ CLEAR }
  void verify(int value){
    for(size_t i=0;i<2*allocated_size;i++)
      assert(mem[i]==(i<allocated_size?value:0x55));
  }
} m_outBuff,m_samplesBuff48K;
bool m_f_running;
int m_dataMode,m_streamType,m_validSamples;
SIZES
bool pauseResume() PAUSE
}
int main(){
  m_dataMode=AUDIO_LOCALFILE;
  m_f_running=true;
  assert(pauseResume() && !m_f_running && !held);
  assert(pauseResume() && m_f_running && !held);
  for(int mode=1;mode<=3;mode++){
    m_dataMode=m_streamType=mode;
    m_validSamples=123;
    m_f_running=true;
    ALLOC
    assert(m_outBuff.allocated_size==16384 && m_samplesBuff48K.allocated_size==262144);
    auto *out=m_outBuff.get(), *samples=m_samplesBuff48K.get();
    available=false;
    assert(!pauseResume() && m_f_running && m_validSamples==123 && !held);
    m_outBuff.verify(0x55); m_samplesBuff48K.verify(0x55);
    available=true;
    for(int i=0;i<32;++i){
      memset(out,1,m_outBuff.allocated_size);
      memset(samples,1,m_samplesBuff48K.allocated_size);
      m_validSamples=123;
      assert(pauseResume() && !m_f_running && !m_validSamples && !held);
      m_outBuff.verify(0); m_samplesBuff48K.verify(0);
      assert(pauseResume() && m_f_running && !held);
      assert(out==m_outBuff.get() && samples==m_samplesBuff48K.get());
      m_outBuff.verify(0); m_samplesBuff48K.verify(0);
    }
  }
}
""".replace("CLEAR",clear).replace("SIZES",sizes).replace("PAUSE",pause).replace("ALLOC",alloc)

vc = sorted((Path(os.environ["ProgramFiles"])/"Microsoft Visual Studio").glob("*/*/VC/Tools/MSVC/*"))[-1]
kits = Path(os.environ["ProgramFiles(x86)"])/"Windows Kits/10"
sdk = sorted((kits/"Include").glob("10.*"))[-1]
lib = kits/"Lib"/sdk.name
with tempfile.TemporaryDirectory() as work:
    Path(work,"test.cpp").write_text(src, encoding="utf8")
    subprocess.run([vc/"bin/Hostx64/x64/cl.exe","/nologo","/utf-8","/EHsc","/std:c++17",
                    f"/I{vc}/include",f"/I{sdk}/ucrt",f"/I{sdk}/shared",f"/I{sdk}/um","test.cpp",
                    "kernel32.lib","/link",f"/LIBPATH:{vc}/lib/x64",f"/LIBPATH:{lib}/ucrt/x64",
                    f"/LIBPATH:{lib}/um/x64"],cwd=work,check=True)
    subprocess.run([Path(work,"test.exe")],cwd=work,check=True)
print("Audio pause bounds passed")
