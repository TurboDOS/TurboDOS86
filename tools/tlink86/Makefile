# Build tlink86 for both POSIX host and CP/M-386 (.386) Ring-3 on TurboDOS 86 APs
CC      ?= gcc
OBJCOPY ?= objcopy
CPM386  ?= /home/jrl/src/cpm386
USER_LD ?= $(CPM386)/user.ld
MK386   ?= $(CPM386)/mk386

CFLAGS_HOST = -O2 -Wall -Wextra -std=c99
CFLAGS_386  = -O2 -m32 -march=i386 -ffreestanding -nostdinc -nostdlib \
              -fno-pic -fno-pie -fno-plt -fno-builtin -fno-stack-protector \
              -fno-asynchronous-unwind-tables -fno-unwind-tables \
              -Wall -Wextra -std=c99

.PHONY: all clean

all: tlink86 TLINK86.386

tlink86: tlink86.c io_posix.c tlink_io.h
	$(CC) $(CFLAGS_HOST) -o $@ tlink86.c io_posix.c

TLINK86.386: tlink86.c io_cpm386.c tlink_io.h
	$(CC) $(CFLAGS_386) -c tlink86.c -o tlink86_386.o
	$(CC) $(CFLAGS_386) -c io_cpm386.c -o io_cpm386.o
	$(CC) -nostdlib -Wl,-m,elf_i386 -no-pie -Wl,-T,$(USER_LD) \
	      -o tlink86.elf io_cpm386.o tlink86_386.o
	$(OBJCOPY) -O binary tlink86.elf tlink86.bin
	$(MK386) tlink86.bin $@ 0x100 1536

clean:
	rm -f tlink86 TLINK86.386 tlink86_386.o io_cpm386.o tlink86.elf tlink86.bin
