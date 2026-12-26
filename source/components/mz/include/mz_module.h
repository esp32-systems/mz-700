// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mz_module.h
//      Purpose :   The Sharp MZ-700, and the MZ-80K and MZ-80A : a Z80, an 8255, an 8253 and characters
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "z80_module.h"
#include "roms_module.h"

#define MCH_SHOWN       (200)                                                       // Lines of picture
#define MCH_COLUMNS     (40)
#define MCH_MAX_SPEED   (16)
#define MCH_CHARACTERS  (3)

typedef enum { MZ_700,MZ_700J,MZ_80K,MZ_80A,MCH_MODELS } MCHMODEL;
typedef enum { ROM_700,ROM_700_FONT,ROM_700J,ROM_700J_FONT,ROM_80K,ROM_80K_FONT,ROM_80A,ROM_80A_FONT,MCH_ROMS } MCHROM;

typedef struct {
    const char *name;
    int clock;                                                                      // T-states a second
    int line5;                                                                      // T-states in a line, times 5
    int picture;                                                                    // and in its picture, which is first
    int lines;                                                                      // In a frame. The picture's 200 are first
    int soundClock,lineTicks;                                                       // The 8253's : counter 0's a second, and 1's a line
    bool hasColour;                                                                 // and banks
} MCHTIMING;

extern const MCHTIMING *mchTiming;                                                  // This one's
#define MCH_CLOCK       (mchTiming->clock)
#define MCH_FRAME_US    ((int)((int64_t)mchTiming->line5 * mchTiming->lines * 200000 / mchTiming->clock))

//
//      A line to be drawn : what the characters have there, and their colours.
//
typedef struct {
    uint8_t line;
    uint8_t pixels[MCH_COLUMNS];                                                    // Bit 7 is on the left.
    uint8_t colours[MCH_COLUMNS];                                                   // Bits 4-6 ink, 0-2 paper : green, red, blue. 8 is the MZ-80A's green
} MCHLINE;

typedef struct {
    uint64_t cycles,busy;                                                           // T-states, and microseconds
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} MCHSTATISTICS;

//      mz_machine.c
bool MCHInitialise(void);                                                           // false if there isn't enough memory
void MCHSetROMs(ROMFILE *roms);                                                     // In MCHROM's order, before MCHReset()
const char *MCHMissingROMs(void);                                                   // What it can't start without, or ""
const char *MCHModelName(int model);
bool MCHHasModel(int model);                                                        // Its ROMs are there
void MCHSetModel(int model);                                                        // From the next reset
int MCHGetModel(void);
int MCHModelNow(void);                                                              // What it is until it is restarted
void MCHSetPCG(int on);                                                             // From the next reset : a PCG-700
int MCHGetPCG(void);
void MCHSetCharacters(int which);                                                   // An MZ-700's, at once : 0 is the model's own, 1 European, 2 Japanese
int MCHGetCharacters(void);
bool MCHHasCharacters(int which);                                                   // Its ROM is there
void MCHReset(void);                                                                // Turn it off, and on
void MCHPressReset(void);                                                           // The button : memory is kept
void MCHSetTurbo(bool on);                                                          // The Z80 has all the time there is
bool MCHGetTurbo(void);
void MCHAdjustTurbo(int taken,int most);                                            // After a frame, microseconds
void MCHRunFrame(bool draw);
int64_t MCHClock(void);                                                             // T-states since the start
int64_t MCHNow(void);                                                               // and in the middle of an instruction
int MCHLineNow(void);
uint8_t MCHScreen(int a);                                                           // The characters, and from 800 their colours, whatever is at D000
uint8_t MCHPeek(uint16_t address);                                                  // As the Z80 sees it, but nothing happens
void MCHPoke(uint16_t address,uint8_t data);
void MCHPatchROM(bool isFast);                                                      // Loading by the monitor is done at once
void MCHPatchProgram(uint16_t at,int size);                                         // The same for a BASIC that has its own routines
bool MCHIsReady(void);                                                              // The monitor wants a key
bool MCHStart(const uint8_t *file,int size);                                        // A program that is in a .mzf : put it in memory, and run it
//      mz_run.c
bool MCHUpdate(void);                                                               // Run a frame, if it is time for one
void MCHSetSpeed(int times);                                                        // 0 is flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // Then pause
uint32_t MCHFramesLeft(void);
void MCHDrawNextFrame(void);
MCHSTATISTICS *MCHGetStatistics(void);
//      mz_video.c
bool VIDInitialise(void);
bool VIDReady(void);                                                                // The last frame has all been drawn
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of the next
void VIDLine(const MCHLINE *l);
//      mz_timer.c : the 8253
void PITReset(void);
void PITWrite(int reg,uint8_t data,int64_t now);
uint8_t PITRead(int reg,int64_t now);
void PITGate(bool on,int64_t now);                                                  // Counter 0's, which is the sound
bool PITInterrupt(int64_t now);                                                     // Counter 2's output
//      mz_sound.c
enum { SOUND_COUNT,SOUND_LEVEL };                                                   // Counter 0 divides by this ; or it stays at a level, 0-2
bool AUDInitialise(int sampleRate);
void AUDWrite(int what,uint32_t data,int64_t now);
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
//      mz_tape.c
bool TAPInsert(const char *name);                                                   // On the storage, or "" for none
bool TAPInsertData(const char *name,const uint8_t *data,int size);                  // Or one that has been read
const char *TAPWhere(void);
int TAPPosition(void);                                                              // Percent
void TAPRewind(void);
void TAPSetFast(int on);                                                            // Load at once, and run flat out while it turns
int TAPGetFast(void);
bool TAPIsTurning(void);
void TAPMotor(uint8_t portC,int64_t now);                                           // The 8255's outputs : the motor, and what is saved
void TAPMode(void);                                                                 // The 8255's mode was set
uint8_t TAPRead(int64_t now);                                                       // and its inputs, bits 4 and 5
int TAPTrap(int what,uint16_t at,int size);                                         // Read (0, 1) or write (2, 3) a header or data. 0, or 1 for an error, or 2 for BREAK
void TAPReset(void);
void TAPUpdate(void);                                                               // Each frame : saves it, when it is quiet
void TAPSave(void);
const uint8_t *TAPFirst(int *size);                                                 // Its first program, and move past it
//      mz_keyboard.c
enum { JOY_LEFT = 1,JOY_RIGHT = 2,JOY_UP = 4,JOY_DOWN = 8,JOY_BUTTON = 16,JOY_BUTTON2 = 32 };
#define KEY_LAYOUTS     (6)
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
void KEYSetJoystick(int n,uint8_t bits);                                            // From a gamepad : JOY_xxx
void KEYSetStick(int n,int x,int y);                                                // Where its stick is, -128 to 127
uint8_t KEYJoysticks(int blank);
void KEYHoldJoystick(int n,uint8_t bits);                                           // From control.py
void KEYSetPad(int layout);                                                         // Which keys it is
int KEYGetPad(void);
const char *KEYPadName(int layout);
uint8_t KEYRead(int row);                                                           // The eight keys, 0 for down
