// Host-only adapters for unchanged pinned Mesen timing methods.
// Non-phase graphics, APU, mapper, input and debug callbacks are inert.
#include <cstdint>
#include <cstring>
#include <cstdio>
#define DUMMYCPU
enum class CpuType { Nes };
enum class ConsoleRegion { Ntsc,Pal,Dendy };
enum class PpuModel { Ppu2C02 };
enum class MemoryOperationType { ExecOpCode };
enum class DebugEventType { BgColorChange,NesBreakOnPpuScrollGlitch };
enum class BreakSource { NesBreakOnExtOutputMode,NesBreakOnPpuScrollGlitch };
enum class EventType { StartFrame };
enum PSFlags { Reserved=32,Interrupt=4 };
struct Config { bool RestrictPpuAccessOnFirstFrame=true,DisableOamAddrBug=false,EnablePpu2006ScrollGlitch=false;int InputScanline=999; };
struct Settings { Config cfg;Config& GetNesConfig(){return cfg;} };
struct Emu {
 template<CpuType> void ProcessPpuCycle(){}
 template<CpuType> void AddDebugEvent(DebugEventType){}
 template<CpuType> void BreakIfDebugging(BreakSource){}
 void BreakIfDebugging(CpuType,BreakSource){}
 void ProcessEvent(EventType){}
};
struct Mem { uint8_t GetOpenBus(){return 0;} };
struct Input { void UpdateControlDevices(){} void UpdateInputState(){} };
class NesCpu;struct PhasePpu;
struct Console { NesCpu* cpu;PhasePpu* ppu;Settings settings;Mem memory;Input input;
 NesCpu* GetCpu(){return cpu;} PhasePpu* GetPpu(){return ppu;}
 Config& GetNesConfig(){return settings.cfg;} Mem* GetMemoryManager(){return &memory;}
 Input* GetControlManager(){return &input;} void ProcessCpuClock(){}
 ConsoleRegion GetRegion(){return ConsoleRegion::Ntsc;}
};
struct BaseNesPpu { bool _renderingEnabled=false;bool IsRenderingEnabled(); };
template<class T> struct NesPpu:BaseNesPpu {
 Console* _console;Emu* _emu;Settings* _settings;
 uint64_t _masterClock=0;int _masterClockDivider=4;
 int _cycle=340,_scanline=-1,_nmiScanline=241,_vblankEnd=260,_palSpriteEvalScanline=265;
 uint32_t _frameCount=1;ConsoleRegion _region=ConsoleRegion::Ntsc;
 bool _preventVblFlag=false,_needStateUpdate=false,_prevRenderingEnabled=false,_allowFullPpuAccess=false;
 struct { bool VerticalBlank=false,SpriteOverflow=false,Sprite0Hit=false; } _statusFlags;
 struct { bool VerticalWrite=false,LargeSprites=false,SecondaryPpu=false,NmiOnVerticalBlank=false;uint16_t SpritePatternAddr=0,BackgroundPatternAddr=0; } _control;
 struct { bool Grayscale=false,BackgroundMask=false,SpriteMask=false,BackgroundEnabled=false,SpritesEnabled=false,IntensifyBlue=false,IntensifyRed=false,IntensifyGreen=false; } _mask;
 uint16_t _tmpVideoRamAddr=0,_videoRamAddr=0,_updateVramAddr=0;
 int _updateVramAddrDelay=0,_ignoreVramRead=0;bool _needVideoRamIncrement=false;
 int _spriteRamAddr=0,_spriteCount=0,_spriteIndex=0,_spriteAddrH=0,_spriteAddrL=0,_oamCopybuffer=0,_lastUpdatedPixel=0;
 bool _hasSprite[256]{};uint8_t _secondarySpriteRam[32]{};uint64_t _lowBitShift=0,_highBitShift=0;
 struct {uint16_t TileAddr=0;} _tile;
 uint16_t buf[2]{},*_outputBuffers[2]{buf,buf+1},*_currentOutputBuffer=buf;
 void Exec();void Run(uint64_t);void ProcessScanlineImpl();void ProcessScanlineFirstCycle();void UpdateState();
 void BeginVBlank();void TriggerNmi();void SetControlRegister(uint8_t);void SetMaskRegister(uint8_t);void UpdateStatusFlag();
 PpuModel GetPpuModel(){return PpuModel::Ppu2C02;}
 void LoadTileInfo(){} void IncHorizontalScrolling(){} void IncVerticalScrolling(){} void ShiftTileRegisters(){}
 void ProcessSpriteEvaluation(){} void LoadSpriteTileInfo(){} void LoadExtraSprites(){}
 void ProcessOamCorruption(){} void SetOamCorruptionFlags(){} void UpdateMinimumDrawCycles(){} void UpdateGrayscaleAndIntensifyBits(){}
 void UpdateApuStatus(){} void SetBusAddress(uint16_t){} void SendFrame(){} void UpdateVideoRamAddr(){}
 void WriteSpriteRam(int,uint8_t){} uint8_t ReadSpriteRam(int){return 0;}
 uint8_t ReadVram(int){return 0;} int GetNameTableAddr(){return 0;} int GetAttributeAddr(){return 0;}
 void ProcessTmpAddrScrollGlitch(uint16_t,uint8_t,uint16_t){}
};
struct PhasePpu:NesPpu<PhasePpu>{void ProcessScanline(){ProcessScanlineImpl();}void DrawPixel(){}};
class NesCpu {
public:
 Console* _console;uint64_t _masterClock=12;uint8_t _startClockCount=6,_endClockCount=6,_ppuOffset=1;
 struct { bool NmiFlag=false;int IrqFlag=0;uint16_t PC=0;uint64_t CycleCount=0;uint8_t PS=0; } _state;
 bool _prevNeedNmi=false,_needNmi=false,_prevNmiFlag=false,_prevRunIrq=false,_runIrq=false;
 int _irqMask=255;static constexpr uint16_t NMIVector=0xfffa,IRQVector=0xfffe;
 void StartCpuCycle(bool);void EndCpuCycle(bool);void IRQ();
 void SetNmiFlag(){_state.NmiFlag=true;}void ClearNmiFlag(){_state.NmiFlag=false;}
 bool CheckFlag(int f){return _state.PS&f;}void SetFlags(int f){_state.PS|=f;}
 uint8_t PS(){return _state.PS;}uint16_t PC(){return _state.PC;}void SetPC(uint16_t v){_state.PC=v;}
 void Tick(bool read){StartCpuCycle(read);EndCpuCycle(read);}
 void DummyRead(){Tick(true);}void Push(uint8_t){Tick(false);}void Push(uint16_t){Tick(false);Tick(false);}
 uint16_t MemoryReadWord(uint16_t){Tick(true);Tick(true);return 0x8066;}
 void ProcessPendingDma(uint16_t,MemoryOperationType){}
};
#include "methods.inc"
static uint32_t u32(const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
static void put(uint8_t*p,uint32_t n,int bytes){for(int i=0;i<bytes;i++)p[i]=uint8_t(n>>(i*8));}
int main(){
 uint8_t packet[32];
 while(fread(packet,1,sizeof(packet),stdin)==sizeof(packet)){
  Console con{};Emu emu;NesCpu cpu;PhasePpu ppu;con.cpu=&cpu;con.ppu=&ppu;cpu._console=&con;ppu._console=&con;ppu._emu=&emu;ppu._settings=&con.settings;
  cpu._state.CycleCount=u32(packet);ppu._cycle=packet[4]|(packet[5]<<8);ppu._scanline=int16_t(packet[6]|(packet[7]<<8));ppu._frameCount=u32(packet+8);
  uint8_t control=packet[12],mask=packet[13],status=packet[26];
  ppu._control.NmiOnVerticalBlank=control&128;ppu._mask.BackgroundEnabled=mask&8;ppu._mask.SpritesEnabled=mask&16;
  ppu._statusFlags.VerticalBlank=packet[14];ppu._preventVblFlag=packet[15];ppu._prevRenderingEnabled=packet[16];ppu._renderingEnabled=packet[17];ppu._needStateUpdate=packet[18];
  cpu._state.NmiFlag=packet[19];cpu._prevNmiFlag=packet[20];cpu._needNmi=packet[21];cpu._prevNeedNmi=packet[22];
  ppu._allowFullPpuAccess=packet[25];uint8_t align=packet[23],ack=packet[24];
  uint16_t cycles=packet[27]|(packet[28]<<8);uint8_t op=packet[29],value=packet[30],result=0;
  cpu._ppuOffset=(4-align)%4;ppu._masterClock=((12-cpu._ppuOffset)/4)*4;
  if(op==4){
   if(!cpu._prevNeedNmi||ack)result=4;else cpu.IRQ();
  }else if(op>3||align>3||(!cycles&&op))result=2;
  else{
   for(unsigned n=0;n<cycles;n++){
    bool bus=n==cycles-1&&op;bool read=!bus||op==3;cpu.StartCpuCycle(read);
    if(bus){
     if(op==1){ppu.SetControlRegister(value);if(ppu._allowFullPpuAccess)control=value;}
     if(op==2){ppu.SetMaskRegister(value);if(ppu._allowFullPpuAccess)mask=value;}
     if(op==3){status=ppu._statusFlags.VerticalBlank?128:0;ppu.UpdateStatusFlag();}
    }
    cpu.EndCpuCycle(read);
   }
  }
  uint8_t out[30]{};out[0]=result;
  if(result){memcpy(out+1,packet,27);}else{
   put(out+1,uint32_t(cpu._state.CycleCount),4);put(out+5,ppu._cycle,2);put(out+7,uint16_t(ppu._scanline),2);put(out+9,ppu._frameCount,4);
   uint8_t f[]={control,mask,uint8_t(ppu._statusFlags.VerticalBlank),uint8_t(ppu._preventVblFlag),uint8_t(ppu._prevRenderingEnabled),uint8_t(ppu._renderingEnabled),uint8_t(ppu._needStateUpdate),
    uint8_t(cpu._state.NmiFlag),uint8_t(cpu._prevNmiFlag),uint8_t(cpu._needNmi),uint8_t(cpu._prevNeedNmi),align,0,uint8_t(ppu._allowFullPpuAccess),status};memcpy(out+13,f,sizeof(f));
  }
  out[28]=out[23];out[29]=out[27];fwrite(out,1,sizeof(out),stdout);fflush(stdout);
 }
}
