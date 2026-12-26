// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mz_keyboard.c
//      Purpose :   The keyboards, gamepads, and typing by itself
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There are 10 rows of 8 keys, which are low when they are down. Four keyboards : the MZ-700's, the Japanese one's, the MZ-80K's and the MZ-80A's.
//
//      A key of the PC's gives the character that is on it, wherever the MZ has that. The rest are by name :
//
//          Home CLR (or HOME with Shift)   Delete DEL      Insert INST     Escape BREAK    Tab GRAPH       Caps Lock ALPHA (or SML/CAP)
//

#include <string.h>
#include "common_module.h"
#include "mz_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define S               (0x80)                                                      // With SHIFT
#define NO              (0xFF)                                                      // It hasn't got it.
#define K(row,bit)      ((row) * 8 + (bit))
#define QUIET           (10)                                                        // Frames
#define KEYBOARDS       (4)                                                         // The MZ-700's, the MZ-80K's, the MZ-80A's, the Japanese MZ-700's

//
//      What each key has on it, and with SHIFT : from row 0, and in each from bit 0. A space is nothing, and 1 is the space bar.
//
static const char plain[KEYBOARDS][10][9] = {
    { "\n:;     ","   ][@ZY","XWVUTSRQ","PONMLKJI","HGFEDCBA","87654321",".,90\1-^\\","/?      ","        ","        " },
    { "13579-  ","24680   ","QETUO=  ","WRYIP   ","ADGJL   ","SFHK;   ","ZCBM.   ","XVN,/   ","    \n   "," \1      " },
    { "        ","Z  AQW12","CXSDER34","BVFGTY56","\1NHJUI78","M,KLOP90","./;:@[-^","? ]\n  \\ ","        ","        " },
    { "\n:;  =  ","   )(@ZY","XWVUTSRQ","PONMLKJI","HGFEDCBA","87654321",".,90\1-+*","/?      ","        ","        " }
};
static const char shifted[KEYBOARDS][10][9] = {
    { " *+     ","   }{`  ","        ","        ","        ","('&%$#\"!","><)  =~|","        ","        ","        " },
    { "!#%')+  ","\"$&(    ","<_]@:*  ",">[\\?    ","        ","        ","        ","        ","        ","        " },
    { "        ","      !\"","      #$","      %&","      '("," <    )_","> +*`{=~","  }   | ","        ","        " },
    { "        ","        ","        ","        ","        ","['&%$#\"!","><]    \\","        ","        ","        " }
};

typedef enum { NAME_SHIFT,NAME_CTRL,NAME_BREAK,NAME_UP,NAME_DOWN,NAME_LEFT,NAME_RIGHT,NAME_HOME,NAME_DEL,NAME_INST,NAME_GRAPH,NAME_ALPHA,
               NAME_F1,NAME_F2,NAME_F3,NAME_F4,NAME_F5,NAMES } NAME;
static const uint8_t named[KEYBOARDS][NAMES] = {
    { K(8,0),K(8,6),K(8,7),K(7,5),K(7,4),K(7,2),K(7,3),K(7,6)|S,K(7,6),K(7,7),K(0,6),K(0,4),K(9,7),K(9,6),K(9,5),K(9,4),K(9,3) },
    { K(8,0),NO,K(9,3),K(9,2)|S,K(9,2),K(8,3)|S,K(8,3),K(9,0),K(8,1),K(8,1)|S,NO,K(6,5),NO,NO,NO,NO,NO },
    { K(0,0),K(0,7),K(0,7)|S,K(7,4),K(7,4)|S,K(7,5)|S,K(7,5),K(7,7),K(1,2),K(1,2)|S,K(0,1),NO,NO,NO,NO,NO,NO },
    { K(8,0),K(8,6),K(8,7),K(7,5),K(7,4),K(7,2),K(7,3),K(7,6)|S,K(7,6),K(7,7),K(0,6),K(0,4),K(9,7),K(9,6),K(9,5),K(9,4),K(9,3) }
};
static const struct { uint8_t key,name; } nameMap[] = {
    { KEY_LEFTCTRL,NAME_CTRL },{ KEY_RIGHTCTRL,NAME_CTRL },{ KEY_ESC,NAME_BREAK },{ KEY_UP,NAME_UP },{ KEY_DOWN,NAME_DOWN },
    { KEY_LEFT,NAME_LEFT },{ KEY_RIGHT,NAME_RIGHT },{ KEY_HOME,NAME_HOME },{ KEY_BACKSPACE,NAME_DEL },{ KEY_DELETE,NAME_DEL },
    { KEY_INSERT,NAME_INST },{ KEY_TAB,NAME_GRAPH },{ KEY_CAPSLOCK,NAME_ALPHA },
    { KEY_F1,NAME_F1 },{ KEY_F2,NAME_F2 },{ KEY_F3,NAME_F3 },{ KEY_F4,NAME_F4 },{ KEY_F5,NAME_F5 }
};

//
//      The numeric keypad, which only the MZ-80A has. On the others it is the digits.
//
static const uint8_t pad80A[] = { K(8,2),K(8,3),K(9,2),K(8,4),K(8,5),K(9,4),K(8,6),K(8,7),K(9,6),K(8,0) }; // 1 to 9, then 0

static uint8_t rows[16];                                                            // What is down
static uint8_t pads[2],held[2];
static bool isShift;

static inline int _Keyboard(void) {
    static const uint8_t which[MCH_MODELS] = { 0,3,1,2 };                           // In MCHMODEL's order
    return which[MCHModelNow()];
}

/**
 * @return     The key for a character, with S if it needs SHIFT, or -1
 */
static int _Find(char c) {
    const int k = _Keyboard();
    if (c == ' ') c = '\x01'; else if (c >= 'a' && c <= 'z') c -= 32;
    if (c == '\0') return -1;
    for (int i = 0;i < 80;i++) if (plain[k][i >> 3][i & 7] == c) return i;
    for (int i = 0;i < 80;i++) if (shifted[k][i >> 3][i & 7] == c) return i | S;
    return -1;
}

static void _Press(int key) { rows[(key & 0x7F) >> 3] |= 1 << (key & 7); }

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

#define LAYOUT_JOYSTICKS (KEY_LAYOUTS - 1)
#define STICK_FIRST     (300)                                                       // T-states that a joystick's bits are low : this, and
#define STICK_STEP      (28)                                                        // each of 256
#define DOWN_FRAMES     (5)
#define KEY_FRAMES      (10)
#define LINE_FRAMES     (20)                                                        // After CR, for it to be done

static char typing[2048];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing

void KEYType(const char *text) {
    strncpy(typing,text,sizeof(typing) - 1);
    typeAt = typeFrame = 0;
}
bool KEYIsTyping(void) { return typeAt >= 0; }

static int _Typed(void) {
    if (typeAt < 0) return -1;
    const char c = typing[typeAt];
    if (c == '\0') { typeAt = -1;return -1; }
    const int code = (typeFrame < DOWN_FRAMES) ? _Find(c) : -1;
    if (++typeFrame >= ((c == '\n') ? LINE_FRAMES : KEY_FRAMES)) { typeFrame = 0;typeAt++; }
    return code;
}

// *******************************************************************************************
//
//                                 The gamepad, which is keys
//
// *******************************************************************************************

static int layout = 0;
static const struct { const char *name;char keys[6]; } layouts[KEY_LAYOUTS] = {     // Left, right, up, down, then the two buttons
    { "Cursor keys",{ '\x02','\x03','\x04','\x05',' ','\n' } },
    { "4 6 8 2",{ '4','6','8','2',' ','5' } },
    { "A D W S",{ 'A','D','W','S',' ','\n' } },
    { "Z X Q A",{ 'Z','X','Q','A',' ','\n' } },
    { "Z / Q A",{ 'Z','/','Q','A',' ','\n' } },
    { "MZ-700 joysticks",{ 0 } }                                                    // Not keys
};
static int8_t sticks[2][2];                                                         // Across and down

void KEYSetPad(int n) { if (n >= 0 && n < KEY_LAYOUTS) layout = n; }
int KEYGetPad(void) { return layout; }
const char *KEYPadName(int n) { return layouts[n].name; }
void KEYSetJoystick(int n,uint8_t bits) { pads[n] = bits; }
void KEYHoldJoystick(int n,uint8_t bits) { held[n] = bits; }
void KEYSetStick(int n,int x,int y) { sticks[n][0] = (x < -128) ? -128 : (x > 127) ? 127 : x;sticks[n][1] = (y < -128) ? -128 : (y > 127) ? 127 : y; }

/**
 * @brief      What $E008's bits 1 to 4 are, from the two joysticks (MZ-1X03).
 *
 * @param[in]  blank  T-states since the vertical blanking began, or -1 in the picture
 *
 *     Each stick has two bits : across, and down. In the picture they are its two buttons, low if pressed. As the
 *     blanking begins they go low, for as long as the stick is far to the right, or down : BASIC's JOY counts to 255.
 */
uint8_t KEEPINRAM(KEYJoysticks)(int blank) {
    if (layout != LAYOUT_JOYSTICKS) return 0x1E;
    uint8_t result = 0;
    for (int i = 0;i < 4;i++) {
        const uint8_t bits = pads[i >> 1] | held[i >> 1];
        bool isHigh = (bits & ((i & 1) ? JOY_BUTTON2 : JOY_BUTTON)) == 0;
        if (blank >= 0) {
            const uint8_t hold = held[i >> 1] >> ((i & 1) ? 2 : 0);                 // From control.py : left and right, or up and down
            const int at = (hold & 1) ? 0 : (hold & 2) ? 255 : sticks[i >> 1][i & 1] + 128;
            isHigh = blank > STICK_FIRST + at * STICK_STEP;
        }
        if (isHigh) result |= 2 << i;
    }
    return result;
}

static void _Name(int name) {
    const uint8_t key = named[_Keyboard()][name];
    if (key == NO) return;
    _Press(key);
    if (key & S) isShift = true;
}

static void _Joysticks(void) {
    if (layout == LAYOUT_JOYSTICKS) return;
    static const uint8_t cursors[4] = { NAME_LEFT,NAME_RIGHT,NAME_UP,NAME_DOWN };
    const uint8_t bits = pads[0] | pads[1] | held[0] | held[1];
    for (int i = 0;i < 6;i++) if (bits & (1 << i)) {
        const char c = layouts[layout].keys[i];
        if (c >= 2 && c <= 5) _Name(cursors[c - 2]); else _Press(_Find(c));
    }
}

// *******************************************************************************************
//
//                                      What is pressed
//
// *******************************************************************************************

void KEYUpdate(void) {
    static const char unshifted[] = "1234567890\n    -=[]\\#;'`,./";                 // From KEY_1. Enter to Tab are by name, and the space bar
    static const char withShift[] = "!@#$%^&*()\n    _+{}|~:\"~<>?";
    const bool wasShift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    isShift = wasShift;
    memset(rows,0,sizeof(rows));
    for (int i = 0;i < 26;i++) if (KBDIsUSBKeyDown(KEY_A + i)) _Press(_Find('A' + i));
    if (KBDIsUSBKeyDown(KEY_SPACE)) _Press(_Find(' '));
    if (KBDIsUSBKeyDown(KEY_ENTER) || KBDIsUSBKeyDown(KEY_KPENTER)) _Press(_Find('\n'));
    for (int i = 0;i < (int)sizeof(unshifted) - 1;i++) {
        if ((i >= 10 && i < 15) || !KBDIsUSBKeyDown(KEY_1 + i)) continue;
        const int code = _Find(wasShift ? withShift[i] : unshifted[i]);
        if (code < 0) { const int own = _Find(unshifted[i]);if (own >= 0) _Press(own);continue; } // (It hasn't that : the key itself)
        _Press(code);isShift = (code & S) != 0;
    }
    for (int i = 0;i < 10;i++) if (KBDIsUSBKeyDown(KEY_KP1 + i)) _Press(_Keyboard() == 2 ? pad80A[i] : _Find((i == 9) ? '0' : '1' + i));
    for (unsigned i = 0;i < sizeof(nameMap) / sizeof(nameMap[0]);i++) if (KBDIsUSBKeyDown(nameMap[i].key)) _Name(nameMap[i].name);
    _Joysticks();
    static int quiet = 0;                                                           // It doesn't look while it uses a tape.
    quiet = TAPIsTurning() ? 0 : quiet + 1;
    const int typed = (quiet < QUIET && typeFrame == 0) ? -1 : _Typed();            // (Not in the middle of a key.)
    if (typed >= 0) { _Press(typed);isShift |= (typed & S) != 0; }
    static bool wasDown = false;                                                    // SHIFT goes down, or up, a frame before the key does,
    if (isShift != wasDown) memset(rows,0,sizeof(rows));                            // as the rows are read one after another.
    wasDown = isShift;
    if (isShift) _Press(named[_Keyboard()][NAME_SHIFT]);
}

uint8_t KEEPINRAM(KEYRead)(int row) { return (row < 10) ? ~rows[row] : 0xFF; }
