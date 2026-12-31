========================================================================
  TurboDOS 86 1.45 SMP - Standalone FAT16 & FreeDOS Live Demo
========================================================================

VIRTUAL CONSOLES (Row 25 status bar; '*' = new output):
  Alt-F1 .. Alt-F11   AP Slave CPUs 1..11 (958 KB real + 2 MB flat 386 RAM)
  Alt-F12             BSP Master CPU 0

DRIVE MAP (Local drives first):
  A:-D:   Local FAT12/FAT16 partitions (A: = this boot disk)
  E:-J:   tdfsd network drives A:-F: (when UNDI or VirtIO-Net + tdfsd active)
  K:-N:   Optional local RomWBW hd1k CP/M slices 0..3
  O:-P:   tdfsd network drives G:-H:

COMMAND LINE:
  Up or Ctrl-R calls back the last command. Left, Right, Home, End and Del edit
  it. Ctrl-K, Ctrl-X and Ctrl-U cut text, Ctrl-Y puts it back.

NATIVE EXECUTABLE SEARCH ORDER (CMDINT38):
  On 386 APs (Alt-F1..F11):  .386 -> .CMD -> .EXE (via TPC3)
  On BSP / 16-bit nodes:     .CMD -> .EXE (via TPC3)
  (.COM stays unambiguous for Z80 / TZ80; run DOS .COM inside TPC3.)

QUICK THINGS TO TRY:
  PCSLIST                  Show live SMP AP status table
  TPA                      Show CPU node and free TPA memory
  VER                      Show the TurboDOS version, the CPU and the node
  DATE                     Show the date and time (set from the PC clock)
  DIR                      List files in current directory
  DIR ;D                   The same with the date and time of each file
  CD / MKDIR / RMDIR       Navigate & manage directories, with '/' or '\' in paths
                           Example: CD DEMO   or   MKDIR TEST   or   CD \
  TLINK86                  Linker for .386, .CMD and .SYS files
  TDFDISK                  Inspect/partition local disks (BSP Alt-F12 only)

NATIVE 32-BIT .386 PROTECTED MODE (switch to Alt-F1..Alt-F11):
  CD DEMO
  TYPE GUIDE386.TXT        Read the TurboDOS-386 Programmer's & API Guide
  TYPE TDOS386.H           Inspect the C/INT 30h BDOS/CDOS386/T-func header
  TSTLIBC                  Test the C library (source: TSTLIBC.C)
  ZIGHELLO                 A program written in Zig (source: ZIGHELLO.ZIG)
  STRES386 0 FAT           Run 12-test 32-bit Ring-3 API & file stress suite
                           (it ends in the root directory: CD DEMO again)
  Other guides: LIBC386.TXT, FASM386.TXT, TCPIP.TXT, TPC3.TXT, FREEDOS.TXT
  What is new in 1.45: BULLETIN.TXT

32-BIT TOOLS (APs only):
  CD /DEMO
  FASM HELLO386.ASM HELLO386.386    Assemble with the flat assembler
  HELLO386
  CD /LIB                  C library
  TLINK86 -M 512 -O TSTLIBC.386 CRT0_386.O TSTLIBC.O LIBC386.A
  TSTLIBC                  (headers for C programs are in A:\INC)

TCP/IP (VirtIO-Net only; it keeps the AP it runs on until you press Q):
  Set a free address of your network in the .CFG file first, with EDIT under
  FreeDOS. The address in TCPIP, TELNET, TCPIPS and SSH.CFG is 192.168.0.36.
  TCPIP                    Answer ping
  TCPIP TELNET.CFG         The same, and Telnet to APs 2 and 3. It stays off
                           until A:\USERID.SYS has a user. Choose your own user
                           id and password (up to 8 characters each):
                             TPC3
                             ECHO myname,mypasswd,0 > \USERID.SYS
                             EXIT
                           WARNING: nothing is encrypted, and whoever logs on
                           has full privileges on those APs.
  TCPIPS SSH.CFG           SSH to APs 2 and 3, SFTP for the files, encrypted.
                           Pentium or later. It needs the same USERID.SYS, and
                           whoever logs on can change all files. It is under
                           the GPL: see GPL3.TXT and SOURCES.TXT here.

FREEDOS ON CPU 3 (4 CPUs; entry 4 of the boot menu):
  Alt-F3 is a real FreeDOS, the other consoles are TurboDOS. There enter:
  CKTRDR C:=A              Use the disk of TurboDOS as C:

BUILD A PROGRAM NATIVELY INSIDE TURBODOS 86:
  CD DEMO
  TASM HELLO.A -X
  TLINK HELLO.CMD
  HELLO

FULL SELF-HOSTING SOURCE & OBJECT KIT:
  CD /BUILD                Contains all .O files (also the PC SMP modules),
                           .PKG files and PC SMP .A/.GEN/.PAR sources.
                           Example: TASM CD.A -X, then TLINK CD.CMD
                           Link a system: PACKAGE STDMASTR, then
                           TLINK OSMASTFT.SYS. README.TXT there also says how
                           to start it.
  CD /SRC                  All TurboDOS 86 OS .A source files
                           (plus board subdirs CPS16X..MTVI925 and SMP/)

MS-DOS 3.30 EMULATOR & DIRECT .EXE LAUNCH (TPC3):
  CD DEMO
  TPC3CHLD                 Launch a DOS .EXE directly from A} (via TPC3)
  TPC3                     Start interactive COMMAND.COM-like DOS shell
  CD \DEMO                 Run TPC3TEST.BAT or FreeDOS tools in A:\FDOS\
  EXIT                     Return to TurboDOS prompt

FREEDOS 1.4 DUAL-BOOT:
  Reboot and pick "2. FreeDOS 1.4" in the boot menu. Local FAT16 is C:.
  Run TDFSD at C:\> to attach tdfsd drives F:-M: over NE2000 (if present).
