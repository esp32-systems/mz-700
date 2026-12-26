// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mz_timer.c
//      Purpose :   The 8253 : the sound, and the clock
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Counter 0 makes the sound. Counter 1 counts lines, and its output goes to counter 2, whose output is the Z80's interrupt.
//      The monitor has them count seconds, and then half a day.
//
//      Nothing is done until it is asked for : how far each has got is worked out from the time.
//

#include "common_module.h"
#include "mz_module.h"

typedef struct {
    int mode,access;                                                                // access : 1 low, 2 high, 3 both
    uint32_t reload,next;                                                           // Next : what is used when it next begins
    uint32_t count;                                                                 // Until it gets to 0
    bool isLoaded,isWaiting;                                                        // It has a count ; it is for the next tick
    bool isDone;                                                                    // Mode 0's output is high
    bool isHigh,wantsHigh;                                                          // The second byte is next : to read, and to write
    uint8_t low;
    int latched;                                                                    // -1, or what is to be read
} COUNTER;

static COUNTER counters[3];
static int64_t lastTick = 0;                                                        // Counter 1's, that has been done
static bool gate = false;

static inline int64_t _Ticks(int64_t now) { return now * 5 * mchTiming->lineTicks / mchTiming->line5; }

/**
 * @brief      Go on.
 *
 * @return     How often its output has fallen, for what it clocks (modes 2 and 3), or risen (mode 0)
 */
static uint32_t KEEPINRAM(_Advance)(COUNTER *c,uint32_t ticks) {
    if (!c->isLoaded || ticks == 0) return 0;
    if (c->isWaiting) { c->isWaiting = false;c->count = c->reload = c->next;c->isDone = false;ticks--; }
    if (c->mode != 2 && c->mode != 3) {                                             // Once
        if (ticks < c->count) { c->count -= ticks;return 0; }
        c->count = (c->count - ticks) & 0xFFFF;
        if (c->count == 0) c->count = 0x10000;                                      // (It goes on, from the top.)
        const bool was = c->isDone;
        c->isDone = true;
        return was ? 0 : 1;
    }
    uint32_t times = 0;
    while (ticks >= c->count) {
        ticks -= c->count;c->reload = c->next;c->count = c->reload;times++;
        if (ticks >= c->reload * 8) { const uint32_t n = ticks / c->reload;times += n;ticks -= n * c->reload; }
    }
    c->count -= ticks;
    return times;
}

static void KEEPINRAM(_Sync)(int64_t now) {
    const int64_t tick = _Ticks(now);
    if (tick <= lastTick) { if (tick < lastTick - 1000000) lastTick = tick;return; }
    const uint32_t times = _Advance(&counters[1],(uint32_t)(tick - lastTick));
    lastTick = tick;
    _Advance(&counters[2],times);
}

bool KEEPINRAM(PITInterrupt)(int64_t now) {
    _Sync(now);
    const COUNTER *c = &counters[2];
    if (!c->isLoaded || c->isWaiting) return false;
    return (c->mode == 2) ? c->count != 1 : (c->mode == 3) ? c->count > c->reload / 2 : c->isDone;
}

/**
 * @brief      Counter 0 is the sound's.
 */
static void _Sound(int64_t now) {
    const COUNTER *c = &counters[0];
    if (c->isLoaded && (c->mode == 2 || c->mode == 3) && gate) AUDWrite(SOUND_COUNT,c->next,now);
    else AUDWrite(SOUND_LEVEL,(c->mode == 0) ? 0 : 2,now);
}

void PITGate(bool on,int64_t now) { if (on != gate) { gate = on;_Sound(now); } }

void PITReset(void) {
    for (int i = 0;i < 3;i++) counters[i] = (COUNTER){ .mode = 3,.access = 3,.reload = 0x10000,.next = 0x10000,.count = 0x10000,.latched = -1 };
    gate = false;lastTick = _Ticks(MCHNow());
    _Sound(MCHNow());
}

static uint16_t _Now(int n,int64_t now) {
    COUNTER *c = &counters[n];
    if (n != 0) return c->count;
    const int64_t gone = now * mchTiming->soundClock / mchTiming->clock;            // (Its start isn't kept, as nothing looks.)
    return c->next - gone % c->next;
}

void PITWrite(int reg,uint8_t data,int64_t now) {
    _Sync(now);
    if (reg == 3) {
        const int n = data >> 6;
        if (n == 3) return;
        COUNTER *c = &counters[n];
        c->isHigh = false;
        if ((data & 0x30) == 0) { c->latched = _Now(n,now);return; }
        c->access = (data >> 4) & 3;c->mode = (data >> 1) & 7;c->wantsHigh = false;c->latched = -1;
        if (c->mode > 5) c->mode -= 4;
        c->isLoaded = c->isDone = false;
        if (n == 0) _Sound(now);
        return;
    }
    COUNTER *c = &counters[reg];
    if (c->access == 3 && !c->wantsHigh) { c->low = data;c->wantsHigh = true;return; }
    uint32_t value = (c->access == 1) ? data : (c->access == 2) ? data << 8 : c->low | (data << 8);
    c->wantsHigh = false;
    if (value == 0) value = 0x10000;
    c->next = value;
    if (!c->isLoaded || (c->mode != 2 && c->mode != 3)) { c->isLoaded = c->isWaiting = true;c->isDone = false; }
    if (reg == 0) _Sound(now);
}

uint8_t PITRead(int reg,int64_t now) {
    if (reg == 3) return 0xFF;
    _Sync(now);
    COUNTER *c = &counters[reg];
    const uint16_t value = (c->latched >= 0) ? c->latched : _Now(reg,now);
    if (c->access == 1 || (c->access == 3 && !c->isHigh)) {
        c->isHigh = c->access == 3;
        if (c->access == 1) c->latched = -1;
        return value;
    }
    c->isHigh = false;c->latched = -1;
    return value >> 8;
}
