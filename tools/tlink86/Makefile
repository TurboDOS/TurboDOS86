# Build tlink86 for both POSIX host and CP/M-386 (.386) Ring-3 on TurboDOS 86 APs
CC ?= gcc

CFLAGS_HOST = -O2 -Wall -Wextra -std=c99
CFLAGS_386  = -O2 -m32 -march=i386 -ffreestanding -nostdinc -nostdlib \
              -fno-pic -fno-pie -fno-plt -fno-builtin -fno-stack-protector \
              -fno-asynchronous-unwind-tables -fno-unwind-tables \
              -Wall -Wextra -std=c99
CFLAGS_16   = -Os -m16 -march=i386 -ffreestanding -nostdinc -nostdlib \
              -fno-pic -fno-pie -fno-builtin -fno-stack-protector \
              -fno-asynchronous-unwind-tables -fno-unwind-tables \
              -Wall -Wextra -std=c99

.PHONY: all clean

all: tlink86 TLINK86.386 TLINK86.CMD

tlink86: tlink86.c io_posix.c tlink_io.h
	$(CC) $(CFLAGS_HOST) -o $@ tlink86.c io_posix.c

TLINK86.386: tlink86 tlink86.c io_cpm386.c tlink_io.h
	$(CC) $(CFLAGS_386) -c tlink86.c -o tlink86_386.o
	$(CC) $(CFLAGS_386) -c io_cpm386.c -o io_cpm386.o
	./tlink86 -m 1536 -o $@ io_cpm386.o tlink86_386.o

TLINK86.CMD: tlink86 crt0_16.s tlink16.c
	as --32 crt0_16.s -o crt0_16.o
	$(CC) $(CFLAGS_16) -c tlink16.c -o tlink16.o
	./tlink86 -o $@ crt0_16.o tlink16.o

clean:
	rm -f tlink86 TLINK86.386 TLINK86.CMD tlink86_386.o io_cpm386.o crt0_16.o tlink16.o
