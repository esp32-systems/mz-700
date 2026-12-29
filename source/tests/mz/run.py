# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Check the memory, the picture, the timer, the sound, the keyboards and tapes.
#       Date :      26th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py      The first part needs no ROMs : it makes a monitor that does the tests, and
#                           characters that are numbers from a formula. So GitHub can run it. The second
#                           part, tapes and keyboards, is only done if build/roms/sharp-mz700 has the ROMs.
#
# *******************************************************************************************
# *******************************************************************************************

import os,shutil,struct,subprocess,sys,tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM = os.path.join(HERE,"../../../build/mz700")
ROMS = os.path.join(HERE,"../../../build/roms/sharp-mz700")
MODELS = { "700":"mz700","700j":"mz700j","80k":"mz80k","80a":"mz80a" }
LINES = { "700":(3546894,227.2,312),"700j":(3579545,228,262),"80k":(2000000,128,260),"80a":(2000000,128,260) }
SOUND = { "700":1108404,"700j":894886,"80k":1000000,"80a":1000000 }
RESULTS = 0x2000
wrong = 0

def Check(name,ok,why = ""):
    global wrong
    wrong += not ok
    print("{0:<44} {1} {2}".format(name,"ok" if ok else "WRONG","" if ok else why))

def Run(storage,model,frames,*options):
    dump,shot,sound = [ os.path.join(storage,n) for n in ("dump","shot","sound") ]
    subprocess.run([PROGRAM,"-storage",storage,"-headless","-speed","0","-model",model,"-frames",str(frames),"-dump",dump,"-screenshot",shot,"-samples",sound,*options],
                   check = True,stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
    data = open(shot,"rb").read()
    return open(dump,"rb").read(),data[data.index(b"255\n") + 4:],open(sound,"rb").read()

#
#       A few instructions of the Z80.
#
def LDA(n):         return [ 0x3E,n ]
def STORE(a):       return [ 0x32,a & 0xFF,a >> 8 ]
def LOAD(a):        return [ 0x3A,a & 0xFF,a >> 8 ]
def OUT(p):         return [ 0xD3,p ]
def POKE(a,n):      return LDA(n) + STORE(a)
def KEEP(n):        return STORE(RESULTS + n)
def COPY(a,n):      return LOAD(a) + KEEP(n)

#
#       What this monitor does. Its interrupt counts, at RESULTS + 16.
#
def Monitor(model):
    colour = model.startswith("700")
    code = [ 0x31,0x00,0x1F,0xED,0x56 ]                                         # LD SP,1F00 ; IM 1
    code += POKE(0xE003,0x8A) + POKE(0xE003,5)                                  # The 8255, and its counter 2 can interrupt
    code += [ 0x21,0,0xD0,0x7D,0x77,0x23,0x7C,0xFE,0xD4 if model == "80k" else 0xD8,0x20,0xF8 ] # Characters are their addresses
    if colour:
        code += [ 0x21,0,0xD8,0x7D,0xEE,0x5A,0x77,0x23,0x7C,0xFE,0xE0,0x20,0xF6 ] # and colours those, but for 5A
        code += [ 0x21,0,0x00,0x36,0xA5 ] + OUT(0xE0) + LOAD(0) + KEEP(0) + OUT(0xE2) + LOAD(0) + KEEP(1) # RAM is beneath the ROM (this is at 1000 up)
        code += OUT(0xE1) + POKE(0xD000,0x77) + COPY(0xD000,2) + OUT(0xE3) + COPY(0xD000,3) + OUT(0xE1) + COPY(0xD000,4)
        code += OUT(0xE5) + COPY(0xD000,5) + OUT(0xE6) + COPY(0xD000,6) + OUT(0xE4) + COPY(0xD001,7)
    code += POKE(0xE007,0x36) + POKE(0xE004,0xE8) + POKE(0xE004,3) + POKE(0xE008,1) # Counter 0 : 1000, which is heard
    code += POKE(0xE007,0x74) + POKE(0xE005,100) + POKE(0xE005,0)               # Counter 1 : every 100
    code += POKE(0xE007,0xB0) + POKE(0xE006,49) + POKE(0xE006,0)                # Counter 2 : 49, then it interrupts
    code += [ 0xFB,0x18,0xFE ]                                                  # EI ; JR here
    rom = bytearray(0x1000)
    rom[0:9] = [ 0x21,0x80,0,0x11,0,0x10,0x01,len(code) & 0xFF,len(code) >> 8 ]
    rom[9:14] = [ 0xED,0xB0,0xC3,0x00,0x10 ]                                    # Copy it to 1000, and go there
    rom[0x80:0x80 + len(code)] = code
    interrupt = [ 0xF5,0xE5 ] + POKE(0xE007,0xB0) + POKE(0xE006,49) + POKE(0xE006,0) + [ 0x2A,0x10,0x20,0x23,0x22,0x10,0x20,0xE1,0xF1,0xFB,0xC9 ]
    rom[0x38:0x38 + len(interrupt)] = interrupt
    return bytes(rom)

def Shape(n): return ((n * 73) ^ (n >> 3) ^ (n >> 7)) & 0xFF

def NoROMs(work):
    os.makedirs(os.path.join(work,"systems/roms/sharp-mz700"))
    font = bytearray(Shape(n) for n in range(0x1000))
    font[5 * 8:5 * 8 + 8] = bytes([ 0x7E,0x40,0x40,0x78,0x40,0x40,0x7E,0 ])         # E, which says which side is the left
    for model,name in MODELS.items():
        open(os.path.join(work,"systems/roms/sharp-mz700",name + ".rom"),"wb").write(Monitor(model))
        open(os.path.join(work,"systems/roms/sharp-mz700",name + "-font.rom"),"wb").write(font if model.startswith("700") else font[:0x800])
    for model in MODELS:
        frames = 300
        dump,picture,sound = Run(work,model,frames)
        if model.startswith("700"):
            Check(model + " : its banks",dump[RESULTS:RESULTS + 8] == bytes([ 0xA5,0x21,0x77,0,0x77,0xFF,0x77,1 ]),dump[RESULTS:RESULTS + 8].hex())
        bad = 0
        for y in range(200):
            for x in range(320):
                at = (y >> 3) * 40 + (x >> 3)
                colour = (at & 0xFF) ^ 0x5A if model.startswith("700") else 0x70
                bit = font[((colour & 0x80) << 4) | ((at & 0xFF) << 3) | (y & 7)] >> (7 - (x & 7)) & 1
                c = (colour >> 4 if bit else colour) & 7
                rgb = bytes([ 255 * (c >> 1 & 1),255 * (c >> 2 & 1),255 * (c & 1) ])
                got = picture[((60 + y * 3) * 1280 + 160 + x * 3) * 3:][:3]
                if model == "80a": rgb,got = bool(c),got[1] > 128
                bad += got != rgb
        Check(model + " : the picture","-" and bad == 0,"{0} pixels".format(bad))
        clock,line,lines = LINES[model]
        ticks = 1000000 / 64 if model.startswith("700") else 31250
        second = line * lines * frames / clock                                  # Counter 1's clock is the line's, or twice it
        ticks = (clock / line) * (1 if model.startswith("700") else 2)
        count,want = dump[RESULTS + 16] | (dump[RESULTS + 17] << 8),second * ticks / 100 / 50
        Check(model + " : interrupts",abs(count - want) < 3,"{0}, not {1:.1f}".format(count,want))
        left = struct.unpack("<{0}h".format(len(sound) // 2),sound)[::2][48000:]
        ups = [ i for i in range(1,len(left)) if left[i - 1] < 0 <= left[i] ]
        middle = (max(left) + min(left)) / 2
        ups = [ i for i in range(1,len(left)) if left[i - 1] < middle <= left[i] ]
        hertz = 48000 * (len(ups) - 1) / (ups[-1] - ups[0]) if len(ups) > 1 else 0
        Check(model + " : the sound",abs(hertz - SOUND[model] / 1000) < SOUND[model] / 1000 * 0.004,"{0:.1f}Hz, not {1:.1f}".format(hertz,SOUND[model] / 1000))

#
#       With the real ROMs.
#
def WithROMs(work):
    shutil.copytree(ROMS,os.path.join(work,"systems/roms/sharp-mz700"))
    tape = os.path.join(work,"t.mzf")
    saved = []
    for how in ([],["-slow"]):
        open(tape,"wb").close()
        Run(work,"700",6000,"-tape","/t.mzf","-type","S000003FF1200\\nTEST\\n",*how)
        saved.append(open(tape,"rb").read())
    Check("What the monitor saves",len(saved[0]) == 1152 and saved[0][128:0x120] == open(os.path.join(ROMS,"mz700.rom"),"rb").read()[:0xA0])
    Check("The same, as waves",saved[0] == saved[1],"{0} bytes".format(len(saved[1])))
    data = bytes(Shape(n) for n in range(0x800))
    open(tape,"wb").write(bytes([ 1 ]) + b"WAVES\r".ljust(17,b"\r") + struct.pack("<HHH",len(data),0x3000,0x00AD) + bytes(104) + data)
    for model in MODELS:
        for how in ([],["-slow"]):
            dump = Run(work,model,6000,"-tape","/t.mzf","-type","L\\n" if model.startswith("700") else "LOAD\\n" if model == "80k" else "L\\n",*how)[0]
            Check("{0} : loads{1}".format(model," waves" if how else ""),dump[0x3000:0x3800] == data)
    text = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!\"#$%&'()=+*;:<>,.?/@-[]"
    codes = {}
    for model in MODELS:
        dump = Run(work,model,1000,"-type",text)[0]
        line = dump[0xD000 + 40:0xD000 + 40 + 1 + len(text)][1:]
        codes[model] = line
        letters = bytes(range(1,27)) + bytes(range(0x20,0x2A))
        Check(model + " : typing",line[:36] == letters and len(set(line)) == len(text) and 0 not in line,line.hex())
    for model in MODELS: Check(model + " : the same characters",codes[model] == codes["700"],codes[model].hex())

if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work: NoROMs(work)
    if os.path.exists(os.path.join(ROMS,"mz700.rom")):
        with tempfile.TemporaryDirectory() as work: WithROMs(work)
    print("{0} wrong".format(wrong))
    sys.exit(wrong != 0)
