# Build TCPIP.386: lwIP 2.2.1 for one TurboDOS 86 .386 program
# and TCPIPS.386: the same with wolfSSL, for a Pentium. It is under the GPL version 3,
# see README.md. "make TCPIP.386" and "make fetch-lwip" do without it.

CC ?= gcc

# The lwIP sources, see fetch-lwip.sh. Override on the command line.
LWIP ?= lwip-source
# and wolfSSL and wolfSSH, see fetch-wolf.sh
WOLF ?= wolf-source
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
OWN  = tcpip session telnet ftp files users notes zone agent qga
OBJS = $(OWN:%=build/%.o) build/ethernet.o $(CORE:%=build/%.o) $(IPV4:%=build/%.o)
HDRS = lwipopts.h session.h telnet.h ftp.h files.h users.h notes.h zone.h agent.h qga.h hooks.h arch/cc.h $(LIBC)/include/tdos386.h

# TCPIPS.386. What runs before its CPU check must run on a 386, and only wolfSSL is
# worth more. No unix macros: wolfSSL would believe them.
SECURE = cpu random hostkey keys exec ssh sftp
SFLAGS = $(CFLAGS) -DTCPIPS -DWOLFSSL_USER_SETTINGS -Iwolf -isystem $(WOLF)/wolfssl -isystem $(WOLF)/wolfssh
WOLFLAGS = $(filter-out -Wall -Wextra -std=c99 -march=i386,$(CFLAGS)) -std=gnu99 -march=i586 -w -O2 \
           -U__unix__ -U__unix -Uunix -U__linux__ -U__linux -Ulinux -U__gnu_linux__ \
           -DWOLFSSL_USER_SETTINGS -Iwolf -I$(WOLF)/wolfssl -I$(WOLF)/wolfssh
CRYPT = aes asn coding curve25519 ed25519 fe_operations ge_operations hash hmac kdf memory \
        random sha256 sha512 signature sp_int wc_encrypt wc_port wolfmath
WOLFSSH = internal io log misc ossh port ssh
TESTCRYPT = logging
WOBJS  = $(CRYPT:%=build/s/wolf-%.o)
SSHOBJS = $(WOLFSSH:%=build/s/wolfssh-%.o)
# lwIP too has other options here
LWOBJS = build/s/lw-ethernet.o $(CORE:%=build/s/lw-%.o) $(IPV4:%=build/s/lw-%.o)
SOBJS  = $(OWN:%=build/s/%.o) $(SECURE:%=build/s/%.o) $(WOBJS) $(SSHOBJS) $(LWOBJS)
SHDRS  = $(HDRS) cpu.h random.h hostkey.h keys.h exec.h ssh.h sftp.h test.h wolf/user_settings.h wolf/time.h

.PHONY: all clean fetch fetch-lwip fetch-wolf libc test test-zone test-qga

all: TCPIP.386 TCPIPS.386

fetch: fetch-lwip fetch-wolf

fetch-lwip:
	./fetch-lwip.sh "$(abspath $(LWIP))"

fetch-wolf:
	./fetch-wolf.sh "$(abspath $(WOLF))"

$(LWIP)/src/%:
	@echo "error: lwIP source $@ is missing. Run 'make fetch' first." >&2
	@false

$(WOLF)/%:
	@echo "error: wolfSSL source $@ is missing. Run 'make fetch-wolf' first." >&2
	@false

TCPIP.386: $(OBJS) libc $(TLINK)
	$(TLINK) -m 1024 -o $@ $(LIBC)/crt0_386.o $(OBJS) $(LIBC)/libc386.a

# A program with the hooks of test.h must not come out of here
TCPIPS.386: $(SOBJS) libc $(TLINK)
	$(TLINK) -m 1024 -o build/s/TCPIPS.386 $(LIBC)/crt0_386.o $(SOBJS) $(LIBC)/libc386.a
	@if grep -aqE "TEST BUILD|TEST: " build/s/TCPIPS.386; then echo "error: test code in TCPIPS.386" >&2; exit 1; fi
	cp build/s/TCPIPS.386 $@

# Only for pcsmp/tests/smptest.py, see test.h
TESTOBJS = $(OWN:%=build/test/%.o) $(SECURE:%=build/test/%.o) build/test/test.o $(WOBJS) $(SSHOBJS) $(LWOBJS)
test: build/test/TCPIPS.386 build/test/WOLFTEST.386 test-zone test-qga

# This one runs here. It needs the time zones of Linux (tzdata).
test-zone: build/test/zone
	build/test/zone
build/test/zone: test_zone.c zone.c zone.h | build/test
	$(CC) -O2 -Wall -Wextra -std=gnu99 -I. -o $@ test_zone.c zone.c

# and this one: requests to the guest agent, right, wrong and random
test-qga: build/test/qga
	build/test/qga
build/test/qga: test_qga.c qga.c qga.h | build/test
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -std=gnu99 -I. -o $@ test_qga.c qga.c

build/test/TCPIPS.386: $(TESTOBJS) libc $(TLINK)
	$(TLINK) -m 1024 -o $@ $(LIBC)/crt0_386.o $(TESTOBJS) $(LIBC)/libc386.a

# wolfSSL's own tests of what we use
build/test/WOLFTEST.386: build/test/wolftest.o build/test/wolf-test.o $(WOBJS) $(TESTCRYPT:%=build/s/wolf-%.o) libc $(TLINK)
	$(TLINK) -m 1024 -o $@ $(LIBC)/crt0_386.o $(filter %.o,$^) $(LIBC)/libc386.a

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
$(CORE:%=build/s/lw-%.o): build/s/lw-%.o: $(LWIP)/src/core/%.c $(HDRS) | build/s
	$(CC) $(LWFLAGS) -DTCPIPS -c $< -o $@
$(IPV4:%=build/s/lw-%.o): build/s/lw-%.o: $(LWIP)/src/core/ipv4/%.c $(HDRS) | build/s
	$(CC) $(LWFLAGS) -DTCPIPS -c $< -o $@
build/s/lw-ethernet.o: $(LWIP)/src/netif/ethernet.c $(HDRS) | build/s
	$(CC) $(LWFLAGS) -DTCPIPS -c $< -o $@

$(OWN:%=build/s/%.o) $(SECURE:%=build/s/%.o): build/s/%.o: %.c $(SHDRS) $(WOLF)/wolfssl/COPYING | build/s
	$(CC) $(SFLAGS) -c $< -o $@
$(OWN:%=build/test/%.o) $(SECURE:%=build/test/%.o) build/test/test.o: build/test/%.o: %.c $(SHDRS) $(WOLF)/wolfssl/COPYING | build/test
	$(CC) $(SFLAGS) -DTCPIPS_TEST -c $< -o $@
$(CRYPT:%=build/s/wolf-%.o) $(TESTCRYPT:%=build/s/wolf-%.o): build/s/wolf-%.o: $(WOLF)/wolfssl/wolfcrypt/src/%.c wolf/user_settings.h | build/s
	$(CC) $(WOLFLAGS) -c $< -o $@
$(SSHOBJS): build/s/wolfssh-%.o: $(WOLF)/wolfssh/src/%.c wolf/user_settings.h wolf/time.h | build/s
	$(CC) $(WOLFLAGS) -c $< -o $@
build/test/wolftest.o: wolf/wolftest.c wolf/wolftest.h wolf/user_settings.h | build/test
	$(CC) $(WOLFLAGS) -c $< -o $@
build/test/wolf-test.o: $(WOLF)/wolfssl/wolfcrypt/test/test.c wolf/wolftest.h wolf/user_settings.h | build/test
	$(CC) $(WOLFLAGS) -DWC_GENERATE_SEED_DEFAULT=wolftest_seed -include wolf/wolftest.h -c $< -o $@

build build/s build/test:
	mkdir -p $@

clean:
	rm -rf build TCPIP.386 TCPIPS.386
