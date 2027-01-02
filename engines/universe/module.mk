MODULE := engines/universe

MODULE_OBJS = \
	arcade.o \
	cd32.o \
	console.o \
	dos.o \
	dosgraphics.o \
	dosstory.o \
	ending.o \
	graphics.o \
	interface.o \
	logic.o \
	metaengine.o \
	music.o \
	objects.o \
	resource.o \
	saveload.o \
	starmap.o \
	story.o \
	terminal.o \
	text.o \
	universe.o \
	walker.o

# This module can be built as a plugin
ifeq ($(ENABLE_UNIVERSE), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

# Include common rules
include $(srcdir)/rules.mk

# Detection objects
DETECT_OBJS += $(MODULE)/detection.o
