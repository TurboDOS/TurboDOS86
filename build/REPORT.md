# Rebuilding STDMASTR.O from TurboDOS-src

**Result:** the 38 STDMASTR modules assembled with TASM.CMD under emu2, then packaged with PACKAGE.CMD, give an `STDMASTR.O` that is **byte-identical** to the shipped `/home/jrl/16bit/turbodos/STDMASTR.O` (46,336 bytes, SHA-256 `f2039d80…2912fb9`). To get there, six real source defects had to be fixed and some source layout adjusted. All of this was done on copies; no original file was changed.

- Shipped reference: `/home/jrl/16bit/turbodos/STDMASTR.O`. The loose module `.O` files there are the same as in `/home/jrl/src/turbodos86`. `DSKTBL.O` and `LSTTBL.O` are not shipped loose, so they were taken out of `STDMASTR.O`.
- Tools: `TASM.CMD` and `PACKAGE.CMD` from `turbodos86`, run with `/home/jrl/src/emu2-cpm86/emu2` (not the older `emu2` on PATH).
- Package contents and order: the 38 modules of the MASTR column in the 8086 Implementor's Guide matrix, in the order found inside the shipped file (see `stdmastr/exact/serial/STDMASTR.PKG`).

## Results by stage

| Stage | Sources | Modules matching shipped bytes (after serial stamp) | Same code, data and fixups but laid out differently | Real differences | STDMASTR.O |
|---|---|---|---|---|---|
| asis | exactly as in TurboDOS-src | 18 | 13 | 7 | differs |
| fixed | plus 6 defect fixes | 24 | 14 | 0 | differs (layout only) |
| exact | plus layout changes | **38** | 0 | 0 | **byte-identical** |

"After serial stamp" means one thing. The shipped objects carry serial number Origin 21, Unit 1118 as the first two public records. The sources say Origin 2, Unit 0x5DE, and TASM writes those records after the segment and external records. `tools/serialize.py` moves the two records to the front and sets them to 21 and 1118. This is how the distributor's serializer must have done it. Two facts support this. TASM always writes publics after externals and segments. And NONFIL refers to `Origin#` and `Unit#` as externals, so its source cannot have defined them itself.

### asis: per module

- **Exact match after the serial stamp (18 modules):** AUTLOD, AUTLOG, COMMGR, COMSUB, CONMGR, CONTBL, DOMGR, DRVLOK, DSKTBL, INPLN, LCLTBL, LSTMGR, LSTTBL, OSNTRY, PGMLOD, RTCMGR, SPOOLR, SYSNIT.
- **Same code, data, symbols and fixups, different record layout (13 modules):** CMDINT, DSKMGR, DSPOOL, FLUSHR, MEMMGR, NETMGR and NETSVC each lack one redundant `LOC Code#` record. In DSPCHR, FFOMGR, FILCOM, FILLOK, FILSUP and LCLUSR, the public symbols are in a different order. These modules would link to the same image.
- **Real differences (7 modules), caused by defects in the disassembled source:**

| Module | What differs | Cause, and fix applied in `fixed` |
|---|---|---|
| BIOS | 48 data bytes | The BIOS dispatch table was decoded as byte constants (`0x2400,0x2000,...`), but it is 19 code-relative stub addresses. The FCB image that follows was also shifted (`"!\0\0\0$   "`, `0x20,0x20`). Fixed to `BCST+n` words, `BTRACK`/`BSECT` = `WORD 0`, and `BFCB` = `0,"$       DSK"`. |
| BUFMGR | 1 byte at Code 02AA | The source says `TEST DX,BX`, which TASM encodes as `85 DA`. The shipped `85 D3` is `TEST BX,DX`. |
| FILMGR | 1 byte at Code 08E6 | Same `TEST` operand order as BUFMGR. |
| LCLMSG | 4 assembly errors, 8 bytes | `L00A6`, `L00B7` and `L00C3` (letters inside the prompt text) were never defined. Added `Lxxxx: EQU LCLDES+0xxx`. |
| SPLMSG | 2 assembly errors, 4 bytes | Same problem with `L001A` and `L0022`. Added EQUs from `SPLERR`. |
| NONFIL | 2 assembly errors | `&Unit#` and `&Origin#` must be external references, but the module defines `Origin::` and `Unit::` itself. Removed the local definitions; the serial stamp supplies them. |
| NETTBL | table size | The source has 16 circuits (`CKTDRA` to `CKTDRP`, a 33-byte `FWDTBL`). The shipped 1.43 module has 4 circuits and a 9-byte `FWDTBL`. **This source looks like it came from a different build.** Cut to 4 circuits. |

### exact: layout changes (no change to code or data)

- **Public-symbol order:** TASM records each symbol at its first appearance. On a line like `LABEL:: CALL X`, it sees `X` before `LABEL`. The shipped order shows that some labels were on the same line as their first instruction. `tools/joinlabels.py` joins a label to the next line only where the shipped symbol order requires it (27 labels in 13 modules).
- **Redundant LOC records:** CMDINT, DSKMGR, DSPOOL, FLUSHR, MEMMGR, NETMGR and NETSVC each had, at one code offset, a switch to `Data#` that emitted nothing (RES-only data), then back to `Code#`. `tools/addloc.py` inserts an empty `LOC Data#` / `LOC Code#` pair at that offset (offsets are listed in the build script).
- SYSNIT's 4-byte `F7 "HB"` prefix comes from its `TLINK "HB"` directive, which TASM writes before the module record. It already matched.

## .O format notes (reverse-engineered, used by `tools/tobj.py`)

| Byte | Meaning |
|---|---|
| `00`–`1F` n | n+1 literal bytes |
| `20`–`F6` | (t & 1F)+1 words; t>>5 gives the kind: 1 = absolute, 3 = relative to the selected symbol or segment, 5 = IP-relative to the selected symbol |
| `F7` text\0 | TLINK directive (comes before `FB`) |
| `F8` idx | selects a symbol or segment for the relocated words that follow |
| `FA` off idx | sets the location counter in a segment |
| `FB` name\0 | module name |
| `FC` val idx name\0 | public symbol (idx 0 = absolute) |
| `FD` size idx name\0 | segment (with its size) or external (size 0) |
| `FE` 4 bytes | end of module; `FF` = end of file, followed by zero padding to 128 bytes |

PACKAGE concatenates modules from `FB` (or `F7`) through `FE`, adds one `FF`, and pads to 128 bytes.

## Files (all under `TurboDOS-src/build/`)

- `build-stdmastr.sh [outdir]` rebuilds all three stages from the original `.A` files and prints the summary.
- `stdmastr/{asis,fixed,exact}/` contain the sources used, the TASM output (`*.o`), listings (`lst/`), stamped objects (`serial/*.O`), `serial/stdmastr.o` (the package) and `compare.txt`.
- `stdmastr/source-changes-fixed.diff` and `stdmastr/source-changes-exact.diff` are the source changes against the originals.
- `stdmastr/shipped/` holds the 38 modules split out of the shipped `STDMASTR.O`.
- `tools/` contains `tobj.py` (parser), `compare.py`, `serialize.py`, `fix_sources.py`, `joinlabels.py` and `addloc.py`.

## Possible next steps

- Fix the six defects in the real sources. The `fixed` diff is small, and the layout changes in the `exact` diff are optional.
- Check the other modules in TurboDOS-src the same way. NETTBL suggests some files come from a different build.

---

# Part 2: the other documented modules and all six standard packages

**Result:** every documented non-driver module now assembles to its shipped `.O`. All six standard packages (STDLOADR, STDSINGL, STDSPOOL, STDMASTR, STDSLAVE and STDSLAVX), rebuilt with PACKAGE, are **byte-identical** to the shipped files.

Scope: the modules in the Implementor's Guide matrix that are not in STDMASTR, plus the other OS modules on the distribution list or in the docs: CONREM, CPMSUP, DSPSGL, LDRMSG, MPMSUP, MSGFMT, NETFWD, NETLOD, NETREQ, OSLOAD, PATCH, QUEMGR, RTCNUL, SGLUSR, SUBMIT, OSBOOT, USRSUP (from the Utilities doc), CMDHDR and TPCSUP. I also included the four table variants DSKTBLS, LSTTBLS, DSKTBLML and LSTTBLM, because the slave packages use DSKTBLS and LSTTBLS. Hardware drivers were skipped.

## Results by module (sources as they are)

- **Exact match after the serial stamp (14 modules):** CPMSUP, LDRMSG, MPMSUP, NETFWD, NETLOD, NETREQ, OSLOAD, PATCH, QUEMGR, SGLUSR, SUBMIT, OSBOOT, TPCSUP, and the 4 tables.
- **CMDHDR:** identical as produced. It carries no serial number. The shipped file has leftover text in its padding after the end-of-file marker, which doesn't count as part of the object.
- **Same code, data and fixups, different record layout (4 modules):** CONREM, RTCNUL and USRSUP each lack one redundant LOC record. In DSPSGL, `DISDSP` is in a different place in the symbol table.
- **Real difference (1 module): MSGFMT.** The string `"...\0\08\0..."` was meant as `\0` followed by `'8'`. TASM reads `\08` as one escape and gives 0x08, so one byte is lost and everything after it shifts. Fixed in the `fixed` stage as `\0\070` (octal 070 = '8').

With the `exact` stage, all of these match. Two tool changes made that possible. `tools/findlocs.py` now finds the LOC offsets automatically. `tools/exact_tweaks.py` handles the DSPSGL case: in the original, the two earlier jumps to `DISDSP` went through a local label.

## Packages

| Package | asis | fixed | exact |
|---|---|---|---|
| STDLOADR | differs | differs | **identical** |
| STDSINGL | differs | differs | **identical** |
| STDSPOOL | differs | differs | **identical** |
| STDMASTR | differs | differs | **identical** |
| STDSLAVE | differs | differs | **identical** |
| STDSLAVX | differs | differs | **identical** |

The slave packages contain the slave variants of the tables, DSKTBLS and LSTTBLS. Both are still named DSKTBL and LSTTBL inside the object, and every drive and printer in them is remote (0x80+n).

## Defect list (all stages)

Seven source defects in eight modules: BIOS, BUFMGR and FILMGR (the same TEST bug), LCLMSG, SPLMSG, NONFIL, NETTBL (16-circuit variant) and MSGFMT. All fixes are in `tools/fix_sources.py` and tagged `[fixed]`.

## Files added

- `build-modules.sh OUTDIR "MODS"` runs the general asis, fixed and exact pipeline against the shipped loose `.O` files.
- `build-packages.sh` packages all six STDxxxx files from the stamped modules and compares them (needs `stdmastr/`, `others/` and `tables/`).
- `others/` and `tables/` hold the builds for this part. `packages/{asis,fixed,exact}/` holds the .PKG files, the packaged `std*.o` files and `result.txt`.

---

# Part 3: fixes applied to the real sources (2026-12-19)

At John's request, the seven fixes from `tools/fix_sources.py` are now in the real `.A` files: BIOS, BUFMGR, FILMGR, LCLMSG, SPLMSG, NONFIL, NETTBL and MSGFMT. Each changed line is tagged `[fixed]`, except the two `TEST BX,DX` lines. The pre-fix files are saved in `build/originals-backup/`. The layout-only changes from the `exact` stage were not applied.

Re-running all three build scripts on the updated sources gives these results:
- Every module assembles with no errors.
- Every module's code, data, symbols and fixups match the shipped object.
- 24 of 38 STDMASTR modules and 14 of 19 other modules are byte-identical after the serial stamp. CMDHDR, which carries no serial stamp, is identical as produced.
- The remaining modules differ only in record layout: an extra LOC record or a different symbol order.
- With the `exact` layout changes added, all six STDxxxx packages are byte-identical to the shipped files.

---

# Part 4: release 1.44, serial numbers removed (2026-12-24)

The `Origin::` and `Unit::` lines are gone from all sources. Parts 1 to 3 describe the 1.43 state, which has the tag `v1.43-last`.

Compared with the shipped objects, six modules now differ on purpose. They are listed in `changed-1.44.txt`, and `compare.py` reports them as `CHANGED IN 1.44`:

- **DOMGR:** do-files skip NUL characters (it was the PC system's own copy until 1.44).
- **FILMGR:** the S1 byte of `$.DIR` and `$.DSK` (patch 1.43-01).
- **LCLUSR:** new sign-on line for 1.44, without the serial number. `PRNUM`, which printed it, is gone.
- **NETREQ:** T-function 41 goes to the machine that owns the drive.
- **NONFIL:** T-function 12 returns 0 for both numbers. Only 4 bytes differ, the two references to `Unit#` and `Origin#`. Without this change TLINK would fill in the address of its routine for undefined symbols.
- **OSLOAD:** the copyright line of the loader has no serial number. `DECOUT`, which printed it, is gone.

The packages that contain these modules can't be byte-identical to the shipped files any more, so `build-packages.sh` is useful only at `v1.43-last`.

`build-modules.sh` was run with the 54 modules for which the published 1.43 set has an object: in the `exact` stage 47 match, 6 are changed in 1.44, and NETTBL differs because that set has the variant with 16 circuits. DRVLOK, FFOMGR, FILLOK, FLUSHR, CMDHDR and the tables DSKTBLML and LSTTBLM are not in it. They were compared with a build of the sources before this change.

---

# Part 5: release 1.45 (2026-12-28)

The operating-system modules are those of 1.44. Only the sign-on line in `LCLUSR` names the new release; the list `changed-1.44.txt` keeps its name.

---

# Part 6: the release in T-function 12 (after 1.45)

- **NONFIL:** T-function 12 returns the release in DX, in the place of the unit number: 0x0145. BX, the origin number, stays 0. Only the number in one instruction differs from 1.45, the size is the same. The commands of 1.43 in the released PC and Z80 images use only the privilege flag in CH (B) from T-function 12, as the code after each call shows. The one exception is `TPA.CMD`, which displays the two numbers: it now shows `Serial Number 0/325`, the decimal form of 0x0145.
- A new release changes this number together with the sign-on line in `LCLUSR`. `build-dist.sh` stops if the two differ.

---

# Part 7: drives of a session (after 1.45)

- **DRVTBL:** new, optional and in no package: the drive table, the allowed user areas and the search drive of a session. README.md describes it.
- **NETREQ, FILCOM, DSKMGR, DSPOOL, DOMGR:** they call `DRVTBL`, if it is there. Without it TLINK puts in its routine for undefined symbols, and the modules go on with `DSKAST` as before.
- **NETREQ:** T-functions 25 and 26 for a drive that isn't in the table return an error. They returned without one.
