
IOP_BIN = romflash.irx

IOP_WARNFLAGS += -Wall -Wextra

IOP_OBJS = imports.o romflash.o flashiop.o sector.o mx29.o

all: $(IOP_BIN)

clean:
	rm -f -r $(IOP_OBJS) $(IOP_BIN)

include $(PS2SDK)/Defs.make
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.iopglobal
