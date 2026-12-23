[TurboDOS 1.4 8086 Implementor's Guide](README.md)

# Chapter 4: Coding Conventions

This section is devoted to in-depth discussion of TurboDOS internal coding conventions, aimed at the systems programmer writing hardware-dependent drivers or resident processes. All coding examples and driver listings in this document make use of the TurboDOS 8086 assembler TASM.

### Undefined External References

To allow various TurboDOS modules to be included or omitted at will, TLINK automatically resolves all undefined external references to the default names "UndCode" (for code references) and "UndData" (for data references). The common subroutine module COMSUB contains the following:

```
        LOC   Data#    ;data segment
UndData::              ;undefined data
        WORD  0,0

        LOC   Code#    ;code segment
UndCode::              ;undefined code
        XOR   AL,AL    ;zero AL & flags
        RET            ;return
```

Thus, it is always safe to load or call an external name, whether or not it is present at TLINK time. It is bad form to store into an undefined external name, however!

### Memory Allocation

A common memory management module MEMMGR provides dynamic allocation and deallocation of memory space required for disk and message buffers, print queues, file and record locks, do-file nesting, and so forth. TurboDOS reserves a region of memory for such dynamic workspace, located immediately above the TurboDOS resident. The length of this area (in paragraphs) is determined by the patchable parameter OSMLEN. Memory segments are allocated downward from the top of the reserved region. Deallocated segments are concatenated with any neighbors and threaded on a free-memory list. A best-fit algorithm is used to reduce memory fragmentation.

Allocation and deallocation requests are coded in this manner:

```
;code to allocate a memory segment
        MOV   BX,=36  ;BX=segment size
        CALL  ALLOC#  ;allocate segment
        TEST  AL,AL   ;alloc successful?
        JNZ   ERROR   ;NZ -> not enuf mem
        PUSH  BX      ;else, BX=&segment
          :
;code to deallocate a memory segment
        POP   BX      ;BX=&segment
        CALL  DEALOC# ;deallocate segment
```

ALLOC# prefixes each allocated segment with a word containing the segment length, so that DEALOC# can tell how much memory is to be deallocated. ALLOC# does not zero the newly- allocated segment.

### List Processing

TurboDOS maintains its dynamic structures as threaded lists with bidirectional linkages. This technique permits a node to be added or deleted anywhere in a list without searching. The list head and each list node have a two- word linkage (forward and backward pointers).

List manipulation is coded in this manner:

```
        LOC   Data#    ;data segment
;list head (linkage initialized empty)
LSTHED: WORD  LSTHED   ;forward pointer
        WORD  LSTHED   ;backward pointer

;list node (linkage not initialized)
LSTNOD: WORD  0        ;forward pointer
        WORD  0        ;backward pointer
        RES   128      ;contents of node

        LOC   Code#    ;program segment
;code to add node to end of list
        MOV   BX,&LSTHED  ;BX=&head
        MOV   DX,&LSTNOD  ;DX=&node
        CALL  LNKEND#  ;link to list end

;code to unlink node from list
        MOV   BX,&LSTNOD ;BX=&node
        CALL  UNLINK#  ;unlink node

;code to add node to beginning of list
        MOV   BX,&LSTHED ;BX=&head
        MOV   DX,&LSTNOD ;DX=&node
        CALL  LNKBEG#  ;link to list beg.
```

### Task Dispatching

TurboDOS incorporates a flexible, efficient mechanism for dispatching the 8086-family CPU among various competing processes. In coding drivers for TurboDOS, you must take extreme care to use the dispatcher correctly in order to attain maximum system performance.

The dispatcher allows one process to wait for some event (for example, data-available or seek-complete) while allowing other processes to use the processor. For each such event, you must define a three-word structure called a "semaphore".

A semaphore consists of a count-word followed by a two-word list head. The count-word is used by the dispatcher to keep track of the status of the event. (At present, only the LSB of the count word is used, supporting counts in the range -128 to +127.) The list head anchors a threaded list of processes waiting for the event to occur.

Two primitive operations operate on a semaphore: waiting for the event to occur (WAIT#), and signalling that the event has occurred (SIGNAL#). They are coded in this following manner:

```
;this semaphore represents some event
EVENT:  WORD  0        ;semaphore count
        WORD  EVENT+2  ;semaphore f-ptr
        WORD  EVENT+2  ;semaphore b-ptr

;wait for the event to occur
        MOV   BX,&EVENT ;BX=&semaphore
        CALL  WAIT#    ;wait for event

;signal that event has occurred
        MOV   BX,&EVENT ;BX=&sempahore
        CALL  SIGNAL#  ;signal event
```

Whenever a process waits on a semaphore, WAIT# decrements the semaphore's count-word. Thus, a negative count -N signifies that there are N processes waiting for the event to occur. Whenever an event is signalled, SIGNAL# increments the semaphore count-word and awakens the process that has been waiting longest.

If an event is signalled but no process is waiting for it, then SIGNAL# increments the count-word to a positive value. Thus, a positive count N signifies that there have been N occurrences of the event for which no process was waiting. In this case, the next N calls to WAIT# on that semaphore will return immediately without waiting.

Sometimes it is necessary for a process to wait for a specific time interval (for example, a motor-start delay or carriage-return delay) rather than for a specific event. TurboDOS provides a delay facility (DELAY#) that permits other processes to use the CPU while one process is waiting for such a timed delay. Delay intervals are specified as some number of "ticks". A tick is an implementation-defined interval, usually 1/50 or 1/60 of a second. Delays are coded thus:

```
;delay for one-tenth of a second
        MOV   BX,=6    ;BX=delay in ticks
        CALL  DELAY#   ;delay process
```

Accuracy of delays is usually plus-or-minus one tick. A delay of zero ticks may be specified to relinquish the processor to other processes on a "courtesy" basis.

All driver delays should be accomplished via WAIT# or DELAY#, _never_ by spinning in a loop.

### Interrupt Service

Dispatching is especially efficient when used with interrupt-driven devices. Usually, the interrupt service routine just calls SIGNAL# to signal the interrupt-associated event.

Most interrupt service routines should exit via the usual IRET instruction. However, some periodic interrupt (usually a 50 or 60 hertz clock interrupt) should have an interrupt service routine that exits by jumping to the dispatcher entrypoint ISRXIT# to provide periodic time-slicing of processes. To avoid excessive dispatcher overhead, don't use ISRXIT# more than about 60 times per second.

Before calling any TurboDOS support routine (such as SIGNAL#) or referencing any DS- relative data, an interrupt service routine must call the subroutine GETSDS# to set up register DS.

A simple interrupt service routine might be coded like this:

```
DEVISR: PUSH  AX       ;save registers
        PUSH  BX       ;  "      "
        PUSH  CX       ;  "      "
        PUSH  DX       ;  "      "
        PUSH  DS       ;  "      "
        CALL  GETSDS#  ;get system DS
        MOV   BX,&EVENT  ;BX=&semaphore
        CALL  SIGNAL#  ;signal event
        MOV   DX,&EOIR ;DX=&end-of-int
        MOV   AX,=INTN ;AX=interrupt#
        OUT   DX,AX    ;reset interrupt
        POP   DS       ;restore registers
        POP   DX       ;   "        "
        POP   CX       ;   "        "
        POP   BX       ;   "        "
        POP   AX       ;   "        "
        IRET           ;return from int.
```

### Poll Routines

Devices incapable of interrupting the CPU have to be polled by the driver. The dispatcher maintains a threaded list of poll routines, and executes them every dispatch. The function of each poll routine is to check the status of its device, and to signal the occurrence of some event (for example, data- available) when it occurs. The routine LNKPOL# links a poll routine onto the poll list, and UNLINK# removes it.

> **Update (TurboDOS 1.43 release bulletin):** The poll routine linkage must now be in the data segment, and must be followed by a third word pointing to the poll routine code (for example, `POLNOD: WORD 0,0,&POLRTN`). Before 1.43 the two-word linkage sat immediately before the poll routine code. Drivers must also not rely on the old 8080 memory model (for example, by assuming CS=DS). If you have trouble bringing up TurboDOS 1.43, a driver coding problem of this sort is the most likely cause. Z80 drivers do not need these changes.

A poll routine must be coded so that it will not signal the occurrence of a particular event more than once. The best way to assure this is for the poll routine to unlink itself from the poll list as soon as it has signalled the event. An example:

```
        LOC   Data#    ;data segment
EVENT:  WORD  0        ;semaphore
        WORD  EVENT+2
        WORD  EVENT+2
POLNOD: WORD  0,0,&POLRTN ;poll rtn linkage

        LOC   Code#    ;code segment
;driver waits for event
        MOV   DX,&POLNOD ;DX=&poll node
        CALL  LNKPOL#  ;activate poll rtn
        CALL  POLRTN   ;optional pretest
        MOV   BX,&EVENT  ;BX=&semaphore
        CALL  WAIT#    ;wait for event
          :

;poll routine signals event when detected
POLRTN: IN    AL,=STAT ;AL=device status
        TEST  AL,=MASK ;did event occur?
        JZ    __X      ;if not, exit
        MOV   BX,&EVENT  ;BX=&semaphore
        CALL  SIGNAL#  ;signal event
        MOV   BX,&POLNOD ;BX=&poll node
        CALL  UNLINK#  ;unlink poll rtn
__X:    RET            ;all done
```

### Mutual Exclusion

TurboDOS is fully re-entrant at the process and kernel levels. However, most driver modules are not coded re-entrantly (since most peripheral devices can only do one thing at a time). Consequently, most drivers must make use of a mutual-exclusion interlock to prevent TurboDOS from invoking them re-entrantly.

This is very easy to accomplish using the basic semaphore mechanism of the dispatcher. It is only necessary to define a semaphore with its count-word initialized to 1 (instead of 0). Mutual exclusion may then be accomplished by calling WAIT# upon entry and SIGNAL# upon exit. An example:

```
;mutual-exclusion semaphore
MXSPH:  WORD  1        ;count-word=1!
        WORD  MXSPH+2
        WORD  MXSPH+2

DRIVER: MOV   BX,&MXSPH  ;BX=&semaphore
        CALL  WAIT#    ;wait if in-use
          :

          :
        MOV   BX,&MXSPH  ;BX=&semaphore
        CALL  SIGNAL#  ;unlock mut-excl
        RET            ;done
```

### Sample Driver Using Interrupts

Here is a simple device driver for an interrupt-driven serial input device. It illustrates coding techniques discussed so far:

```
MXSPH:  WORD  1        ;MX semaphore
        WORD  MXSPH+2
        WORD  MXSPH+2
RDASPH: WORD  0        ;RDA semaphore
        WORD  RDASPH+2
        WORD  RDASPH+2
CHRSAV: BYTE  0        ;saved input char
POLNOD: WORD  0,0,&POLRTN ;poll rtn linkage

;device driver main code
INPDRV::MOV   BX,&MXSPH  ;BX=&MXsemaphore
        CALL  WAIT#    ;lock MX
        STI            ;need ints enabled
        MOV   BX,&RDASPH ;BX=&semaphore
        CALL  WAIT#    ;wait data avail
        PUSH  CHRSAV   ;stack input char
        MOV   BX,&MXSPH  ;BX=&MXsemaphore
        CALL  SIGNAL#  ;unlock MX
        POP   AX       ;return AL=char
        RET            ;done

;interrupt service routine
INPISR::PUSH  AX       ;save registers
        PUSH  BX       ;  "      "
        PUSH  CX       ;  "      "
        PUSH  DX       ;  "      "
        PUSH  DS       ;  "      "
        CALL  GETSDS#  ;get system DS
        IN    AL,=INPUT  ;get input char
        MOV   CHRSAV,AL  ;save for driver
        MOV   BX,&RDASPH  ;BX=&semaphore
        CALL  SIGNAL#  ;signal data avail
        POP   DS       ;restore registers
        POP   DX       ;   "        "
        POP   CX       ;   "        "
        POP   BX       ;   "        "
        POP   AX       ;   "        "
        IRET           ;return from int.
```

### Sample Driver Using Polling

Here is a simple device driver for non-interrupting serial input device. It illustrates how polling is used:

```
MXSPH:  WORD  1        ;MX semaphore
        WORD  MXSPH+2
        WORD  MXSPH+2
RDASPH: WORD  0        ;RDA semaphore
        WORD  RDASPH+2
        WORD  RDASPH+2
CHRSAV: BYTE  0        ;saved input char

;device driver main code
INPDRV::MOV   BX,&MXSPH  ;BX=&MXsemaphore
        CALL  WAIT#    ;lock MX
        MOV   DX,&POLNOD ;DX=&pollnode
        CALL  LNKPOL#  ;activate poll rtn
        CALL  POLRTN   ;optional pretest
        MOV   BX,&RDASPH ;BX=&semaphore
        CALL  WAIT#    ;wait data avail
        PUSH  CHRSAV   ;stack input char
        MOV   BX,&MXSPH  ;BX=&MXsemaph
        CALL  SIGNAL#  ;unlock MX
        POP   AX       ;return AL=char
        RET            ;done

;device poll routine
POLRTN: IN    AL,=STAT ;get device status
        TEST  AL,=MASK ;data available?
        JZ    __X      ;if not, exit
        IN    AL,=DATA ;get input char
        MOV   CHRSAV,AL  ;save for driver
        MOV   BX,&RDASPH ;BX=&semaphore
        CALL  SIGNAL#  ;signal data avail
        MOV   BX,&POLNOD ;BX=&pollnode
        CALL  UNLINK#  ;unlink poll rtn
__X:    RET            ;done
```

### Inter-Process Messages

To pass messages from one process to another, a five-word structure called a "message node" is used. A message node consists of a three- word semaphore followed by a two-word message list head. Routines are provided for sending messages to a message node (SNDMSG#), and receiving messages from a message node (RCVMSG#). Typically, the sending process allocates a memory segment in which to build the message, and the receiving process deallocates the segment after reading the message. The first two words of each message must be reserved for a list-processing linkage. Coding is done in this manner:

```
;message node
MSGNOD: WORD  0        ;semaphore part
        WORD  MSGNOD+2 ;    "       "
        WORD  MSGNOD+2 ;    "       "
        WORD  MSGNOD+6 ;message list head
        WORD  MSGNOD+6 ;   "      "    "

;one process allocates/builds/sends msg
        MOV   BX,=12+4 ;BX=message size+4
        CALL  ALLOC#   ;allocate segment
        PUSH  BX       ;save &segment
          :            ;build msg in seg
        POP   DX       ;DX=&segment
        MOV   BX,&MSGNOD ;BX=&msgnode
        CALL  SNDMSG#  ;send message

;other process reads/deallocates message
        MOV   BX,&MSGNOD ;BX=&msgnode
        CALL  RCVMSG#  ;receive message
        PUSH  BX       ;save &segment
          :            ;process message
        POP   BX       ;BX=&segment
        CALL  DEALOC#  ;deallocate seg
```

### Console Routines

TurboDOS includes several handy console I/O subroutines which may be called from within driver modules as illustrated:

```
;raw console I/O routines
        CALL  CONST#   ;get status in AL
        TEST  AL,AL    ;input char avail?
        JZ    __X      ;if not, exit
        CALL  CONIN#   ;get input in AL
        CALL  UPRCAS#  ;make upper-case
        MOV   CL,AL    ;char to CL
        CALL  CONOUT#  ;output char in CL

;message output routines
;message must be null-terminated
        CALL  DMS#     ;output following
MSG:    BYTE  "This is a test message\0"
        MOV   BX,&MSG  ;BX=&message
        CALL  DMSBX#   ;output msg *BX

;binary-to-decimal output routine
        MOV   BX,=31416  ;BX=word value
        CALL  DECOUT#  ;displays decimal
```

### Sign-On Message

You may add your own custom sign-on message to TurboDOS. Your message will be displayed at cold-start immediately following the normal TurboDOS sign-on and copyright notice.

Your sign-on message must be coded as an ASCII character string terminated with a $ delimiter, and labelled with the public entry symbol USRSOM. An example:

```
USRSOM::BYTE   0x0D, 0x0A
        BYTE   "Implementation by "
        BYTE   "Trigon Computer Corp."
        BYTE   "$"
```

### Resident Process

You can code a resident process that runs in the background concurrent with other system activities, and link it into TurboDOS. The create-process subroutine CRPROC# may be called to create such a process at cold-start as shown:

```
HDWNIT::MOV   BX,=128  ;BX=workspace size
        CALL  ALLOC#   ;alloc workspace
                       ;BX=&workspace
        MOV   DX,&MYPROC ;DX=&entrypoint
        CALL  CRPROC#  ;create process
          :

MYPROC: INC   COUNT[DI]  ;increment count
        MOV   DX,=60*60  ;ticks/minute
        MOV   CL,=2    ;T-function 2
        CALL  OTNTRY#  ;delay 1 minute
        JMP   MYPROC   ;loop forever
```

CRPROC# automatically allocates a TurboDOS process area (address appears in register SI) and a stack area (address appears in SP). If the process requires a re-entrant workspace, it should be allocated with ALLOC# and passed to CRPROC# in BX (as shown above), and will appear to the new process in register DI.

The resident process must make all operating system requests by calling OCNTRY# or OTNTRY# with a C-function or T-function number in register CL. It _must not_ execute INT 0xE0 or INT 0xDF, nor make direct calls on kernel routines such as WAIT#, SIGNAL#, DELAY#, SNDMSG#, RCVMSG#, ALLOC#, and DEALOC#.

A resident process is not attached to a console, so any console I/O requests will be ignored.

You can do file processing within a resident process, using the normal C-functions open, close, read, write, and so forth, called via OCNTRY#. First, however, you must remember to warm-start with C-function 0 (OCNTRY#), and then log-on with T-function 14 (OTNTRY#).

A resident process must always be coded to preserve the contents of index register SI, which Turbodos relies upon as a pointer to its process area. The process may use all other registers as desired.

### User-Defined Function

The User-Defined Function (T-function 41) provides a means of adding your own special functions to the normal TurboDOS repertoire of C-functions and T-functions. To do this, you simply create a function processor subroutine with the public entrypoint symbol USRFCN.

Whenever a program invokes T-function 41, TurboDOS transfers control to your USRFCN routine. On entry, ES:CX contains the address of the 128-byte record area passed from the caller's current DMA address, and registers BX and DX contain whatever values the caller loaded into them. Your USRFCN routine may return data to the caller in the 128-byte record area (address in CX at entry) and in any of the registers AL-BX-CX-DX.

Architecturally, your USRFCN routine is inside the TurboDOS kernel. Consequently, it may call kernel subroutines directly. Any calls to C-functions and T-functions must therefore be made by means of two special recursive entrypoints: XCNTRY# and XTNTRY#.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
