[TurboDOS 86 32-Bit Programmer's Guide](README.md)

# Chapter 4: TurboDOS Functions

This section describes the functions that are unique to TurboDOS. All structures are defined in the file tdos386.h, and the name of each is given with the function. Numbers with 16 and 32 bits have their lowest byte first. Fields that are not mentioned are reserved and should be zero.

Functions 230 through 241 use T-functions, which the _8086 Programmer's Guide_ describes in detail. Functions 242 through 247 are new. Function 248 calls T-functions 34 through 40.

### Function 230

**Return Node Information**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 230 (TDOS_NODE_INFO) |
| EDX | &tdos_nodeinfo_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 |

### Explanation

This function fills a structure of 8 bytes with the version of TurboDOS and two numbers that were the serial number up to release 1.43. It uses T-function 12.

| Offset | Length | Description |
|---|---|---|
| 0 | 2 | Origin number, 0 since release 1.44 |
| 2 | 2 | Unit number up to release 1.43, 0 in the releases 1.44 and 1.45. Later systems return the release here, 0x0145 for 1.45 |
| 4 | 1 | Version, 0x14 for TurboDOS 1.4 |
| 5 | 1 | 0x80 if the user has a privileged log-on |

### Function 231

**Return Allocation Information**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 231 (TDOS_ALLOC_INFO) |
| EDX | &tdos_allocinfo_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>0xFFFF if the address is wrong |

### Explanation

This function returns the size of a disk and its free space. It uses T-function 19. Set the drive before the call. The structure has 8 bytes:

| Offset | Length | Description |
|---|---|---|
| 0 | 1 | Drive: 0 for A through 15 for P, or 0xFF for the current drive. On return, the drive that was used |
| 1 | 1 | Block size: 3 for 1K, 4 for 2K, 5 for 4K, 6 for 8K, 7 for 16K<br>plus: bit 7 set if fixed disk, bit 6 set if EXM=0 forced |
| 2 | 1 | Number of blocks in the directory |
| 4 | 2 | Total number of blocks |
| 6 | 2 | Number of free blocks |

### Function 232

**Change Directory**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 232 (TDOS_CHDIR) |
| EDX | &path |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>another number otherwise |

### Explanation

This function changes the current directory of a drive. Only FAT drives and the drives of the Linux file server tdfsd have directories. The path ends with a zero byte, has at most 126 characters, and may start with a drive, such as "B:\SOURCE". Without one, the current drive is used.

Each processor has its own current directory on each drive. The change stays in effect after the program ends. This function does not change the current drive.

### Function 233

**Return Current Directory**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 233 (TDOS_GETCWD) |
| EDX | &tdos_cwd_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>0xFF if the drive has no directories, or is not valid |

### Explanation

Set the drive before the call. The structure has 128 bytes:

| Offset | Length | Description |
|---|---|---|
| 0 | 1 | Drive: 1 for A through 16 for P, or 0 for the current drive. On return, the drive that was used |
| 4 | 124 | On return, the path, such as "\SOURCE", ending with a zero byte |

NOTE: The numbers of the drives start at 1 here, but at 0 in function 231.

### Function 234

**Make Directory**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 234 (TDOS_MKDIR) |
| EDX | &path |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>another number otherwise |

### Explanation

This function makes a new directory. The path has the same form as for function 232.

### Function 235

**Remove Directory**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 235 (TDOS_RMDIR) |
| EDX | &path |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>another number otherwise |

### Explanation

This function removes a directory, which must be empty. On a FAT drive it must not be the current directory of any processor. The path has the same form as for function 232.

### Function 236

**Open File, Return Length**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 236 (TDOS_OPEN_LEN) |
| EDX | &FCB |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>another number otherwise |

### Explanation

This function opens a file and returns its exact length in bytes, as a 32-bit number at offsets 32 through 35 of the FCB. It uses T-function 44. If offset 32 is 1 before the call, the file is opened for reading only. Otherwise it is opened for reading and writing, and other programs may do the same.

The length replaces the current record number, so set offset 32 to zero before you read sequentially.

**Exact lengths:** CP/M disks count the length of a file in records of 128 bytes. FAT drives and tdfsd drives keep the exact length. On other drives, functions 236 and 239 may be successful and return a number without meaning. To be safe, get the number of records with function 35, and use the exact length only if it ends in the last record. LIBC386, FASM and the Zig module do this.

### Function 237

**Make File with Length**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 237 (TDOS_MAKE_LEN) |
| EDX | &FCB |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>another number otherwise |

### Explanation

This function creates a file and opens it for reading and writing. It uses T-function 45. To replace a file, delete the old one first with function 19.

Write the data in records of 128 bytes. Then set the exact length with function 238, and close the file:

```c
static uint8_t fcb[36], dma[128];

memcpy(fcb + 1, "EXACT   TXT", 11);
tdos_bdos(19, (uint32_t)fcb);                /* delete an old file */
tdos_bdos(TDOS_MAKE_LEN, (uint32_t)fcb);
memcpy(dma, text, len);
tdos_bdos(26, (uint32_t)dma);
tdos_bdos(21, (uint32_t)fcb);                /* one record */
memcpy(fcb + 32, &len, 4);
tdos_bdos(TDOS_SET_LEN, (uint32_t)fcb);
tdos_bdos(16, (uint32_t)fcb);
```

### Function 238

**Set File Length**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 238 (TDOS_SET_LEN) |
| EDX | &FCB of an open file, with the length at offsets 32-35 |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>another number otherwise |

### Explanation

This function sets the exact length of an open file in bytes. It uses T-function 48. The length becomes final when the file is closed.

### Function 239

**Return File Length**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 239 (TDOS_GET_LEN) |
| EDX | &FCB of an open file |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>another number otherwise |

### Explanation

This function returns the exact length of an open file at offsets 32 through 35 of the FCB. It uses T-function 49. See "Exact lengths" under function 236.

### Function 240

**Lock/Unlock Region**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 240 (TDOS_LOCK_RANGE) |
| EDX | &tdos_lock_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>another number otherwise |

### Explanation

This function locks a region of an open file against other programs, or unlocks it. It uses T-functions 46 and 47. You must unlock exactly the same region that you locked. To lock a record of 128 bytes, functions 42 and 43 are simpler. The structure has 16 bytes:

| Offset | Length | Description |
|---|---|---|
| 0 | 4 | &FCB of the open file |
| 4 | 4 | Start of the region, in bytes from the start of the file |
| 8 | 4 | Length of the region in bytes |
| 12 | 4 | 0 to lock, 1 to unlock |

### Function 241

**User-Defined Function**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 241 (TDOS_USER_FUNC) |
| EDX | &tdos_usrfn_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | the value of AX that the function returned<br>0xFFFF if an address is wrong |

### Explanation

This function calls a user-defined function on this or another processor of the network. It uses T-function 41. The structure has 20 bytes:

| Offset | Length | Description |
|---|---|---|
| 0 | 1 | Route (see below) |
| 1 | 1 | Value for register BL: the function, or 0 to look up a module |
| 2 | 1 | Value for register BH |
| 4 | 2 | Value for register DX, or the network address for route 0xFE |
| 6 | 2 | On return, register AX |
| 8 | 2 | On return, register BX |
| 10 | 2 | On return, register CX |
| 12 | 2 | On return, register DX |
| 16 | 4 | &buffer of 128 bytes for both directions, or 0 for none |

The route selects the processor:

| Route | Processor |
|---|---|
| 0x00 | This one |
| 0x10-0x1F | The one that has drive A through P |
| 0x20-0x2F | The one that has printer A through P |
| 0x30-0x3F | The one that has queue A through P |
| 0xFE | The one with the network address in the structure |
| 0xFF | The one that this one uses by default, normally the master |

To find a module, put its name in the buffer, filled up with blanks to 8 characters, and set BL to 0. The function returns the number of its first function in AL, or 0 if that processor does not have the module. Then call the function with this number, or one that follows it, in BL.

### Function 242

**Control Network Interface**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 242 (TDOS_NET_CTL) |
| EDX | &tdos_net_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>otherwise a negative number (see below) |

### Explanation

Functions 242 through 244 let one program use the network card of the PC for the Internet protocol (IPv4) and ARP. TurboDOS can use the same card at the same time to reach its file server. The card must be of the type virtio-net, and the PC must not have been started from the network. The TCPIP command, which provides Telnet and FTP, uses these functions. While it runs, no other program can claim the interface.

Functions 242 through 247 return numbers with 32 bits. A negative number means an error:

| Value | Name | Meaning |
|---|---|---|
| -1 | NET_ENONE | There is no network interface for programs |
| -2 | NET_EBUSY | Another program has it |
| -3 | NET_EOWNER | This program has not claimed it |
| -4 | NET_EPARM | An address, length, operation or frame type is wrong |
| -5 | NET_EFULL | The last frame has not been sent yet; try again |
| -6 | CON_EDOWN | That processor is not running |
| -7 | CON_EWAIT | The console is not ready yet; try again |

Function 242 claims the interface, releases it, or only returns its state. The structure has 32 bytes:

| Offset | Length | Description |
|---|---|---|
| 0 | 4 | Operation: 0 for state only, 1 to claim, 2 to release |
| 4 | 4 | On return, a clock in milliseconds, in steps of 20 |
| 8 | 6 | On return, the hardware address of the card |
| 14 | 2 | On return, the processor whose program has the interface, or 0 |
| 16 | 2 | On return, the number of frames received |
| 18 | 2 | On return, the number of frames lost because the program did not read them in time |
| 20 | 2 | On return, the number of frames sent |

The counts start again at 0 after 65535, and do not start again for each program. TurboDOS releases the interface when the program ends, for any reason.

### Function 243

**Receive Network Frame**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 243 (TDOS_NET_RECV) |
| EDX | &tdos_netio_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | length of the frame<br>0 if there is none<br>negative if there was an error |

### Explanation

This function copies the next frame that was received to a buffer. The structure has 32 bytes:

| Offset | Length | Description |
|---|---|---|
| 0 | 4 | &buffer |
| 4 | 4 | Length of the buffer, 1514 or more |
| 8 | 4 | 0 to return at once, 1 to wait |

With 1, the function waits for a frame, but not for long: it also returns after the next clock tick (20 milliseconds). TurboDOS does not run on this processor during the wait. Call function 11 now and then to let it run and to notice a key.

TurboDOS keeps up to 128 frames. More frames are lost if the program does not read them.

### Function 244

**Send Network Frame**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 244 (TDOS_NET_SEND) |
| EDX | &tdos_netio_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>negative if there was an error |

### Explanation

This function sends the frame in the buffer. The structure is that of function 243, without the third field. The length is 14 through 1514 bytes. Shorter frames than 60 bytes are filled up with zeros, and the source address is always that of the card. Only frames of the types IPv4 (0x0800) and ARP (0x0806) are sent.

### Function 245

**Control Remote Console**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 245 (TDOS_CON_CTL) |
| EDX | &tdos_con_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | 0 if successful<br>negative if there was an error (see function 242) |

### Explanation

Functions 245 through 247 let a program use the console of another processor in place of the screen and keyboard. They are meant for a Telnet server. The program must have claimed the network interface with function 242, but any program can ask for the state. The structure has 32 bytes:

| Offset | Length | Description |
|---|---|---|
| 0 | 4 | Operation: 0 for state only, 1 to claim, 2 to release |
| 4 | 4 | Processor whose console it is, 1 through 11 |
| 8 | 2 | On return, the processor whose program has the console, or 0 |
| 10 | 2 | On return, 1 if this program has the console and can use it |
| 12 | 2 | On return, 1 if that processor is running |
| 14 | 2 | On return, the processor of this program |

After a claim, the console may not be ready at once. Repeat the call with operation 0 until the field at offset 10 is 1. A program cannot claim the console of its own processor.

The console returns to the screen and keyboard when the program releases it, when it releases the network interface, and when it ends.

### Function 246

**Read Remote Console**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 246 (TDOS_CON_READ) |
| EDX | &tdos_conio_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | number of characters<br>0 if there are none<br>negative if there was an error |

### Explanation

This function returns what the other processor has displayed. At most 255 characters are returned at a time. If the program does not read them, the other processor waits, and nothing is lost. The structure has 32 bytes:

| Offset | Length | Description |
|---|---|---|
| 0 | 4 | Processor, 1 through 11 |
| 4 | 4 | &buffer |
| 8 | 4 | Length of the buffer |

### Function 247

**Write Remote Console**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 247 (TDOS_CON_WRITE) |
| EDX | &tdos_conio_t |

**Returned Value**

| Register | Value |
|---|---|
| EAX | number of characters taken<br>0 if there is no room<br>negative if there was an error |

### Explanation

This function passes characters to the other processor as if they were typed on its keyboard. The structure is that of function 246, with the number of characters at offset 8. If fewer were taken than you sent, send the rest later.

### Function 248

**Comm Channel I/O**

**Entry Arguments**

| Register | Value |
|---|---|
| EAX | 248 (TDOS_COMM) |
| EDX | bits 0-7: value for the T-function<br>bits 8-15: channel number, plus 0x80 if remote channel<br>bits 16-23: T-function, 34 through 40 |

**Returned Value**

| Register | Value |
|---|---|
| EAX | value returned by the T-function<br>0xFFFF if the number is not 34 through 40 |

### Explanation

This function calls one of the T-functions for comm channels, which the _8086 Programmer's Guide_ describes. In C, use tdos_comm (function, channel, value).

On a PC, channels 0 through 3 of the master are the serial ports COM1 through COM4. The other processors have no channels of their own, so a program always adds 0x80 to the channel number. If the console of the master is a serial port, that port is not a channel.

| T-Function | Name | Value | Returns |
|---|---|---|---|
| 34 | COMM_STATUS | - | 0xFF if a character is available, 0 if not |
| 35 | COMM_IN | - | input character |
| 36 | COMM_OUT | output character | - |
| 37 | COMM_SETRATE | baud rate code and options | - |
| 38 | COMM_GETRATE | - | baud rate code and options<br>0xFF if the PC has no such port |
| 39 | COMM_SETMODEM | modem control vector | - |
| 40 | COMM_GETMODEM | - | modem status vector<br>plus bit 0 set if there is room for output |

T-function 35 waits until a character arrives, and T-function 36 waits while the port is busy. A program that must not wait calls T-functions 34 and 40 first. T-function 36 waits 10 seconds at most. After that, the character is lost.

A port has 9600 baud, 8 data bits, no parity and 1 stop bit until a program changes the rate. TurboDOS does not reserve a channel for one program.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
