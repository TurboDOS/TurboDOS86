# Build Flat Assembler (FASM 1.73.32) for TurboDOS 86 .386 Ring-3 mode

# Host assembler, and the directory with the fasm core sources (lower-case
# names, see fetch-fasm.sh). Override either on the command line.
FASM ?= fasm
FASM_SRC ?= fasm-source
override FASM_SRC := $(abspath $(FASM_SRC))
export FASM_SRC

CORE := $(addprefix $(FASM_SRC)/,version.inc errors.inc symbdump.inc preproce.inc \
	parser.inc exprpars.inc assemble.inc exprcalc.inc formats.inc x86_64.inc \
	avx.inc tables.inc messages.inc variable.inc)

.PHONY: all clean verify fetch

all: FASM.386 HELLO386.386

fetch:
	./fetch-fasm.sh "$(FASM_SRC)"

$(CORE):
	@echo "error: fasm source $@ is missing." >&2
	@echo "Run 'make fetch', or set FASM_SRC to a directory holding the lower-case SOURCE/*.INC files of fasm 1.73.32." >&2
	@false

FASM.386: fasm.asm system.inc $(CORE)
	$(FASM) fasm.asm FASM.386

HELLO386.386: hello386.asm
	$(FASM) hello386.asm HELLO386.386

verify: all
	@python3 -c 'import struct; [print(f"{fn}: file_size={len(d)} B, magic={m}, ver={v}, hdr={h}, load_off=0x{lo:08X}, img_size={isiz} (0x{isiz:X}), entry_off=0x{eo:08X}, min_kb={mk}") or assert_ok for fn in ["FASM.386", "HELLO386.386"] for d in [open(fn, "rb").read()] for m,v,h,f,lo,isiz,eo,mk,r0,r1 in [struct.unpack("<4sBBHIIIIII", d[:32])] for assert_ok in [(lambda: (_ for _ in ()).throw(AssertionError(f"{fn}: bad hdr/size")) if not (m==b"M386" and v==1 and h==32 and len(d)==32+isiz and lo+isiz<0x001F0000 and mk<=2048) else None)()]]'

clean:
	rm -f FASM.386 HELLO386.386
