========================================================================
  TurboDOS 86 1.43 SMP - Standalone FAT16 & FreeDOS Live Demo
========================================================================

VIRTUAL CONSOLES (Row 25 status bar; '*' = new output):
  Alt-F1 .. Alt-F11   AP Slave CPUs 1..11 (958 KB private RAM each)
  Alt-F12             BSP Master CPU 0

DRIVE MAP (Local drives first):
  A:-D:   Local FAT12/FAT16 partitions (A: = this boot disk)
  E:-J:   tdfsd network drives A:-F: (when UNDI or VirtIO-Net + tdfsd active)
  K:-N:   Optional local RomWBW hd1k CP/M slices 0..3
  O:-P:   tdfsd network drives G:-H:

QUICK THINGS TO TRY:
  PCSLIST                  Show live SMP AP status table
  TPA                      Show CPU node and free TPA memory
  DIR                      List files in current directory
  CD / MKDIR / RMDIR       Navigate & manage directories (use '/' for paths)
                           Example: CD DEMO   or   MKDIR TEST
  TDFDISK                  Inspect/partition local disks (BSP Alt-F12 only)

BUILD A PROGRAM NATIVELY INSIDE TURBODOS 86:
  CD DEMO
  TASM HELLO.A -X
  TLINK HELLO.CMD
  HELLO

FULL SELF-HOSTING SOURCE & OBJECT KIT:
  CD /BUILD                Contains all .O files, .PKG files, and PC SMP .A
                           sources. Example: TASM CD.A -X / TLINK CD.CMD
  CD /SRC                  All 114 core TurboDOS 86 OS .A source files
                           (plus board subdirs CPS16X..MTVI925 and SMP/)

MS-DOS 3.30 EMULATOR & SHELL (TPC3):
  TPC3                     Start interactive COMMAND.COM-like DOS shell
  CD \DEMO                 Run TPC3TEST.BAT or FreeDOS tools in A:\FDOS\
  EXIT                     Return to TurboDOS prompt

FREEDOS 1.4 DUAL-BOOT:
  Reboot and pick "2. FreeDOS 1.4" in the boot menu. Local FAT16 is C:.
  Run TDFSD at C:\> to attach tdfsd drives F:-M: over NE2000 (if present).
