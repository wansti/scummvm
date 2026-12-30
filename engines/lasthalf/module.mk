MODULE := engines/lasthalf

#AI Game 2 objects (lh2state.o, lh2rooms.o) wired in with the game-2 support.
#AI play.o: QB PLAY notation interpreter (PC speaker melodies).
#AI lh1logic.o/lh2logic.o: per-game logic classes (LH1Logic/LH2Logic cleanup) -
#AI game-specific handler paths, engine helpers and string constants moved out
#AI of command.cpp/lasthalf.cpp.
#AI blackjack.o: BlackjackGame, the BJ.EXE minigame reimplementation
#AI (not wired into the game flow yet).
MODULE_OBJS := \
	detection.o \
	command.o \
	lh1state.o \
	lh2state.o \
	graphics.o \
	lasthalf.o \
	lh1logic.o \
	lh2logic.o \
	blackjack.o \
	metaengine.o \
	pix.o \
	play.o \
	room.o \
	lh1rooms.o \
	lh2rooms.o \
	sound.o

# This module can be built as a plugin
ifeq ($(ENABLE_LASTHALF), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

# Include common rules
include $(srcdir)/rules.mk

# Detection objects
DETECT_OBJS += $(MODULE)/detection.o
