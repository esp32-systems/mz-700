// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, gamepads, and typing by itself
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Esc        Turn it off and on
//

#include <stdlib.h>
#include <string.h>
#include "mz700.h"
#include "mz_module.h"
#include "usb_keycodes.h"
#include "storage_module.h"
#include "input.h"
#include "menu.h"

#define CTRL            (0x11)                                                      // Either
#define DEAD            (64)                                                        // A stick this near its middle is there

static volatile bool resetWanted = false,turboWanted = false;
static char *toType = NULL;
#define BASIC_FRAMES    (200)                                                       // BASIC is ready by now.

static bool startsTape = false;
static int waitFrames = 0;                                                          // BASIC is starting

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown || MENKey(code)) return;
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

void INPTypeWhenReady(const char *text) {
    free(toType);
    toType = strdup(text);
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    if (toType != NULL) *to = '\0';
}

void INPRestart(void) { free(toType);toType = NULL;startsTape = false;waitFrames = 0;MCHReset(); }
void INPStartTape(void) { INPRestart();startsTape = true; }

/**
 * @brief      Once the monitor has started : run the tape's first program. BASIC's need BASIC, which is a tape too.
 */
static void _Start(void) {
    int size;
    startsTape = false;
    const uint8_t *file = TAPFirst(&size);
    if (file == NULL) { LOG("There is nothing on the tape");return; }
    if (file[0] == 1) { MCHStart(file,size);return; }
    static const char *names[MCH_MODELS] = { "basic700.mzf","basic700j.mzf","basic80k.mzf","basic80a.mzf" };
    static uint8_t basic[128 + 0xC000];
    char name[FS_MAXFILENAMESIZE+1];
    #ifdef RUNTIME
    snprintf(name,sizeof(name),"/%s",names[MCHGetModel()]);
    #else
    snprintf(name,sizeof(name),"/mz700/%s",names[MCHGetModel()]);
    #endif
    const int32_t h = FSOpenMode(name,FSMODE_READ);
    const int32_t length = (h < 0) ? -1 : FSRead(h,basic,sizeof(basic));
    if (h >= 0) FSClose(h);
    if (length <= 128) { LOG("This is for BASIC, and there is no %s",name);return; }
    TAPRewind();
    MCHStart(basic,length);
    waitFrames = BASIC_FRAMES;
    INPTypeWhenReady("LOAD\\nRUN\\n");
}

void INPFrame(void) {
    if (!MCHIsReady()) return;
    if (startsTape) { _Start();return; }
    if (waitFrames > 0) { waitFrames--;return; }
    if (toType == NULL) return;
    KEYType(toType);
    free(toType);toType = NULL;
}

void INPUpdate(void) {
    for (int i = 0;i < 2;i++) {
        const HIDGAMEPAD *p = HIDReadGamepad(i);
        uint8_t bits = 0;
        if (p != NULL && p->connected) {
            const int x = (p->dx != 0) ? p->dx * 128 : p->lx,y = (p->dy != 0) ? p->dy * 128 : p->ly;
            bits = ((x < -DEAD) ? JOY_LEFT : 0) | ((x > DEAD) ? JOY_RIGHT : 0) | ((y < -DEAD) ? JOY_UP : 0) | ((y > DEAD) ? JOY_DOWN : 0) |
                   ((p->a || p->x) ? JOY_BUTTON : 0) | ((p->b || p->y) ? JOY_BUTTON2 : 0);
        }
        KEYSetJoystick(i,bits);
    }
    if (turboWanted) { turboWanted = false;MCHSetTurbo(!MCHGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
