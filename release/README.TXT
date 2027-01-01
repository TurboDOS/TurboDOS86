TurboDOS 86 1.45 for PCs with several CPUs, standalone
======================================================

START
  In QEMU:  qemu-system-i386 -machine pc -smp 4 -m 64 -net none
              -drive file=turbodos-pcsmp.img,format=raw,if=ide
  Or write the image to a USB stick or disk of a PC with a BIOS (this has
  not been tried with this image). The first entry of the menu is TurboDOS.
  Alt-F1 to Alt-F11 are the consoles of CPUs 1 to 11, Alt-F12 is the master.
  \DEMO\README.TXT is a tour of the system.

DRIVES
  A:  FAT16, every command. They run from any drive and user area.
  K:  user 1   TurboDOS 86: every module (.A), .PKG lists, objects
      user 2   the PC version (pcsmp): modules, .GEN and .PAR, systems
  L:  user 3   TurboDOS Z80: every module (.MAC), .PKG lists, objects
      user 4   the Z80 RomWBW drivers, .GEN and .PAR, systems
      user 0   the Z80 commands (M80, GEN, PACKAGE and the others)
  M:  user 5   the Z80 release of 1986 without its commands
      user 6   the 8086 release of 1986 without its commands
      user 7   board drivers from TurboDOS86: CPS16X       10  CPZ186B
      user 8   CPS186   user 9  CPZ186   11  CTVI925   12  MCDCPS
      user 13  MTVI925
  N:  empty
  This works on any AP (Alt-F1). Prompts look like 1K}.

REBUILD TURBODOS 86 FROM SOURCE
  A}K:
  0K}1:
  1K}DO REBUILD          every module, package and system; ends in user 2
  2K}DO INSTALL          the new systems and commands go to A:
  Then start the PC again.

  REBUILD runs BUILDOS in user 1 and BUILDSMP in user 2. TASM writes "No
  errors" for each module.
  INSTALL keeps OSSLAVEF.BAK, OSSLAVFC.BAK and OSSLAVES.BAK. If the new
  system doesn't start, choose FreeDOS in the boot menu and copy the .BAK
  files back to .SYS.

REBUILD TURBODOS Z80 FROM SOURCE
  A}L:
  0L}3:
  3L}DO REBUILD          M80, PACKAGE and GEN run under TZ80; ends in user 4
  The results are the .SYS files and the loaders (.COM) in user 4. The disk
  for SIMH and RomWBW boards has the same files, and INSTALL.DO for them.

SYSTEMS IN USER 2
  OSSLAVEF  this disk, PC screens     OSSLAVFC  this disk, serial consoles
  OSSLAVSF  every AP of this disk,    OSSLAVEP, OSSLAVEC, OSSLAVES
            on A: as OSSLAVES.SYS     started over the network from tdfsd
  Those of the PC itself are SMPMAIN.SYS with a master (OSMAST..) behind it;
  SYSJOIN does that.

NOT BUILT ON THIS DISK
  SMPMAIN.A holds 32-bit code as BYTE lines: made on Linux with NASM from
  BLOBS.ASM and MON32.ASM. CONVC.A is CONANS.A, changed by a script.
  TDOSBOOT.BIN is NASM too (TDOSBOOT.ASM).
  FASM.386, TLINK86, TCPIP.386, TCPIPS.386 and the C library are built on
  Linux.
  DIR.CMD is C (DIR.C, TDOS.H, SYS.H, CRT.ASM in user 2).
  The commands of 1986 (COPY, TASM, TLINK...) have no source.
  The board drivers (users 7 to 13, and DSKCPZ1, DST58I, LANCPZ and others in
  user 1) are there to read: BUILDOS leaves them out, and many don't
  assemble yet.
