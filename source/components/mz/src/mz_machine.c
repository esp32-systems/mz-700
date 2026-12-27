// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mz_machine.c
//      Purpose :   Memory, the 8255, and running a frame
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The Z80 is built in here, with its memory and ports. A 4K page that has nothing special is read through a pointer.
//
//          0000    The monitor. The MZ-700 can have RAM there, by a port, and the MZ-80A can swap it with C000.
//          1000    RAM, to CFFF
//          D000    The characters. The MZ-700 has their colours at D800, and the MZ-80K 1K that repeats.
//          E000    8255. E004 is the 8253, and E008 the sound's switch and some inputs
//          F000    Nothing here : it is a disk's ROM
//
//      An MZ-700 that uses the characters' memory while the picture is drawn waits for the end of the line.
//

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "mz_module.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define PAGE            (0x1000)
#define ROM_SIZE        (0x1000)
#define FONT_SIZE       (0x1000)
#define TURBO_MOST      (32)
#define VRAM            (0xD000)
#define DEVICES         (0xE000)
#define READY_FRAMES    (90)                                                        // The monitor has started by now.
#define PORT_READ       (0xF6)                                                      // Used by a changed BASIC
#define PORT_WRITE      (0xF7)
#define PORT_TRAP       (0xF8)                                                      // To FB : used by the changed monitor

//
//      A PAL MZ-700's crystal is 17.73447MHz, and a Japanese one's 14.31818MHz. The sound's clock is what makes the note tables in
//      their ROMs right : A is 1260, 1016 and 1137.
//
static const MCHTIMING timings[MCH_MODELS] = {
    { "MZ-700",             3546894,1136,128,312,1108404,1,true },
    { "MZ-700 (Japan)",     3579545,1140,128,262,894886,1,true },
    { "MZ-80K",             2000000,640,80,260,1000000,2,false },
    { "MZ-80A",             2000000,640,80,260,1000000,2,false }
};
const MCHTIMING *mchTiming = &timings[MZ_700];

static ROMFILE *roms = NULL;
static int model = MZ_700,nextModel = MZ_700;
static bool hasPCG = false,nextPCG = false;
static int characters = 0;                                                          // 0 is its own, and see _FontROM()
static uint8_t *ram,*rom,*font,*vram,*pcg,*nothing;                                 // 64K, 4K, 4K, 4K, 4K, and 4K of FF
static uint8_t *readPage[16],*writePage[16];                                        // NULL : _ReadOther() and _WriteOther() do it.
static const uint8_t *codePage[16];
static bool isLowRAM = false,isHighRAM = false,isLocked = false,isSwapped = false;  // The banks
static bool waitsNow = false;                                                       // The characters' memory waits
static int scroll = 0;                                                              // The MZ-80A's, and if it is reversed
static bool isReversed = false;
static uint8_t portA = 0,portC = 0;                                                 // The 8255's outputs
static uint8_t pcgData = 0,pcgLow = 0,pcgControl = 0x18;

static int64_t lineStart = 0,lineCount = 0;                                         // T-states, and lines, ever
static int lineLength = 227;
static uint32_t base = 0;                                                           // The time that the Z80 was started at, in the line
static int lineNow = 0,rate = 1;                                                    // rate : the Z80's T-states in each, with turbo
static bool turbo = false;
static int turboRate = 1;
static uint32_t framesOn = 0;                                                       // Since it was reset

static inline int KEEPINRAM(_Time)(void) { return (int)base + ((rate == 1) ? z80.elapsed : z80.elapsed / rate); } // In the line
int64_t KEEPINRAM(MCHNow)(void) { return lineStart + _Time(); }
int64_t MCHClock(void) { return lineStart; }
int MCHLineNow(void) { return lineNow; }

// *******************************************************************************************
//
//                                          Memory
//
// *******************************************************************************************

static void _SetPage(int page,uint8_t *read,uint8_t *write) {
    readPage[page] = read;writePage[page] = write;
    codePage[page] = (read != NULL) ? read : nothing;
}

static void KEEPINRAM(_Map)(void) {
    static uint8_t *nowhere = NULL;
    if (nowhere == NULL) nowhere = pcg + FONT_SIZE;
    const int low = isSwapped ? 0xC : 0;                                            // Which of these the monitor is at
    _SetPage(low,(mchTiming->hasColour && isLowRAM) ? ram : rom,mchTiming->hasColour ? ram : nowhere);
    for (int p = 1;p < 0xD;p++) if (p != low) _SetPage(p,ram + p * PAGE,ram + p * PAGE);
    if (isSwapped) _SetPage(0,ram + 0xC * PAGE,ram + 0xC * PAGE);
    if (isLocked) for (int p = 0xD;p < 0x10;p++) _SetPage(p,nothing,nowhere);
    else if (isHighRAM) for (int p = 0xD;p < 0x10;p++) _SetPage(p,ram + p * PAGE,ram + p * PAGE);
    else {
        _SetPage(0xD,mchTiming->hasColour ? vram : NULL,mchTiming->hasColour ? vram : NULL);
        _SetPage(0xE,NULL,NULL);
        _SetPage(0xF,nothing,nowhere);
    }
    waitsNow = mchTiming->hasColour && !isHighRAM && !isLocked && rate == 1;
}

static inline int _VRAMAddress(uint16_t a) { return a & ((model == MZ_80K) ? 0x3FF : 0x7FF); }
static inline bool _HasVRAM(uint16_t a) { return model == MZ_80K || !(a & 0x800); }    // (The MZ-80A has 2K, and then nothing.)
static inline bool _InPicture(int t) { return lineNow < MCH_SHOWN && t < mchTiming->picture; }

/**
 * @brief      How long the MZ-700 waits for the characters' memory. This is called before anything is used, so for the devices it keeps
 *             when that is : the Z80 only does it for ports.
 */
static inline __attribute__((always_inline)) uint32_t _Wait(uint32_t time,uint16_t a) {
    if (a < VRAM) return 0;
    if (a >= DEVICES) { z80.elapsed = time;return 0; }
    if (!waitsNow || lineNow >= MCH_SHOWN) return 0;
    const int t = base + time;
    return (t < mchTiming->picture) ? mchTiming->picture - t : 0;
}

// *******************************************************************************************
//
//                                         The devices
//
// *******************************************************************************************

static uint8_t _Inputs(int64_t now) {
    const bool flash = (portA & 0x80) && ((now * 3 / MCH_CLOCK) & 1);
    return (portC & 0x0F) | TAPRead(now) | (flash ? 0x40 : 0) | (lineNow < MCH_SHOWN ? 0x80 : 0); // (Bit 7 is low in the blanking.)
}

static uint8_t KEEPINRAM(_ReadDevice)(uint16_t a) {
    const int64_t now = MCHNow();
    if (model == MZ_80A) {
        if (a == 0xE00C) { isSwapped = true;_Map();z80.stop = true;return 0xFF; }
        if (a == 0xE010) { isSwapped = false;_Map();z80.stop = true;return 0xFF; }
        if (a == 0xE014 || a == 0xE015) { isReversed = a & 1;return 0xFF; }
        if ((a & 0xFF00) == 0xE200) { scroll = (a & 0xFF) * 8;return 0xFF; }
    }
    if (a >= 0xE010) return 0xFF;
    switch(a & 15) {
        case 0:             return portA;
        case 1:             return KEYRead(portA & 15);
        case 2:             return _Inputs(now);
        case 4: case 5: case 6: case 7:
                            return PITRead(a & 3,now);
        case 8: case 9: case 10: case 11:
            return (((now * 69 / MCH_CLOCK) & 1) ? 0x01 : 0) | (mchTiming->hasColour ? KEYJoysticks((lineNow < MCH_SHOWN) ? -1 : (lineNow - MCH_SHOWN) * mchTiming->line5 / 5 + _Time()) : 0x7E) | (_InPicture(_Time()) ? 0 : 0x80);
    }
    return 0xFF;
}

static void KEEPINRAM(_SetIRQ)(int64_t now) {
    Z80SetIRQ(PITInterrupt(now) && (!mchTiming->hasColour || (portC & 4)));         // (The MZ-80K's bit 2 is a light.)
}

static void _SetPortC(uint8_t data,int64_t now) {
    portC = data;
    TAPMotor(data,now);
    _SetIRQ(now);
}

/**
 * @brief      The PCG-700 : a character of the second half of each set can be drawn by a program.
 */
static void _WritePCG(int reg,uint8_t data) {
    if (reg == 0) pcgData = data;
    if (reg == 1) pcgLow = data;
    if (reg != 2) return;
    if (!(pcgControl & 0x10) && (data & 0x10)) {
        const int at = (pcgLow | ((data & 3) << 8)) + ((data & 4) ? 0xC00 : 0x400);
        pcg[at] = (data & 0x20) ? font[at] : pcgData;
    }
    pcgControl = data;
}

static void KEEPINRAM(_WriteDevice)(uint16_t a,uint8_t data) {
    const int64_t now = MCHNow();
    if (a >= 0xE010 && a <= 0xE012 && hasPCG) _WritePCG(a & 3,data);
    if (a >= 0xE010) return;
    switch(a & 15) {
        case 0:             portA = data;break;
        case 2:             _SetPortC(data,now);break;
        case 3:
            if (data & 0x80) { portA = 0;_SetPortC(0,now);TAPMode(); }              // Its mode, which clears them
            else _SetPortC((data & 1) ? portC | (1 << ((data >> 1) & 7)) : portC & ~(1 << ((data >> 1) & 7)),now);
            break;
        case 4: case 5: case 6: case 7:
                            PITWrite(a & 3,data,now);_SetIRQ(now);break;
        case 8: case 9: case 10: case 11:
                            PITGate(data & 1,now);break;
    }
}

static uint8_t KEEPINRAM(_ReadOther)(uint16_t a) { return ((a & 0xF000) != VRAM) ? _ReadDevice(a) : _HasVRAM(a) ? vram[_VRAMAddress(a)] : 0xFF; }
static void KEEPINRAM(_WriteOther)(uint16_t a,uint8_t data) {
    if ((a & 0xF000) == VRAM) { if (_HasVRAM(a)) vram[_VRAMAddress(a)] = data;return; }
    _WriteDevice(a,data);
}

uint8_t MCHScreen(int a) { return vram[a]; }
uint8_t MCHPeek(uint16_t a) { return (readPage[a >> 12] != NULL) ? readPage[a >> 12][a & 0xFFF] : ((a & 0xF000) == VRAM && _HasVRAM(a)) ? vram[_VRAMAddress(a)] : 0xFF; }
void MCHPoke(uint16_t a,uint8_t data) { if (writePage[a >> 12] != NULL) writePage[a >> 12][a & 0xFFF] = data; else _WriteOther(a,data); }

// *******************************************************************************************
//
//                            The ports : the MZ-700's banks, and the traps
//
// *******************************************************************************************

/**
 * @brief      The monitor's four tape routines, which are at the jumps at 0027, 002A, 0021 and 0024 : read a header and what follows
 *             it, and write them. Changed, each is OUT (F8+),A ; IN A,(F8) ; CP 1 ; CCF ; RET. The carry is set if it has failed, and A is why.
 */
void MCHPatchROM(bool isFast) {
    static const uint8_t jumps[4] = { 0x27,0x2A,0x21,0x24 };
    static const uint8_t start[4] = { 0xF3,0xD5,0xC5,0xE5 };                        // DI, and it keeps DE, BC and HL
    if (roms == NULL || roms[model * 2].data == NULL) return;
    memcpy(rom,roms[model * 2].data,ROM_SIZE);
    for (int i = 0;i < 4;i++) {
        const int at = rom[jumps[i] + 1] | (rom[jumps[i] + 2] << 8);
        if (!isFast || rom[jumps[i]] != 0xC3 || at >= ROM_SIZE - 8 || memcmp(rom + at,start,4) != 0) continue;
        const uint8_t code[8] = { 0xD3,PORT_TRAP + i,0xDB,PORT_TRAP,0xFE,1,0x3F,0xC9 };
        memcpy(rom + at,code,8);
        }
}

/**
 * @brief      BASICs have routines of their own, which are the same in all of them : A is CC for a header or 53 for data, HL is where, and
 *             BC how many. They are changed too, and one that checks a tape is made to say that it is right.
 */
void MCHPatchProgram(uint16_t at,int size) {
    static const uint8_t start[7] = { 0x3E,0xCC,0x18,0x02,0x3E,0x53,0xD5 };         // LD A,CC ; JR +2 ; LD A,53 ; PUSH DE
    static const uint8_t check[5] = { 0xD5,0x16,0xD2,0x1E,0x53 };                   // PUSH DE ; LD D,D2 ; LD E,53
    if (!TAPGetFast()) return;
    for (int i = 0;i < size - 16;i++) {
        int n = 0;
        while (n < 7 && MCHPeek(at + i + n) == start[n]) n++;
        if (n == 7) {
            const bool writes = MCHPeek(at + i + 8) == 0xD7 || MCHPeek(at + i + 9) == 0xD7;
            const uint8_t code[8] = { 0xD3,writes ? PORT_WRITE : PORT_READ,0xDB,PORT_TRAP,0xFE,1,0x3F,0xC9 };
            for (int b = 0;b < 8;b++) MCHPoke(at + i + 6 + b,code[b]);
        }
        n = 0;
        while (n < 5 && MCHPeek(at + i + n) == check[n]) n++;
        if (n == 5) { MCHPoke(at + i,0xAF);MCHPoke(at + i + 1,0xC9); }              // XOR A ; RET
    }
}

static uint8_t answer = 0;                                                          // Of the last : 0, or 1 for a bad one, or 2 for BREAK

static void _Trap(int port,uint8_t a) {
    if (port == PORT_READ || port == PORT_WRITE) answer = TAPTrap((port == PORT_WRITE ? 2 : 0) + (a == 0xCC ? 0 : 1),z80.hl.w,z80.bc.w);
    else if ((port & 1) == 0) answer = TAPTrap(port & 3,0x10F0,128);
    else answer = TAPTrap(port & 3,MCHPeek(0x1104) | (MCHPeek(0x1105) << 8),MCHPeek(0x1102) | (MCHPeek(0x1103) << 8));
}

static uint8_t KEEPINRAM(_In)(uint16_t port) { return ((port & 0xFF) == PORT_TRAP) ? answer : 0xFF; }

static void KEEPINRAM(_Out)(uint16_t port,uint8_t data) {
    const uint8_t low = port;
    if (low >= PORT_READ && low < PORT_TRAP + 4) { _Trap(low,data);return; }
    if (!mchTiming->hasColour || low < 0xE0 || low > 0xE6) return;
    switch(low) {
        case 0xE0:      isLowRAM = true;break;
        case 0xE1:      isHighRAM = true;break;
        case 0xE2:      isLowRAM = false;break;
        case 0xE3:      isHighRAM = false;break;
        case 0xE4:      isLowRAM = isHighRAM = isLocked = false;break;
        case 0xE5:      isLocked = true;break;
        case 0xE6:      isLocked = false;break;
    }
    _Map();
}

// *******************************************************************************************
//
//                                          The Z80
//
// *******************************************************************************************

static inline __attribute__((always_inline)) uint8_t _Read(uint16_t a) {
    const uint8_t *p = readPage[a >> 12];
    return __builtin_expect(p != NULL,1) ? p[a & 0xFFF] : _ReadOther(a);
}
static inline __attribute__((always_inline)) void _Write(uint16_t a,uint8_t d) {
    uint8_t *p = writePage[a >> 12];
    if (__builtin_expect(p != NULL,1)) p[a & 0xFFF] = d; else _WriteOther(a,d);
}

#define Z80_READ(a)         _Read(a)
#define Z80_FETCH(a)        (codePage[(uint16_t)(a) >> 12][(a) & 0xFFF])
#define Z80_M1(a)           Z80_FETCH(a)
#define Z80_WRITE(a,d)      _Write(a,d)
#define Z80_IN(p)           _In(p)
#define Z80_OUT(p,d)        _Out(p,d)
#define Z80_NEXTREG(r,d)    ((void)(d))                                             // (There is none.)
#define Z80_RETN()          { }
#define Z80_RETI()          { }
#define Z80_IM()            { }
#define Z80_ACKNOWLEDGE()   (0xFF)                                                  // Nothing drives the bus
#define Z80_TRAPS           (0)
#define Z80_PAGES(p)        (codePage[p] - (p) * PAGE)
#define Z80_PAGE_SHIFT      (12)
#define Z80_CONTEND(time,a) _Wait(time,a)
#define Z80_CONTEND_PORT(time,p) (0)
#include "z80_execute.h"

#ifdef CPU_DEBUGGER
int Z80Execute(int cycles) { return DBGExecute(cycles); }

static void _DebugInfo(int line,char *buffer) {
    if (line == 0) sprintf(buffer,"PG\t%s%s",isLowRAM ? "R" : isSwapped ? "S" : "M",isLocked ? "-" : isHighRAM ? "R" : "D");
    if (line == 1) sprintf(buffer,"LN\t%d",lineNow);
}
static void _DebugReset(void) { MCHPressReset(); }
#endif

// *******************************************************************************************
//
//                                    Reset, and a frame
//
// *******************************************************************************************

static uint8_t *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    uint8_t *p = heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    return (p != NULL) ? p : heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
}

bool MCHInitialise(void) {
    ram = _Allocate(0x10000);rom = _Allocate(ROM_SIZE);font = _Allocate(FONT_SIZE);vram = _Allocate(PAGE);
    pcg = _Allocate(FONT_SIZE + PAGE);nothing = _Allocate(PAGE);                    // (After the PCG's is where writes are lost.)
    if (ram == NULL || rom == NULL || font == NULL || vram == NULL || pcg == NULL || nothing == NULL) return false;
    memset(nothing,0xFF,PAGE);
    #ifdef CPU_DEBUGGER
    DBGSetMachine(MCHPeek,_DebugInfo,_DebugReset);
    #endif
    return VIDInitialise();
}

void MCHSetROMs(ROMFILE *files) { roms = files; }
const char *MCHModelName(int n) { return timings[n].name; }
bool MCHHasModel(int n) { return roms != NULL && roms[n * 2].data != NULL && roms[n * 2 + 1].data != NULL; }
int MCHModelNow(void) { return model; }
int MCHGetModel(void) { return nextModel; }
void MCHSetModel(int n) { if (n >= 0 && n < MCH_MODELS) nextModel = n; }
const char *MCHMissingROMs(void) { return MCHHasModel(nextModel) ? "" : roms[nextModel * 2 + (roms[nextModel * 2].data != NULL)].name; }
int MCHGetPCG(void) { return nextPCG; }
void MCHSetPCG(int on) { nextPCG = on; }
bool MCHIsReady(void) { return framesOn >= READY_FRAMES; }

/**
 * @return     which ROM the characters are in. The two MZ-700s can have each other's, as games are for one or the other.
 */
static int _FontROM(void) {
    if (model > MZ_700J || characters == 0 || !MCHHasCharacters(characters)) return model * 2 + 1;
    return (characters == 1) ? ROM_700_FONT : ROM_700J_FONT;
}

bool MCHHasCharacters(int which) { return which == 0 || (roms != NULL && roms[(which == 1) ? ROM_700_FONT : ROM_700J_FONT].data != NULL); }
int MCHGetCharacters(void) { return characters; }

/**
 * @brief      The characters. Some files have bit 0 on the left, and some bit 7 : the letter E shows which.
 */
static void _LoadFont(void) {
    const ROMFILE *f = &roms[_FontROM()];
    memset(font,0,FONT_SIZE);
    memcpy(font,f->data,(f->size > FONT_SIZE) ? FONT_SIZE : f->size);
    int left = 0;
    for (int i = 0;i < 7;i++) { const uint8_t d = font[5 * 8 + i];left += ((d & 0xC0) ? 1 : 0) - ((d & 0x03) ? 1 : 0); }
    if (left < 0) for (int i = 0;i < FONT_SIZE;i++) {
        uint8_t d = font[i],r = 0;
        for (int b = 0;b < 8;b++) if (d & (1 << b)) r |= 0x80 >> b;
        font[i] = r;
    }
    if (!hasPCG) memcpy(pcg,font,FONT_SIZE);                                        // (What a program has drawn is kept.)
}

void MCHSetCharacters(int which) {
    if (which < 0 || which >= MCH_CHARACTERS || which == characters) return;
    characters = which;
    if (framesOn == 0 || !MCHHasModel(model)) return;                               // It isn't on yet.
    _LoadFont();
    VIDRedraw();
}

void MCHPressReset(void) {
    isLowRAM = isHighRAM = isLocked = isSwapped = isReversed = false;
    portA = portC = 0;scroll = 0;pcgControl = 0x18;
    framesOn = 0;
    PITReset();
    TAPReset();
    _Map();
    Z80Reset();
    Z80SetIRQ(false);
}

void MCHReset(void) {
    if (model != nextModel) {                                                       // Its time is counted otherwise.
        model = nextModel;mchTiming = &timings[model];
        lineCount = lineStart * 5 / mchTiming->line5;
        if (lineCount * mchTiming->line5 / 5 < lineStart) lineCount++;
        lineStart = lineCount * mchTiming->line5 / 5;
    }
    hasPCG = nextPCG;
    memset(ram,0,0x10000);memset(vram,0,PAGE);
    _LoadFont();
    memcpy(pcg,font,FONT_SIZE);
    MCHPatchROM(TAPGetFast());
    MCHPressReset();
    VIDRedraw();
}

bool MCHStart(const uint8_t *file,int size) {
    if (size < 128) return false;
    const int length = file[0x12] | (file[0x13] << 8),to = file[0x14] | (file[0x15] << 8),start = file[0x16] | (file[0x17] << 8);
    for (int i = 0;i < 128;i++) MCHPoke(0x10F0 + i,file[i]);
    for (int i = 0;i < length && 128 + i < size;i++) MCHPoke(to + i,file[128 + i]);
    MCHPatchProgram(to,length);
    if (start < 0x1000) { isLowRAM = mchTiming->hasColour;_Map(); }                 // (The monitor wouldn't, but it can't have meant that.)
    z80.sp.w = 0x10F0;z80.pc = start;z80.halted = false;
    return true;
}

void MCHSetTurbo(bool on) { turbo = on;turboRate = 1; }
bool MCHGetTurbo(void) { return turbo; }

/**
 * @brief      After a frame : change turbo's speed for what is left of the time.
 *
 * @param[in]  taken  Microseconds that the frame took
 * @param[in]  most   What it can take
 */
void MCHAdjustTurbo(int taken,int most) {
    if (!turbo || taken <= 0) return;
    int better = turboRate * most / taken;
    if (better > turboRate + 1) better = turboRate + 1;                             // Slowly up, but straight down.
    turboRate = (better < 1) ? 1 : (better > TURBO_MOST) ? TURBO_MOST : better;
}

/**
 * @brief      What the picture has in this line.
 */
static void KEEPINRAM(_Draw)(void) {
    static MCHLINE job;
    const int row = lineNow >> 3,y = lineNow & 7;
    job.line = lineNow;
    if (mchTiming->hasColour) {
        const uint8_t *c = vram + row * MCH_COLUMNS,*a = c + 0x800;
        const uint8_t *shapes = (hasPCG && !(pcgControl & 8)) ? pcg : font;
        for (int x = 0;x < MCH_COLUMNS;x++) {
            job.pixels[x] = shapes[((a[x] & 0x80) << 4) | (c[x] << 3) | y];
            job.colours[x] = a[x] & 0x77;
        }
    } else {
        const int first = scroll + row * MCH_COLUMNS;
        for (int x = 0;x < MCH_COLUMNS;x++) job.pixels[x] = font[(vram[_VRAMAddress(first + x)] << 3) | y];
        if (isReversed) for (int x = 0;x < MCH_COLUMNS;x++) job.pixels[x] ^= 0xFF;
        memset(job.colours,(model == MZ_80A) ? 0x80 : 0x70,MCH_COLUMNS);
    }
    VIDLine(&job);
}

static void KEEPINRAM(_RunLine)(void) {
    lineLength = (int)((lineCount + 1) * mchTiming->line5 / 5 - lineStart);
    _SetIRQ(lineStart + base);
    while ((int)base < lineLength) {
        const int ran = Z80Execute((lineLength - (int)base) * rate);
        if (ran == 0) { base = lineLength;break; }                                  // (The debugger has it stopped, and it is being closed.)
        base += (rate == 1) ? ran : (ran + rate - 1) / rate;
        z80.elapsed = 0;
    }
    base -= lineLength;
    lineStart += lineLength;lineCount++;
    AUDAdvance(lineStart);
}

void KEEPINRAM(MCHRunFrame)(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    const uint64_t before = z80.totalCycles;
    rate = turbo ? turboRate : 1;
    _Map();
    KEYUpdate();TAPUpdate();
    for (lineNow = 0;lineNow < mchTiming->lines;lineNow++) {
        if (draw && lineNow < MCH_SHOWN) _Draw();
        _RunLine();
        #ifdef CPU_DEBUGGER
        if (!COMAppRunning()) break;
        #endif
    }
    lineNow = 0;framesOn++;
    MCHGetStatistics()->cycles += z80.totalCycles - before;
}
