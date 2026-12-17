TARGET = arena
OBJS = main.o weapon_models.o character_models.o
CFLAGS = -O2 -G0 -Wall
LIBS = -lpspgum -lpspgu -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Arena Gladiador
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
