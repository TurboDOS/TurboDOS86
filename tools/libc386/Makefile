CC ?= gcc
AR ?= ar

CFLAGS = -Os -m32 -march=i386 -ffreestanding -nostdinc -nostdlib \
         -fno-pic -fno-pie -fno-builtin -fno-stack-protector \
         -fno-asynchronous-unwind-tables -fno-unwind-tables \
         -Wall -Wextra -std=c99 -Iinclude

LIB_SRCS_C = src/malloc.c src/string.c src/ctype.c src/stdlib.c \
             src/io.c src/stdio.c src/div64.c
LIB_SRCS_S = src/setjmp.s
LIB_OBJS   = $(LIB_SRCS_C:.c=.o) $(LIB_SRCS_S:.s=.o)

.PHONY: all clean

all: crt0_386.o libc386.a test_libc.o

crt0_386.o: src/crt0_386.s
	$(CC) $(CFLAGS) -c $< -o $@

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

src/%.o: src/%.s
	$(CC) $(CFLAGS) -c $< -o $@

libc386.a: $(LIB_OBJS)
	rm -f $@
	$(AR) rcs $@ $^

test_libc.o: test_libc.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f crt0_386.o libc386.a test_libc.o $(LIB_OBJS)
