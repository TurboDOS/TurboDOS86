[TurboDOS 1.4 Z80 Implementor's Guide](README.md)

# Chapter 4: Coding Conventions

This section is devoted to in-depth discussion of TurboDOS internal coding conventions, aimed at the systems programmer writing hardware-dependent drivers or resident processes.

### Assembler Notes

Drivers and resident processes for Z80 TurboDOS must be written using a Z80 assembler capable of producing relocatable modules with symbolic linkage information in the industry- standard Microsoft relocatable module format. Both Microsoft's M80 and Digital Research's RMAC assemblers produce object code in this format, and are fine choices for use with TurboDOS.

Another excellent relocatable Z80 assembler is PASM from Phoenix Software Associates. However, PASM produces object modules in a non-standard format.

To make it possible for PASM to be used with TurboDOS, a conversion utility (RELVCT.COM) for converting PASM object modules to standard Microsoft format is furnished with TurboDOS. The command:

```
RELCVT filename
```

converts the specified PASM-format .REL file into Microsoft .REL format. During conversion, the character . is converted to ?, and the character % is converted to @ wherever these characters appear in symbol names.

Programming examples and driver listings in this document are coded for PASM. If you are used to another assembler, please take note of certain syntax features of PASM which may be different in other assemblers.

Names followed by # are external references to public names defined in other modules. Labels followed :: are public names available for reference in other modules. Some assemblers require such names to be declared using an EXTERN or PUBLIC directive.

Program, data, and common segments are introduced with a .LOC directive. Other assemblers use different directives such as CSEG, DSEG, COMMON, etc. to accomplish the same thing.

Finally, the symbol . represents the current location counter value. Some assemblers use $ or * instead.

### Undefined External References

To allow various TurboDOS modules to be included or omitted at will, the GEN command automatically resolves all undefined external references to the default symbol public ?UND? (.UND. using PASM). The common subroutine module COMSUB contains the following subroutine:

```
.UND.:: NOP            ;two bytes of zero
        NOP            ; "    "    "   "
        XRA   A        ;clear A to zero
        RET            ;done
```

Thus, it is always safe to load or call an external name, whether or not it is present at GEN time. It is bad form to store into an undefined external name, however!

### Memory Allocation

The TurboDOS resident occupies the topmost portion of memory in a Z80 system. A common memory management module MEMMGR provides dynamic allocation and deallocation of memory space required for disk and message buffers, print queues, file and record locks, do-file nesting, and so forth. Memory segments are allocated downward from the base of the TurboDOS resident, reducing the space available for TPA. Deallocated segments are concatenated with any neighbors and threaded on a free-memory list. A best-fit algorithm is used to reduce memory fragmentation.

Allocation and deallocation requests are coded in this manner:

```
;code to allocate a memory segment
        LXI   H,36    ;HL=segment size
        CALL  ALLOC#  ;allocate segment
        ORA   A       ;alloc successful?
        JNZ   ERROR   ;NZ -> not enuf mem
        PUSH  H       ;HL=segment address
          :
;code to deallocate a memory segment
        POP   H       ;HL=segment address
        CALL  DEALOC# ;deallocate segment
```

ALLOC# prefixes each allocated segment with a word containing the segment length, so that DEALOC# can tell how much memory is to be deallocated. ALLOC# does not zero the newly- allocated segment.

### List Processing

TurboDOS maintains its dynamic structures as threaded lists with bidirectional linkages. This technique permits a node to be added or deleted anywhere in a list without searching. The list head and each list node have a two- word linkage (forward and backward pointers).

List manipulation is coded in this manner:

```
        .LOC  .DATA.#  ;data segment
;list head (linkage initialized empty)
LSTHED: .WORD LSTHED   ;forward pointer
        .WORD LSTHED   ;backward pointer

;list node (linkage not initialized)
LSTNOD: .WORD 0        ;forward pointer
        .WORD 0        ;backward pointer
        .BYTE [128]0   ;contents of node

        .LOC  .PROG.#  ;program segment
;code to add node to end of list
        LXI   H,LSTHED ;HL=head address
        LXI   D,LSTNOD ;DE=node address
        CALL  LNKEND#  ;link to list end

;code to unlink node from list
        LXI   H,LSTNOD ;HL=node address
        CALL  UNLINK#  ;unlink node

;code to add node to beginning of list
        LXI   H,LSTHED ;HL=head address
        LXI   D,LSTNOD ;DE=node address
        CALL  LNKBEG#  ;link to list beg.
```

### Task Dispatching

TurboDOS incorporates a flexible, efficient mechanism for dispatching the Z80 processor among various competing processes. In coding drivers for TurboDOS, you must take extreme care to use the dispatcher correctly in order to attain maximum system performance.

The dispatcher allows one process to wait for some event (for example, data-available or seek-complete) while allowing other processes to use the processor. For each such event, you must define a three-word structure called a "semaphore".

A semaphore consists of a count-word followed by a two-word list head. The count-word is used by the dispatcher to keep track of the status of the event. (At present, only the LSB of the count word is used, supporting counts in the range -128 to +127.) The list head anchors a threaded list of processes waiting for the event to occur.

Two primitive operations operate on a semaphore: waiting for the event to occur (WAIT#), and signalling that the event has occurred (SIGNAL#). They are coded in this following manner:

```
;this semaphore represents some event
EVENT:  .WORD 0        ;semaphore count
        .WORD EVENT+2  ;semaphore f-ptr
        .WORD EVENT+2  ;semaphore b-ptr

;wait for the event to occur
        LXI   H,EVENT  ;HL=semaphore addr
        CALL  WAIT#    ;wait for event

;signal that event has occurred
        LXI   H,EVENT  ;HL=semaphore addr
        CALL  SIGNAL#  ;signal event
```

Whenever a process waits on a semaphore, WAIT# decrements the semaphore's count-word. Thus, a negative count -N signifies that there are N processes waiting for the event to occur. Whenever an event is signalled, SIGNAL# increments the semaphore count-word and awakens the process that has been waiting longest.

If an event is signalled but no process is waiting for it, then SIGNAL# increments the count-word to a positive value. Thus, a positive count N signifies that there have been N occurrences of the event for which no process was waiting. In this case, the next N calls to WAIT# on that semaphore will return immediately without waiting.

Sometimes it is necessary for a process to wait for a specific time interval (for example, a motor-start delay or carriage-return delay) rather than for a specific event. TurboDOS provides a delay facility (DELAY#) that permits other processes to use the Z80 while one process is waiting for such a timed delay. Delay intervals are specified as some number of "ticks". A tick is an implementation-defined interval, usually 1/50 or 1/60 of a second. Delays are coded thus:

```
;delay for one-tenth of a second
        LXI   H,6      ;HL=delay in ticks
        CALL  DELAY#   ;delay process
```

Accuracy of delays is usually plus-or-minus one tick. A delay of zero ticks may be specified to relinquish the processor to other processes on a "courtesy" basis.

All driver delays should be accomplished via WAIT# or DELAY#, _never_ by spinning in a loop.

### Interrupt Service

Dispatching is especially efficient when used with interrupt-driven devices. Usually, the interrupt service routine just calls SIGNAL# to signal the interrupt-associated event.

Most interrupt service routines should exit via the usual EI/RETI sequence. However, some periodic interrupt (usually a 50 or 60 hertz clock interrupt) should have an interrupt service routine that exits by jumping to the dispatcher entrypoint ISRXIT# (without enabling interrupts) to provide periodic time-slicing of processes. To avoid excessive dispatcher overhead, don't use ISRXIT# more than about 60 times per second.

It is good programming practice for interrupt service routines to set up an auxilliary stack, in order to avoid the possibility of overflowing the stack area of some transient program. TurboDOS provides a standard interrupt stack area INTSTK# and stack pointer save location INTSP#. A simple interrupt service routine might be coded like this:

```
DEVISR: SSPD  INTSP#   ;save user SP
        LXI   SP,INTSTK#  ;SP=aux stack
        PUSH  PSW      ;save registers
        PUSH  B        ;  "      "
        PUSH  D        ;  "      "
        PUSH  H        ;  "      "
        IN    PORT     ;reset interrupt
        LXI   H,EVENT  ;HL=semaphore addr
        CALL  SIGNAL#  ;signal event
        POP   H        ;restore registers
        POP   D        ;   "        "
        POP   B        ;   "        "
        POP   PSW      ;   "        "
        LSPD  INTSP#   ;restore user SP
        EI             ;enable interrupts
        RETI           ;return from int.
```

### Poll Routines

Devices incapable of interrupting the Z80 have to be polled by the driver. The dispatcher maintains a threaded list of poll routines, and executes them every dispatch. The function of each poll routine is to check the status of its device, and to signal the occurrence of some event (for example, data- available) when it occurs. The routine LNKPOL# links a poll routine onto the poll list, and UNLINK# removes it.

A poll routine must be coded so that it will not signal the occurrence of a particular event more than once. The best way to assure this is for the poll routine to unlink itself from the poll list as soon as it has signalled the event. An example:

```
EVENT:  WORD  0        ;semaphore
        WORD  EVENT+2
        WORD  EVENT+2

;driver waits for event
        LXI   D,POLNOD ;DE=poll node addr
        CALL  LNKPOL#  ;activate poll rtn
        CALL  POLRTN   ;optional pretest
        LXI   H,EVENT  ;HL=semaphore addr
        CALL  WAIT#    ;wait for event
          :

;poll routine signals event when detected
POLNOD: .WORD 0        ;poll rtn linkage
        .WORD 0        ;  "   "     "
POLRTN: IN    PORT     ;get device status
        ANI   MASK     ;did event occur?
        RZ             ;if not, exit
        LXI   H,EVENT  ;HL=semaphore addr
        CALL  SIGNAL#  ;signal event
        LXI   H,POLNOD ;HL=linkage addr
        CALL  UNLINK#  ;unlink poll rtn
        RET            ;all done
```

### Mutual Exclusion

TurboDOS is fully re-entrant at the process and kernel levels. However, most driver modules are not coded re-entrantly (since most peripheral devices can only do one thing at a time). Consequently, most drivers must make use of a mutual-exclusion interlock to prevent TurboDOS from invoking them re-entrantly.

This is very easy to accomplish using the basic semaphore mechanism of the dispatcher. It is only necessary to define a semaphore with its count-word initialized to 1 (instead of 0). Mutual exclusion may then be accomplished by calling WAIT# upon entry and SIGNAL# upon exit. An example:

```
;mutual-exclusion semaphore
MXSPH:  .WORD 1        ;count-word=1!
        .WORD MXSPH+2
        .WORD MXSPH+2

DRIVER: LXI   H,MXSPH  ;HL=semaphore addr
        CALL  WAIT#    ;wait if in-use
          :

          :
        LXI   H,MXSPH  ;HL=semaphore addr
        CALL  SIGNAL#  ;unlock mut-excl
        RET            ;done
```

### Interrupt Status

To permit reliable testing of the interrupt status (enabled or disabled) of the Z80 CPU, TurboDOS provides the subroutine TSTIFF#. It is called with no arguments, and returns with the carry-flag set if and only if interrupts are disabled.

### Sample Driver Using Interrupts

Here is a simple device driver for an interrupt-driven serial input device. It illustrates coding techniques discussed so far:

```
MXSPH:  .WORD 1        ;MX semaphore
        .WORD MXSPH+2
        .WORD MXSPH+2
RDASPH: .WORD 0        ;RDA semaphore
        .WORD RDASPH+2
        .WORD RDASPH+2
CHRSAV: .BYTE 0        ;saved input char
;device driver main code
INPDRV::LXI   H,MXSPH  ;HL=MX semaph addr
        CALL  WAIT#    ;lock MX
        EI             ;need ints enabled
        LXI   H,RDASPH ;HL=semaphore addr
        CALL  WAIT#    ;wait data avail
        LDA   CHRSAV   ;get input char
        PUSH  PSW      ;save on stack
        LXI   H,MXSPH  ;HL=MX semaph addr
        CALL  SIGNAL#  ;unlock MX
        POP   PSW      ;return char in A
        RET            ;done
;interrupt service routine
INPISR::SSPD  INTSP#   ;save user's SP
        LXI   SP,INTSTK#  ;SP=aux stack
        PUSH  PSW      ;save registers
        PUSH  B        ;  "      "
        PUSH  D        ;  "      "
        PUSH  H        ;  "      "
        IN    PORT     ;get input char
        STA   CHRSAV   ;save for driver
        LXI   H,RDASPH ;HL=semaphore addr
        CALL  SIGNAL#  ;signal data avail
        POP   H        ;restore registers
        POP   D        ;   "        "
        POP   B        ;   "        "
        POP   PSW      ;   "        "
        LSPD  INTSP#   ;restore user SP
        EI             ;enable interrupts
        RETI           ;return from int.
```

### Sample Driver Using Polling

Here is a simple device driver for non-interrupting serial input device. It illustrates how polling is used:

```
MXSPH:  .WORD 1        ;MX semaphore
        .WORD MXSPH+2
        .WORD MXSPH+2
RDASPH: .WORD 0        ;RDA semaphore
        .WORD RDASPH+2
        .WORD RDASPH+2
CHRSAV: .BYTE 0        ;saved input char
;device driver main code
INPDRV::LXI   H,MXSPH  ;HL=MX semaph addr
        CALL  WAIT#    ;lock MX
        LXI   D,POLNOD ;DE=poll rtn node
        CALL  LNKPOL#  ;activate poll rtn
        CALL  POLRTN   ;optional pretest
        LXI   H,RDASPH ;HL=semaphore addr
        CALL  WAIT#    ;wait data avail
        LDA   CHRSAV   ;get input char
        PUSH  PSW      ;save on stack
        LXI   H,MXSPH  ;HL=MX semaph addr
        CALL  SIGNAL#  ;unlock MX
        POP   PSW      ;return char in A
        RET            ;done
;device poll routine with linkage
POLNOD: .WORD 0        ;poll rtn linkage
        .WORD 0
POLRTN: IN    STATUS   ;get device status
        ANI   MASK     ;data available?
        RZ             ;if not, exit
        IN    DATA     ;get input char
        STA   CHRSAV   ;save for driver
        LXI   H,RDASPH ;HL=semaphore addr
        CALL  SIGNAL#  ;signal data avail
        LXI   H,POLNOD ;HL=linkage addr
        CALL  UNLINK#  ;unlink poll rtn
        RET            ;done
```

### Special Segments

In addition to the usual code and data segments, GEN command supports three special location counters (common blocks):

| M80/RMAC | PASM | Description |
|---|---|---|
| ?INIT? | .INIT.# | Initialization code |
| ?PAGE? | .PAGE.# | Page-boundary aligned |
| ?BANK? | .BANK.# | Banked-memory common |

### ?INIT? Segment

In coding driver modules, you will often find a considerable amount of initialization code that is executed only once at cold-start and never needed again. By assembling such code under ?INIT? (.INIT.# using PASM), it will be loaded and executed in lower memory (TPA), and will not occupy space in the resident operating system.

### ?PAGE? Segment

Sometimes you may need to force a segment of code or data to begin on a 256-byte page boundary. Examples are the simulated CP/M BIOS branch table, and interrupt vectors for Z80 interrupt mode 2. By assembling under ?PAGE? (.PAGE.# using PASM), the segment is guaranteed to be page-aligned.

### ?BANK? Segment

In banked-memory implementations, you need to be able to place certain code and data in the topmost part of memory which is common to both banks (not switched). Anything assembled under ?BANK? (.BANK.# using PASM) will be assigned to this common region (as specified by the ;Kxxxx option on the GEN command).

### Inter-Process Messages

To pass messages from one process to another, a five-word structure called a "message node" is used. A message node consists of a three- word semaphore followed by a two-word message list head. Routines are provided for sending messages to a message node (SNDMSG#), and receiving messages from a message node (RCVMSG#). Typically, the sending process allocates a memory segment in which to build the message, and the receiving process deallocates the segment after reading the message. The first two words of each message must be reserved for a list-processing linkage. Coding is done in this manner:

```
;message node
MSGNOD: .WORD 0        ;semaphore part
        .WORD MSGNOD+2 ;    "       "
        .WORD MSGNOD+2 ;    "       "
        .WORD MSGNOD+6 ;message list head
        .WORD MSGNOD+6 ;   "      "    "

;one process allocates/builds/sends msg
        LXI   H,12+4   ;HL=message size+4
        CALL  ALLOC#   ;allocate segment
        PUSH  H        ;save segment addr
          :            ;build msg in seg
        POP   D        ;DE=message addr
        LXI   H,MSGNOD ;HL=msg node addr
        CALL  SNDMSG#  ;send message

;other process reads/deallocates message
        LXI   H,MSGNOD ;HL=msg node addr
        CALL  RCVMSG#  ;receive message
        PUSH  H        ;save message addr
          :            ;process message
        POP   H        ;HL=segment addr
        CALL  DEALOC#  ;deallocate seg
```

### Console Routines

TurboDOS includes several handy console I/O subroutines which may be called from within driver modules as illustrated:

```
;raw console I/O routines
        CALL  CONST#   ;get status in A
        ORA   A        ;input char avail?
        RZ             ;if not, exit
        CALL  CONIN#   ;get input in A
        CALL  UPRCAS#  ;make upper-case
        MOV   C,A      ;C=character
        CALL  CONOUT#  ;output chr from C

;message output routines
;last char of message has sign-bit set
        CALL  DMS#     ;output following
        .ASCIS "This is a message"
        LXI   H,MSGADR ;HL=message addr
        CALL  DMSHL#   ;output msg @ HL

;binary-to-decimal output routine
        LXI   H,31416  ;HL=word value
        CALL  DECOUT#  ;displays decimal
```

### Sign-On Message

You may add your own custom sign-on message to TurboDOS. Your message will be displayed at cold-start immediately following the normal TurboDOS sign-on and copyright notice.

Your sign-on message must be coded as an ASCII character string terminated with a $ delimiter, and labelled with the public entry symbol USRSOM. An example:

```
USRSOM::.ASCII [0DH] [0AH]
        .ASCII "Implementation by "
        .ASCII "Trigon Computer Corp."
        .ASCII "$"
```

### Resident Process

You can code a resident process that runs in the background concurrent with other system activities, and link it into TurboDOS. The create-process subroutine CRPROC# may be called to create such a process at cold-start as shown:

```
        .LOC  .INIT.#  ;init code
HDWNIT::LXI   H,64     ;HL=workspace size
        CALL  ALLOC#   ;alloc workspace
                       ;HL=workspace addr
        LXI   D,MYPROC ;DE=entrypoint add
        CALL  CRPROC#  ;create process
          :

        .LOC  .PROG.#  ;code segment
MYPROC: INR   COUNT(Y) ;increment counter
        LXI   D,60*60  ;1 minute in ticks
        MVI   C,2      ;T-function 2
        CALL  OTNTRY#  ;delay 1 minute
        JMP   MYPROC   ;loop forever
```

CRPROC# automatically allocates a TurboDOS process area (address appears in register X) and a stack area (address appears in SP). If the process requires a re-entrant workspace, it should be allocated with ALLOC# and passed to CRPROC# in HL (as shown above), and will appear to the new process in register Y.

The resident process must make all operating system requests by calling OCNTRY# or OTNTRY# with a C-function or T-function number register C. It _must not_ call location 0005H or 0050H in the base page, nor make direct calls on kernel routines such as WAIT#, SIGNAL#, DELAY#, SNDMSG#, RCVMSG#, ALLOC#, and DEALOC#.

A resident process is not attached to a console, so any console I/O requests will be ignored.

You can do file processing within a resident process, using the normal C-functions open, close, read, write, and so forth, called via OCNTRY#. First, however, you must remember to warm-start with C-function 0 (OCNTRY#), and then log-on with T-function 14 (OTNTRY#).

A resident process must always be coded to preserve the contents of index register X, which Turbodos relies upon as a pointer to its process area. The process may use all other registers as desired.

### User-Defined Function

The User-Defined Function (T-function 41) provides a means of adding your own special functions to the normal TurboDOS repertoire of C-functions and T-functions. To do this, you simply create a function processor subroutine with the public entrypoint symbol USRFCN.

Whenever a program invokes T-function 41, TurboDOS transfers control to your USRFCN routine. On entry, register BC contains the address of the 128-byte record area passed from the caller's current DMA address, and registers DE and HL contain whatever values the caller loaded into them. Your USRFCN routine may return data to the caller in the 128-byte record area (address in BC at entry) and in any of the registers A-B-C-D-E-H-L.

Architecturally, your USRFCN routine is inside the TurboDOS kernel. Consequently, it may call kernel subroutines directly. Any calls to C-functions and T-functions must therefore be made by means of two special recursive entrypoints: XCNTRY# and XTNTRY#.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
