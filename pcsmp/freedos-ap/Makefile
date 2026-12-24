CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -std=gnu11
NASM    ?= nasm

.PHONY: all test clean

all: test_termgfx OSSLAVED.SYS

OSSLAVED.SYS: freedos_bios.asm
	$(NASM) -f bin -o $@ $<

test_termgfx: termgfx.o test_termgfx.o
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c termgfx.h
	$(CC) $(CFLAGS) -c -o $@ $<

test: test_termgfx
	./test_termgfx

clean:
	rm -f *.o test_termgfx OSSLAVED.SYS
