[All manuals](README.md)

# TurboDOS Utilities

_Revision 1 of January 13, 1986. Covers the ATTACH, CAPTURE and RESET utilities._

_Part of the Second Edition, with Release 1.43 updates, 2026 by Lodden Services, LLC._

## 1  ATTACH utility

The ATTACH utility allows one TurboDOS processor to attach it's console resource to another processor. Both consoles become one with operations performed with the processor attached to. The remote processor's operating system can be configured without a regular console driver, thus allowing it only to be operated with ATTACH.

ATTACH allows the use of a network identification file NETID.SYS is which processors can be referenced by name. NETID.SYS may exist as a global file in user area 0. One processor name and network address is allowed on each line in the NETID.SYS file.

```
MASTER,0,0
REMOTE,2,1
SLAVE16,0,9
```

ATTACH is a two part utility, the program and the resident driver. The resident driver must be GENed into processor operating systems that you wish to ATTACH to. The resident driver CONRMU is distributed in both Z80 (.REL file) and 8086 (.O file) form. Please refer to the installation notes at the end of this guide.

**IMPORTANT NOTE:**  
The resident portion CONRMU must appear before your normal console driver, if any. This allows CONRMU to be referenced as CONDRA and call your normal driver through CONDRB entry point.

The utility is distributed in both Z80 (.COM file) and 8086 (.CMD file) form. Both are identical in command line specifications. The instructions here can be applied to any processor attaching to any other processor. ATTACH command line options follow a method to determine the network address of the processor to attach to. The full network address, the slave node number, or the default processor without any options can be selected.

**ATTACH**  
Executing the utility with no arguments will assume that you wish to attach to node 0 of the local cicuit. This usually is the master processor in bus oriented systems.

**ATTACH node#**  
One decimal argument is assumed to be another bus slave node on the local circuit.

**ATTACH ckt#,node#**  
Two decimal arguments can specify any TurboDOS network address for full flexibility in describing the remote processor's address. This can require complex network drivers and the patching of forwarding tables to work properly accress the local area network.

**ATTACH name**  
Any string which does not begin with a decimal number will be looked up in NETID.SYS. If found, the network address specified in the file will be used. If not found, an error is reported.

**ATTACH ?**  
This will display a quick help menu to remind you of the command line formats presented here.

Once your ATTACHed to the remote processor, both consoles will operate as one. Input from either console is the same, and the output is directed to both. One processor (the remote) is used to execute programs and other (the local) is executing the ATTACH utility.

```
Console now attached to remote processor [c,n]
```

Further ATTACHes by executing the utility in the remote are prohibited to avoid feedback loops that could arise, and it will display an error which shows the current local remote processor interconnect.

```
Console currently attached [c,n] to [c,n]
                                      ^--- remote processor
                             ^------------ local processor
```

A new substitute key is assigned as the attention character for the remote TurboDOS and it's patchable in the utility, see below. When your ATTACHed, other processors will receive an error if they attemp an ATTACH with the remote processor.

```
Remote processor [c,n] already attached
```

They can however, ATTACH themselvs to the local processor executing the attach utility, thus creating a chain of consoles displaying I/O from one processor. This should be avoided because it gets pretty confusing not to mention jerky with I/O response considering the amount of network traffic.

Your local processor's attention break sequence (ATNCHR and CTRL- C keys) will abort the utility and disconnect you from the remote processor.

```
Console now attached to local processor [c,n]
```

Attach features automatic protection against crashes in either the local or remote processors. If the local processor crashes, the remote senses this and automatically terminates the connect session. It can then be ATTACHed to by the same or other processors after a short sensing delay. If the remote processor crashes, the local senses this and terminates the utility. This type of crash may require a keyboard reset for the local processor.

Other errors from the utility help to identify installation and network routing problems. The following error message:

```
Network Error with remote processor [c,n]
```

This error indicates that the utility's user defined request never reached the remote processor through the network. This can be due to a few reasons, such as NETSVC not present in remote processor, or NETREQ, MSGFMT, and NETLOD not present in a master processor.

```
User functions not present in remote processor [c,n]
```

This error message indicates that the console driver CONRMU and/or USRSUP modules have not been installed in the remote processor. All TurboDOS modules are correct for accessing through the network.

The attach utility contains two bytes and one word that can be patched by the user to custom tailor it's operation. In the following descriptions, the Z80 patch locations and 8086 patch locations are all shown in hexidecimal. Patching the utility can be accomplished with either MONITOR or TBUG.

### ATTACH.COM - Z80 version

```
0103      BYTE 07        - Bell character used by utility.
0104      BYTE 1F        - Break character for remote processor.
0105      WORD FFFF      - Default remote processor address.
```

### ATTACH.CMD - 8086 version

```
CS:0104   BYTE 07        - Bell character used by utility.
CS:0105   BYTE 1F        - Break character for remote processor.
CS:0106   WORD FFFF      - Default remote processor address.
```

The break character definition must be a different character than the one being recognized by the local processor. If not, you cannot transmit the break character to the remote processor.

The default remote processor address is used when no explicit network address is supplied on the command line. When left at it's default value of FFFF, the local processor circuit (that returned by C-Function 12) is substituted as the default circuit and 0 is substituted for the default node.

## 2  CAPTURE utility

Quite often it is nice to begin a long operation with a program or execute a number of programs with a DO file, do something else while the program(s) are executing, then return to check on problems and errors. TurboDOS, outstanding in flexibility, can do this already by echoing console output (ATNCHR+Ctrl-P) to either a printer or spool file. This works nicely, unless your job is to spool with the printer in your programming. The CONSOLE capture utility was created to fill this void.

Console output capturing is extremely easy to use and is present is all pre-configurations of TurboDOS systems. The system must contain the resident portion of the code (known as CONCCU) and a utility program (known as CAPTURE) is used to enable or disable the capturing of console output. Please refer to the installation notes at the end of this guide.

Console output is collected into files created with the name "-CONOUT-" and the type being a number from "001" to "999". This is similar but not identical to way TurboDOS manages spooler files for printing. Each collection file reflects console output from the time it was enabled to the time it was disabled.

CAPTURE will recognize two commands on the command line.

```
CAPTURE ON     - to begin collection of output
CAPTURE OFF    - to end collection of output
```

When the current mode is set, the message "Console output capture ON" or "Console output capture OFF" is displayed. Any other type of command line will display an error message and quick instructions for CAPTURE.

When console capture mode is set ON, the current user/drive area is passed to the resident code for creation of the capture file. During the time capture mode is on, the capture file is open and ready to be written to. TurboDOS will disallow changes on this drive until capture mode is set OFF and the file closed.

An attemp to switch into either mode when it is the current mode will result in either error message "Console output capture already ON" or "Console output capture already OFF".

Errors that result from the resident portion of the code not being able to create or close the capture file will result in the error message "Cannot set capture mode ON" or "Cannot set capture mode OFF". These can occur when loged into drives that are not ready, or become not ready during capture operation. Switching capture ON or OFF can be easily installed into existing batch files for automatic monitoring.

CAPTURE capabilities can be very powerful when coupled with ATTACH features to begin a job on a remote processor with output captured, then detach to your local processor to continue with other work.

Other errors

```
Local user functions not present in system
```

This message is displayed if the processor executing CAPTURE does not contain the resident portion of the utility. This will also occur if the user support module USRSUP is not present in the system.

```
Local user function error
```

All user functions provided in this implementation return basic condition status in a register after every call. Although extremely rare, this message indicates an error with the resident portion of the utility.

The CAPTURE utility contains one byte that may be patched by the user to custom tailor it's operation. In the following descriptions, the Z80 patch locations and 8086 patch locations are all shown in hexidecimal. Patching the utility can be accomplished with either MONITOR or TBUG.

### CAPTURE.COM - Z80 version

```
0103      BYTE 07        - Bell character used by utility.
```

### CAPTURE.CMD - 8086 version

```
CS:0104   BYTE 07        - Bell character used by utility.
CS:0105   BYTE 1F        - Break character for remote processor.
CS:0106   WORD FFFF      - Default remote processor address.
```

## 3  RESET utility

Also available with these utility programs is the ability to reset remote slave from the master or other slaves. This feature is most useful with system configurations of remote batch Z80 slaves. If the slave crashes or becomes caught in a continuous loop, the only recourse may be to reset and begin again. Another slave reset sequence is usually available from your local console.

RESET allows the use of a network identification file NETID.SYS is which processors can be referenced by name. NETID.SYS may exist as a global file in user area 0. One processor name and network address is allowed on each line in the NETID.SYS file.

```
MASTER,0,0
REMOTE,2,1
SLAVE16,0,9
```

RESET is another two part utility using a portion of it's programming resident with the operating system. The resedent portion of RESET is known as the reset user module RSTUSR shown in the configuration section of this guide. The utility portion, known as RESET, is distributed in Z80 .COM and 8086 .CMD form. It's command line usage is covered here. Please refer to the installation notes at the end of this guide.

RESET command line options follow a method to determine the network address of the processor you wish to reset. The full network address or the slave node number can be specified on the command line. The local processor is reset in the absence of any specification on the command line.

**RESET**  
Executing the utility without arguments will assume that you wish to reset the local processor. The request to reset is routed locally through user defined functions.

**RESET node#**  
One decimal argument is assumed to be another bus slave node on circuit 1.

**RESET ckt# node#**  
Two decimal arguments can specify any TurboDOS network address for full flexibility in describing the remote processor's address. This can require complex network drivers and the patching of forwarding tables to work properly accross the local area network.

**RESET name**  
Any string which does not begin with a decimal number will be looked up in NETID.SYS. If found, the network address specified in the file will be used. If not found, an error is reported.

**RESET ?**  
This will display a quick help menu to remind you of the command line formats presented here.

The utility issues a request to reset a processor, which begins a timer inside the processor's operating system. After a timeout count of 5 seconds, interrupts are disabled and the processor is halted. This causes the periodic check performed by the master to fail on the next attemp, and the master will reset the slave and download the operating system again.

The delay before halting the processor allows the networked user function, if remote, to get it's reply back from the processor. This also gives you a small amount of time to leave the building if you used this utility on a processor where someone was editing a 50 page document.

```
Reset requested with local/remote processor [c,n]
```

These messages are displayed after your reset request has been performed locally or through the network.

```
Reset denied with local/remote processor [c,n]
```

These messages are displayed when the reply from the reset request says that the delay counter has already been started.

Similar to the attach utility, error messages from the reset utility help to identify installation and network routing problems.

```
Network Error with remote processor [c,n]
```

This error indicates that the utility's user defined request never reached a remote processor through the network. This can be caused by a few things, possibly NETSVC not present is a slave system or NETREQ, MSGFMT, or NETLOD absent from the master system.

```
User functions not present in local/remote processor [c,n]
```

This error message indicates that the resident portion of the utility RSTUSR or the TurboDOS module USRSUP are not present in the slave system. However, all TurboDOS are corrent for accessing through the network.

The RESET utility contains one byte that may be patched by the user to custom tailor it's operation. In the following descriptions, the Z80 patch locations and 8086 patch locations are all shown in hexidecimal. Patching the utility can be accomplished with either MONITOR or TBUG.

### RESET.COM - Z80 version

```
0103      BYTE 07        - Bell character used by utility.
```

### RESET.CMD - 8086 version

```
CS:0104   BYTE 07        - Bell character used by utility.
CS:0105   BYTE 1F        - Break character for remote processor.
CS:0106   WORD FFFF      - Default remote processor address.
```

## A  INSTALLATION NOTES

The following is a list of distibuted files and their designated descriptions.

```
ATTACH.COM     - Z80 remote processor ATTACH program.
ATTACH.CMD     - 8086 remote processor ATTACH program.
CONRMU.REL     - Z80 resident remote console module.
CONRMU.O       - 8086 resident remote console module.
```

```
CAPTURE.COM    - Z80 console capture program.
CAPTURE.CMD    - 8086 console capture program.
CONCCU.REL     - Z80 resident console capture module.
CONCCU.O       - 8086 resident console capture module.
```

```
RESET.COM      - Z80 reset request program.
RESET.CMD      - 8086 reset request program.
RSTUSR.REL     - Z80 resident reset request module.
RSTUSR.O       - 8086 resident reset request module.
```

All the resident modules will require the TurboDOS supplied USRSUP module to be installed in the operating system. Each resident utility module occupies one package of user defined functions. USRSUP will support eight packages by default.

For all remote operations, slave operating system will require network service NETSVC to be installed in the operating system. Requests made from master operating systems will require NETREQ and MSGFMT to be present, and in some cases even NETLOD and NETFWD modules. It's not a bad idea, if memory is available, to just include these modules when generating the operating systems.

The resident portion of the ATTACH utility CONRMU MUST be placed before your normal console driver in the GEN file. This allows CONRMU to define the entry point CONDRA and call CONDRB for your local console operations.

NOTE: The ATTACH utility will not react in a smooth fashion if your remote processor (the one GENed with CONRMU) does not contain a real time dispatching clock driver. RTCNUL just does NOT perform dispatching efficiently. Programs that continuously loop on direct I/O status calls (C-Function 6, register E (or DL) set to FF hex) may appear to hang or detach you automatically. These programs include TurboDOS utilities like DIR and CHANGE.

---

_TurboDOS is a trademark of Software 2000, Inc._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
