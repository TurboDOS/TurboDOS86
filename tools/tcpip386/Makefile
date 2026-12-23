# Build TCPIP.386: lwIP 2.2.1 for one TurboDOS 86 .386 program

CC ?= gcc

# The lwIP sources, see fetch-lwip.sh. Override on the command line.
LWIP ?= lwip-source
LIBC  = ../libc386
TLINK = ../tlink86/tlink86

CFLAGS = -Os -m32 -march=i386 -ffreestanding -nostdinc -nostdlib \
         -fno-pic -fno-pie -fno-builtin -fno-stack-protector \
         -fno-asynchronous-unwind-tables -fno-unwind-tables \
         -Wall -Wextra -std=c99 -I. -I$(LIBC)/include -I$(LWIP)/src/include

CORE = init def inet_chksum ip mem memp netif pbuf stats sys tcp tcp_in tcp_out timeouts
IPV4 = etharp icmp ip4 ip4_addr ip4_frag
# not warnings about the lwIP sources themselves
LWFLAGS = $(CFLAGS) -Wno-unused-parameter
OWN  = tcpip telnet ftp files users notes
OBJS = $(OWN:%=build/%.o) build/ethernet.o $(CORE:%=build/%.o) $(IPV4:%=build/%.o)
HDRS = lwipopts.h telnet.h ftp.h files.h users.h notes.h hooks.h arch/cc.h $(LIBC)/include/tdos386.h

.PHONY: all clean fetch libc

all: TCPIP.386

fetch:
	./fetch-lwip.sh "$(abspath $(LWIP))"

$(LWIP)/src/%:
	@echo "error: lwIP source $@ is missing. Run 'make fetch' first." >&2
	@false

TCPIP.386: $(OBJS) libc $(TLINK)
	$(TLINK) -m 1024 -o $@ $(LIBC)/crt0_386.o $(OBJS) $(LIBC)/libc386.a

libc:
	$(MAKE) -C $(LIBC)

$(TLINK):
	$(MAKE) -C ../tlink86 tlink86

$(OWN:%=build/%.o): build/%.o: %.c $(HDRS) $(LWIP)/src/include/lwip/init.h | build
	$(CC) $(CFLAGS) -c $< -o $@
$(CORE:%=build/%.o): build/%.o: $(LWIP)/src/core/%.c $(HDRS) | build
	$(CC) $(LWFLAGS) -c $< -o $@
$(IPV4:%=build/%.o): build/%.o: $(LWIP)/src/core/ipv4/%.c $(HDRS) | build
	$(CC) $(LWFLAGS) -c $< -o $@
build/ethernet.o: $(LWIP)/src/netif/ethernet.c $(HDRS) | build
	$(CC) $(LWFLAGS) -c $< -o $@

build:
	mkdir -p $@

clean:
	rm -rf build TCPIP.386
