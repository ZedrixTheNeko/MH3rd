TARGET = mhp3hud
OBJS = main.o

CFLAGS = -O2 -G0 -Wall -fno-builtin
CXXFLAGS = $(CFLAGS)
ASFLAGS = $(CFLAGS)

BUILD_PRX = 1
PRX_EXPORTS = exports.exp
USE_PSPSDK_LIBC = 1
LDFLAGS = -nostartfiles
LIBS = -lpspge -lpspdisplay -lpspctrl

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
