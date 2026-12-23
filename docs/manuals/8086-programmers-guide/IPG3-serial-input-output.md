[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Chapter 3: Serial Input/Output

### SERIAL I/O

This section describes the TurboDOS facilities that deal with serial input/output (I/O) in connection with consoles, printers, and communications channels.

### Console I/O

TurboDOS provides ten C-functions that permit programs to interact with the user console device. Three kinds of console input/output are supported in TurboDOS: basic I/O, raw I/O, and string I/O.

### Basic Console I/O

Three C-functions provide basic console I/O on a single-character basis:

| C-Fcn | Function Name |
|---|---|
| 1 | Console Input |
| 2 | Console Output |
| 11 | Get Console Status |

The Console Input function waits for a character to be keyed in, echoes the character to the console screen to provide visual confirmation, and returns the character to the calling program.

The Console Output function displays a character on the console screen. It expands horizontal tab characters into spaces, based upon tab stops at every eighth column.

The Get Console Status function checks to see whether or not a console input character is available, and returns a Boolean result.

### Raw Console I/O

Three additional C-functions provide raw console I/O:

| C-Fcn | Function Name |
|---|---|
| 3 | Raw Console Input |
| 4 | Raw Console Output |
| 6 | Direct Console I/O |

The Raw Console Input function is similar to the basic Console Input function, except that input characters are not echoed to the screen. Likewise, the Raw Console Output function is like the basic Console Output function, except that horizontal tabs are not expanded.

The Direct Console I/O function combines the functions of Raw Console Input, Raw Console Output, and Console Status. It is supported only for compatibility with CP/M.

### String Console I/O

The remaining console I/O functions provide input and output of character strings:

| C-Fcn | Function Name |
|---|---|
| 9 | Print String |
| 10 | Read Console Buffer |
| 110 | Get/Set Delimiter |
| 111 | Print Block |

The Print String function outputs a string of characters to the console. The string may be of any length, and is terminated by a reserved delimiter. The delimiter is normally the dollar-sign $ character, but may be changed by means of the Get/Set Delimiter function.

The Print Block function is similar to Print String, except that the string length is passed explicitly so that no delimiter is needed. Both Print String and Print Block expand horizontal tabs.

The Read Console Buffer function reads an entire line of edited input from the console. Characters are accepted from the console and stored in successive memory locations until a carriage-return terminates the line. Input characters are echoed to console output (but, unlike CP/M, tabs are not expanded). Rudimentary editing is supported: backspace or delete characters erase the last typed character, while CTRL-U or CTRL-X erase the entire line.

> **Update (TurboDOS86):** TurboDOS86 systems for PCs have the line editor FANLED, with cursor movement, insertion and recall of the last command line. See "Correcting Errors" in Chapter 1 of the User's Guide.

### Console Identification

Certain multi-user application programs need to identify uniquely the console to which they are attached. TurboDOS supports this requirement with two C-functions:

| C-Fcn | Function Name |
|---|---|
| 12 | Return Version |
| 153 | Get Console Number |

C-function 153 (Get Console Number) is compatible with Concurrent CP/M and MP/M, returning an 8-bit console number. Under TurboDOS, this console number is only guaranteed to be unique in simple (one circuit) networks.

C-function 12 (Return Version) returns a 16- bit network address that is unique even in complex TurboDOS networks.

### Attention Requests

The execution of a program or do-file may be suspended at any time by typing a reserved "attention" character on the console keyboard. In most installations, this is either CTRL-S or BREAK. TurboDOS will "beep" to acknowledge that it has received the attention request.

After an attention request, the interrupted program or do-file will remain suspended until one of the following attention responses is typed:

CTRL-Q (resume) simply restarts execution at the point of interruption.

CTRL-C (abort) cancels execution of the interrupted program or do-file, causes any nested commands and do-files to be disregarded, and returns to the command prompt. An application program may elect to intercept such abort requests, however, by calling T- function 8 (Set Abort Address).

CTRL-P (echo-print) restarts execution and causes all subsequent console output also to be echoed to the printer. A second attention/echo sequence turns off echoing of console output to the printer.

CTRL-L (end-print) restarts execution after signalling the end of the current print job.

### Comm Channel I/O

In order to allow communications-oriented applications programs to be written in a hardware-independent fashion, TurboDOS supports a standard communications channel interface consisting of seven T-functions:

| T-Fcn | Function Name |
|---|---|
| 34 | Get Comm Channel Status |
| 35 | Comm Channel Input |
| 36 | Comm Channel Output |
| 37 | Set Comm Channel Baud Rate |
| 38 | Get Comm Channel Baud Rate |
| 39 | Set Comm Channel Modem Controls |
| 40 | Get Comm Channel Modem Status |

These functions support multiple channels of communications. T-functions 34-36 provide basic single-character comm channel I/O (analogous to raw console I/O). T-functions 37- 38 allow programs to sense or set the comm channel baud rate to any standard speed from 50 to 19,200 baud. T-functions 39-40 allow programs to set modem control signals (RTS, DTR) and to sense modem status signals (CTS, DSR, DCD, RI).

### Printer Output

TurboDOS provides the basic printing functions of CP/M, plus an elaborate concurrent printing facility which offers several modes of print spooling and flexible print routing among multiple printers and print queues. The spooling and routing facilities are completely transparent to application programs.

### Basic Printing

Two C-functions provide the basic means for programs to generate printer output:

| C-Fcn | Function Name |
|---|---|
| 5 | List Output |
| 112 | List Block |

The List Output function outputs a single character to be printed, while the List Block function outputs a character string of specified length. In contrast to console I/O, these print output functions do not expand tabs.

### Control Functions

Four T-functions provide control over the print spooling, de-spooling, and queuing mechanisms of TurboDOS:

| T-Fcn | Function Name |
|---|---|
| 27 | Get/Set Print Mode |
| 28 | Signal End-of-Print |
| 29 | Get/Set De-Spool Mode |
| 30 | Queue a Print File |

The Get/Set Print Mode function controls print routing. Print output may be routed direct to a specified printer, spooled to a specified drive and print queue, displayed on the console, or simply discarded.

The Signal End-of-Print function allows a program to terminate a print job explicitly. In the absence of this function, a print job ends automatically at the conclusion of the program, upon receipt of an end-print attention request from the console, or when a reserved end-of-print character (if defined) appears in the print output stream.

The Get/Set De-Spool Mode function controls background printing (de-spooling). A printer may be assigned to de-spool from a specified queue, or may be placed in an off-line status. Any print job in process may be stopped, resumed, restarted from the beginning, or terminated altogether.

The Queue a Print File function permits a program to queue a print file (or any text file, for that matter) for background printing. The file may be placed on any specified print queue, and may be saved or deleted automatically after printing.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
