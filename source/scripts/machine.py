#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the MZ-700 in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "the MZ-700"
GREETING = "MZCONTROL"
ROMS = "sharp-mz700"
HAS = "tape try turbo sound network profile regs load type joy"
FRAME_RATE = 50   # Or 60, for typing's time
REGISTERS = [ "AF","BC","DE","HL","IX","IY","SP","PC","AF'","BC'","DE'","HL'","I","R","IM","IFF" ]
FLAGS = ("AF","SZ5H3PNC")
JOYSTICK = { "left":1,"right":2,"up":4,"down":8,"fire":16,"fire2":32 }
START_DIRECTORY = "/software/sharp-mz700"

@Command("reset [model]","turn it off and on, perhaps as another : 700, 700j, 80k or 80a",words = (0,1))
def ResetCommand(link,storage,words,args):
    models = [ "700","700j","80k","80a" ]
    if len(words) > 1 or (words and words[0].lower() not in models): raise ControlError("reset [" + " | ".join(models) + "]")
    link.Command("RESET",*[ "{0:X}".format(models.index(w.lower())) for w in words ])

@Command("resetkey","press the reset button","input")
def ResetkeyCommand(link,storage,words,args):
    link.Command("RESETKEY")

@Command("start <file>","reset, and start the first program of a tape on the storage","media",words = (1,1))
def StartCommand(link,storage,words,args):
    link.Command("TAPE",Name(words[0]),timeout = 60)
    link.Command("START")
