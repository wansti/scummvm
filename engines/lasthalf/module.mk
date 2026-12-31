MODULE := engines/lasthalf

#AI Game 2 objects (lh2state.o, lh2rooms.o) wired in with the game-2 support.
#AI play.o: QB PLAY notation interpreter (PC speaker melodies).
#AI lh1logic.o/lh2logic.o: per-game logic classes (LH1Logic/LH2Logic cleanup) -
#AI game-specific handler paths, engine helpers and string constants moved out
#AI of command.cpp/lasthalf.cpp.
#AI blackjack.o: BlackjackGame, the BJ.EXE minigame reimplementation
#AI (not wired into the game flow yet).
#AI lh2ending.o: LH2Ending, the game-2 ending sequence as a self-contained
#AI class (trigger pre-delay, cutscene step machine, ENDP2 chain) owning all
#AI ending logic, texts and timers; the girl state is passed at trigger/start
#AI and the engine only applies its EndingActions.
#AI lh2animation.o: LH2Animation, the game-2 animation system as a
#AI self-contained class (title "II" anim, region-B per-frame state, variant
#AI rolls, animation timers) owned as an LH2State member.
MODULE_OBJS := \
	detection.o \
	command.o \
	lh1state.o \
	lh2state.o \
	lh2animation.o \
	graphics.o \
	lasthalf.o \
	lh1logic.o \
	lh2logic.o \
	lh2ending.o \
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
