// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mz_tape.c
//      Purpose :   Tapes : .mzf, .mzt and .m12
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A file is one or more programs. Each is a header of 128 bytes, then what it has :
//
//          00      What it is : 1 machine code, 2 or 5 BASIC, 3 or 4 data
//          01-11   Its name, which ends with a 0D
//          12 14 16    Its size, where it goes, and where it starts
//
//      On a tape, a bit is a wave that is high for 240us and low for 264, or 464 and 494 if it is a 1. A byte is a 1,
//      and then its 8 bits, the top one first. A header, and what follows it, are each :
//
//          Many 0s ; a mark, 40 1s and 40 0s for a header or 20 and 20, and a 1 ; the bytes ; how many 1s they had, 16 bits ; a 1 ;
//          256 0s ; the bytes and the count again ; a 1
//
//      The monitor's routines are changed to do a whole block at once (see MCHPatchROM). Programs with their own have the waves.
//
//      The motor is turned on and off by each rise of the 8255's bit C3. With a tape in, PLAY is always down.
//

#include <string.h>
#include <stdlib.h>
#include <strings.h>
#include "common_module.h"
#include "storage_module.h"
#include "mz_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define HEADER          (128)
#define MOST            (1024 * 1024)                                               // The biggest file
#define QUIET_FRAMES    (50)                                                        // After it is written, before it is saved

static uint8_t *tape = NULL;                                                        // The file
static int tapeSize = 0;
static char where[FS_MAXFILENAMESIZE+1] = "";
static bool isOnStorage = false,isChanged = false;
static int quiet = 0,parts = 1;                                                     // parts : files that are on it
static int block = 0;                                                               // Where the next is : a header, or what follows one
static bool isData = false;
static int isFast = 1;
static bool motor = false,isSensed = false;
static uint8_t outputs = 0;

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return malloc(size);
    #else
    return heap_caps_malloc(size,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
}

static inline int _Word(const uint8_t *p) { return p[0] | (p[1] << 8); }

/**
 * @return     How big the next block is, or 0 if there is none
 */
static int _Size(void) {
    if (tapeSize - block < (isData ? 1 : HEADER)) return 0;
    if (!isData) return HEADER;
    const int size = _Word(tape + block - HEADER + 0x12);
    return (size > tapeSize - block) ? tapeSize - block : size;
}

/**
 * @brief      The tape has ended. Some games are in several files, "Name (Loader)" and "Name (Program)", or "(Part 1)" and so on : if
 *             there is another after this one that is the same up to the bracket, it is put on the end.
 */
static bool _FindMore(void) {
    static char last[FS_MAXFILENAMESIZE+1];                                         // The last that was
    char directory[FS_MAXFILENAMESIZE+1],best[FS_MAXFILENAMESIZE+1] = "",path[FS_MAXFILENAMESIZE * 2 + 2];
    if (!isOnStorage || isChanged) return false;
    snprintf(directory,sizeof(directory),"%s",where);
    char *slash = strrchr(directory,'/');
    if (slash == NULL) return false;
    if (parts == 1) snprintf(last,sizeof(last),"%s",slash + 1);
    slash[(slash == directory) ? 1 : 0] = '\0';
    const char *bracket = strchr(last,'('),*dot = strrchr(last,'.');
    if (bracket == NULL || dot == NULL || parts > 8) return false;
    const int same = bracket - last + 1;
    const int32_t h = FSOpenDirectory(directory);
    if (h < 0) return false;
    FSOBJECTINFO info;
    int32_t e;
    while ((e = FSReadDirectory(h,&info)) == 0 || e == FSERR_BADNAME) {
        if (e != 0 || info.isDirectory || strncmp(info.name,last,same) != 0 || strstr(info.name,"[a") != NULL) continue;
        const char *type = strrchr(info.name,'.');
        if (type == NULL || (strcasecmp(type,".mzf") != 0 && strcasecmp(type,".mzt") != 0 && strcasecmp(type,".m12") != 0)) continue;
        if (strcmp(info.name,last) > 0 && (best[0] == '\0' || strcmp(info.name,best) < 0)) snprintf(best,sizeof(best),"%s",info.name);
    }
    FSCloseDirectory(h);
    if (best[0] == '\0') return false;
    snprintf(path,sizeof(path),"%s%s%s",directory,(directory[1] == '\0') ? "" : "/",best);
    snprintf(last,sizeof(last),"%s",best);
    const int32_t f = FSOpenMode(path,FSMODE_READ);
    if (f < 0) return false;
    const int32_t size = FSRead(f,tape + tapeSize,MOST - tapeSize);
    FSClose(f);
    if (size <= 0) return false;
    LOG("Then %s",best);
    block = tapeSize;isData = false;tapeSize += size;parts++;
    return true;
}

static void _Next(void) {
    block += _Size();isData = !isData;
    if (isData && _Size() == 0) isData = false;
}

// *******************************************************************************************
//
//                                         The waves
//
// *******************************************************************************************

typedef enum { PART_GAP,PART_MARK1,PART_MARK0,PART_ONE,PART_BYTES,PART_STOP,PART_BETWEEN,PART_AGAIN,PART_END } PART;

static int part = PART_GAP,left = 0;                                                // Of the block ; and waves that are left of this
static int bitAt = 0,ones = 0;                                                      // In the bytes, 9 for each
static bool isHigh = false,isStarted = false;
static int64_t changeAt = 0;                                                        // When the wave next changes

static void _BeginPart(int p) {
    part = p;bitAt = 0;
    static const uint16_t counts[PART_END + 1] = { 4000,40,40,1,0,1,256,0,1 };
    left = counts[p];
    if (isData && (p == PART_MARK1 || p == PART_MARK0)) left = 20;
    if (p == PART_BYTES || p == PART_AGAIN) left = (_Size() + 2) * 9;
    if (p == PART_BYTES) { ones = 0;for (int i = 0;i < _Size();i++) ones += __builtin_popcount(tape[block + i]); }
}

/**
 * @return     The next wave : 0, 1, or -1 if the tape has ended
 */
static int _NextWave(void) {
    if (!isStarted) { if (_Size() == 0 && !_FindMore()) return -1; isStarted = true;_BeginPart(PART_GAP); }
    while (left == 0) {
        if (part == PART_END) { _Next();isStarted = false;return (_Size() == 0 && !_FindMore()) ? -1 : 0; }
        _BeginPart(part + 1);
    }
    left--;
    if (part == PART_GAP || part == PART_MARK0 || part == PART_BETWEEN) return 0;
    if (part != PART_BYTES && part != PART_AGAIN) return 1;
    const int n = bitAt / 9,bit = bitAt % 9;
    bitAt++;
    if (bit == 0) return 1;
    const uint8_t d = (n < _Size()) ? tape[block + n] : (n == _Size()) ? ones >> 8 : ones;
    return (d >> (8 - bit)) & 1;
}

static bool KEEPINRAM(_Level)(int64_t now) {
    static int low = 0;
    if (!motor || tape == NULL) return true;
    while (now >= changeAt) {
        if (isHigh) { isHigh = false;changeAt += low;continue; }
        const int wave = _NextWave();
        if (wave < 0) { changeAt = now + MCH_CLOCK / 100;return false; }
        const int us = MCH_CLOCK / 10000;                                           // (In hundreds)
        low = (wave ? 494 : 264) * us / 100;
        changeAt += (wave ? 464 : 240) * us / 100;
        isHigh = true;
    }
    return isHigh;
}

// *******************************************************************************************
//
//                                    What is saved, as waves
//
// *******************************************************************************************

//
//      Each high part's length is a bit. A mark, then a 1, says that bytes follow. The first copy is used.
//
static int64_t roseAt = 0;
static int run1 = 0,run0 = 0;                                                       // 1s in a row, and then 0s
static bool isTaking = false,takesData = false;
static uint8_t *taken = NULL;
static int takenSize = 0,takenBits = 0,takenWanted = 0;

static void _Append(const uint8_t *data,int size) {
    if (tape == NULL || tapeSize + size > MOST) return;
    memcpy(tape + tapeSize,data,size);
    tapeSize += size;isChanged = true;quiet = 0;
}

static void _SavedBit(int bit) {
    if (isTaking) {
        const int n = takenBits++ % 9;                                              // (The first is its 1.)
        if (n > 0) taken[takenSize] = (taken[takenSize] << 1) | bit;
        if (n == 8 && ++takenSize == takenWanted) {
            isTaking = false;
            _Append(taken,takenSize);
            block = tapeSize;isData = false;isStarted = false;
        }
        return;
    }
    if (bit == 0) { if (run1 > 0) run0++; return; }
    const int marks = (run1 >= 36 && run1 <= 44 && run0 >= 36 && run0 <= 44) ? 40 : (run1 >= 17 && run1 <= 23 && run0 >= 17 && run0 <= 23) ? 20 : 0;
    if (run0 > 0) run1 = run0 = 0;
    run1++;
    if (marks == 0 || (marks == 20 && !takesData)) return;
    if (taken == NULL) taken = _Allocate(0x10000);
    if (taken == NULL) return;
    if (marks == 20) takenWanted = _Word(taken + 0x12); else takenWanted = HEADER;  // (The header is there still.)
    takesData = marks == 40;
    isTaking = takenWanted > 0;takenSize = takenBits = run1 = run0 = 0;
}

static void _Saved(uint8_t data,int64_t now) {
    if ((data & 2) && !(outputs & 2)) roseAt = now;
    if (!(data & 2) && (outputs & 2)) _SavedBit(now - roseAt > MCH_CLOCK / 1000 * 35 / 100);
}

// *******************************************************************************************
//
//                                     The 8255, and the monitor
//
// *******************************************************************************************

void TAPMotor(uint8_t data,int64_t now) {
    if ((data & 8) && !(outputs & 8) && tape != NULL) {
        motor = !motor;
        if (motor) { changeAt = now;isHigh = false;isStarted = false; }
    }
    if ((data ^ outputs) & 2) _Saved(data,now);
    outputs = data;
}

/**
 * @brief      The 8255's mode was set. Programs then set C3 as they start, when PLAY wouldn't be down yet, so that is no pulse.
 */
void TAPMode(void) { outputs |= 8; }

uint8_t KEEPINRAM(TAPRead)(int64_t now) { return (motor ? 0x10 : 0) | (_Level(now) ? 0x20 : 0); }
bool TAPIsTurning(void) { return motor && tape != NULL; }

int TAPTrap(int what,uint16_t at,int size) {
    if (tape == NULL) return 2;
    motor = false;isStarted = false;
    if (what >= 2) {                                                                // Written
        for (int i = 0;i < size;i++) { const uint8_t d = MCHPeek(at + i);_Append(&d,1); }
        block = tapeSize;isData = false;
        return 0;
    }
    if (what == 0 && isData) _Next();                                               // A header is wanted, so past the rest of the last
    if (what == 0 && _Size() == 0 && !_FindMore()) { block = 0;isData = false; }    // (From the start again)
    const int most = _Size();
    if (most == 0 || (what == 1) != isData) return 2;
    for (int i = 0;i < size && i < most;i++) MCHPoke(at + i,tape[block + i]);
    if (what == 1) MCHPatchProgram(at,size);
    _Next();
    return 0;
}

// *******************************************************************************************
//
//                                      Putting one in
//
// *******************************************************************************************

const char *TAPWhere(void) { return where; }
int TAPPosition(void) { return (tapeSize == 0) ? 0 : (int)((int64_t)block * 100 / tapeSize); }
void TAPRewind(void) { block = 0;isData = isStarted = false; }
void TAPReset(void) { motor = isTaking = false;outputs = 0;isStarted = false; }
void TAPSetFast(int on) { isFast = on;MCHPatchROM(isFast && tape != NULL); }
int TAPGetFast(void) { return isFast; }

bool TAPInsertData(const char *name,const uint8_t *data,int size) {
    TAPSave();
    if (size > MOST) return false;
    if (tape == NULL) tape = _Allocate(MOST);
    if (tape == NULL) return false;
    memcpy(tape,data,size);
    tapeSize = size;isOnStorage = isChanged = false;parts = 1;
    snprintf(where,sizeof(where),"%s",name);
    TAPReset();TAPRewind();
    MCHPatchROM(isFast);
    return true;
}

bool TAPInsert(const char *name) {
    TAPSave();
    if (name[0] == '\0') { free(tape);tape = NULL;tapeSize = 0;where[0] = '\0';TAPReset();TAPRewind();MCHPatchROM(false);return true; }
    char path[FS_MAXFILENAMESIZE+1];
    snprintf(path,sizeof(path),"%s",name);
    const int32_t h = FSOpenMode(path,FSMODE_READ);
    if (h < 0) return false;
    uint8_t *data = _Allocate(MOST);
    const int32_t size = (data == NULL) ? -1 : FSRead(h,data,MOST);
    FSClose(h);
    const bool ok = data != NULL && TAPInsertData(name,data,(size < 0) ? 0 : size);
    free(data);
    if (ok) isOnStorage = true;
    return ok;
}

void TAPSave(void) {
    if (!isChanged || !isOnStorage || tape == NULL || parts > 1) return;
    isChanged = false;
    const int32_t h = FSOpenMode(where,FSMODE_WRITE | FSMODE_CREATE);
    if (h < 0) { LOG("Can't write %s",where);return; }
    if (FSWrite(h,tape,tapeSize) != tapeSize) LOG("Can't write all of %s",where);
    FSClose(h);
}

void TAPUpdate(void) { if (isChanged && ++quiet >= QUIET_FRAMES) TAPSave(); }

const uint8_t *TAPFirst(int *size) {
    TAPRewind();
    if (tape == NULL || tapeSize < HEADER) return NULL;
    const uint8_t *first = tape;
    _Next();
    *size = HEADER + (isData ? _Size() : 0);
    if (isData) _Next();
    return first;
}
