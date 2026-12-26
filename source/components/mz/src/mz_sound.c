// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mz_sound.c
//      Purpose :   The sound : one square wave
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      What the 8253 is told is queued with its time. Core 1 makes the samples, a little behind. (The queue is from sam-coupe's
//      sam_sound.c.)
//

#include <stdlib.h>
#include "common_module.h"
#include "mz_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define EVENTS          (8192)                                                      // A power of 2
#define BEHIND_MS       (36)                                                        // More than a frame and a block
#define MOST_MS         (120)                                                       // Any more, and miss some out
#define LEVEL           (5000.0f)

typedef struct { uint32_t time,data;uint8_t what; } EVENT;

static EVENT *events;
static uint32_t in = 0,out = 0;
static uint32_t machineTime = 0;                                                    // How far the machine has got
static uint32_t playTime = 0;                                                       // How far the sound has
static float playPart = 0.0f;                                                       // and part of a T-state
static int rate = 48000;

static uint32_t count = 0;                                                          // 0 : it is level
static float level = 0.0f,left = 0.0f;                                              // left : T-states until it changes
static bool isHigh = false;

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

bool AUDInitialise(int sampleRate) {
    #ifdef RUNTIME
    events = malloc(sizeof(EVENT) * EVENTS);
    #else
    events = heap_caps_malloc(sizeof(EVENT) * EVENTS,MALLOC_CAP_SPIRAM);
    #endif
    rate = sampleRate;
    return events != NULL;
}

void KEEPINRAM(AUDWrite)(int what,uint32_t data,int64_t now) {
    if (events == NULL || in - GET(out) >= EVENTS) return;                          // (Full : it is running flat out.)
    events[in % EVENTS] = (EVENT){ (uint32_t)now,data,what };
    SET(in,in + 1);
}

void KEEPINRAM(AUDAdvance)(int64_t now) { SET(machineTime,(uint32_t)now); }

static void _Do(const EVENT *e) {
    if (e->what == SOUND_LEVEL) { count = 0;level = e->data * LEVEL / 2;return; }
    if (count == 0) { left = 0.0f;isHigh = false; }                                 // (A new note is from the next change.)
    count = e->data;
}

/**
 * @brief      Go on for some T-states.
 *
 * @return     The total of the level in each
 */
static float KEEPINRAM(_Run)(float cycles) {
    if (count == 0) return level * cycles;
    const float half = (float)count * 0.5f * MCH_CLOCK / mchTiming->soundClock;
    if (half < 4.0f) return LEVEL / 2 * cycles;                                     // Too high to hear
    float sum = 0.0f;
    while (cycles > 0.0f) {
        if (left <= 0.0f) { left += half;isHigh = !isHigh;continue; }
        const float n = (left < cycles) ? left : cycles;
        if (isHigh) sum += n * LEVEL;
        left -= n;cycles -= n;
    }
    return sum;
}

static float KEEPINRAM(_Sample)(uint32_t until) {
    float sum = 0.0f;
    const uint32_t from = playTime;
    while (out != GET(in)) {
        const EVENT *e = &events[out % EVENTS];
        if ((int32_t)(e->time - until) > 0) break;
        if ((int32_t)(e->time - playTime) > 0) { sum += _Run(e->time - playTime);playTime = e->time; }
        _Do(e);
        SET(out,out + 1);
    }
    if (until != playTime) sum += _Run(until - playTime);
    playTime = until;
    return (until == from) ? 0.0f : sum / (until - from);
}

void AUDFill(int16_t *stereo,int frames) {
    static float average = 0.0f,steady = 0.0f;
    const uint32_t now = GET(machineTime);
    const float usual = (float)MCH_CLOCK * BEHIND_MS / 1000;
    int32_t behind = (int32_t)(now - playTime);
    if (behind > MCH_CLOCK / 1000 * MOST_MS || behind < 0 || average == 0.0f) {     // Faster than real, or restarted
        playTime = now - (uint32_t)usual;
        while (out != GET(in) && (int32_t)(events[out % EVENTS].time - playTime) <= 0) { _Do(&events[out % EVENTS]);SET(out,out + 1); }
        behind = usual;average = usual;
    }
    average += ((float)behind - average) * 0.02f;
    float change = (average - usual) * (0.015f / (usual / 2));
    change = (change > 0.015f) ? 0.015f : (change < -0.015f) ? -0.015f : change;
    const float step = (float)MCH_CLOCK / rate * (1.0f + change);
    for (;frames > 0;frames--) {
        playPart += step;
        const uint32_t cycles = playPart;
        playPart -= cycles;
        const bool isRunning = (int32_t)(now - playTime) > (int32_t)cycles;         // (Stopped : the same goes on.)
        const float y = isRunning ? _Sample(playTime + cycles) : (count == 0) ? level : _Run(cycles) / cycles;
        steady += (y - steady) * 0.002f;                                            // Nothing below about 15Hz
        *stereo++ = (int16_t)(y - steady);*stereo++ = (int16_t)(y - steady);
    }
}
