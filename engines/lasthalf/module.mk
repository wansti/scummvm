MODULE := engines/lasthalf

#AI Game 2 objects (gamestate2.o, rooms2.o) wired in with the game-2 support.
#AI play.o: QB PLAY notation interpreter (PC speaker melodies).
MODULE_OBJS := \
	detection.o \
	command.o \
	gamestate1.o \
	gamestate2.o \
	graphics.o \
	lasthalf.o \
	metaengine.o \
	pix.o \
	play.o \
	room.o \
	rooms.o \
	rooms2.o \
	sound.o

# This module can be built as a plugin
ifeq ($(ENABLE_LASTHALF), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

# Include common rules
include $(srcdir)/rules.mk

# Detection objects
DETECT_OBJS += $(MODULE)/detection.o
