[TurboDOS 1.4 User's Guide](README.md)

# Appendix A: Glossary

**8086 family:** A family of compatible 16-bit microprocessors designed by Intel Corporation, which include the 8086, 8088, 80186 and 80286.

**abort:** Premature termination of a program at your request. TurboDOS provides a special attention sequence which enables you to abort a program at any time.

**allocation map:** The area on a disk where TurboDOS keeps track of which portions of the disk storage space are occupied with information, and which portions are free.

**application program:** Computer program designed for a particular application, such as word processing, data management, accounting, spreadsheet calculations, or statistical analysis.

**archived attribute:** An file attribute which indicates that a file has not been changed since the last time it was backed up, and therefore does not have to be backed up again.

**argument:** Variable item in a command which is passed to the command program. Arguments may specify a drive, a file name, a command option, etc.

**ASCII:** American Standard Code for Information Exchange is a code used to represent textual information in computers. ASCII defines a standard representation for each letter, digit, and punctuation character as a 7-bit binary number.

**attention request:** A means for interrupting the execution of the program in progress in order to make a request of TurboDOS. In most systems, you issue an attention request by keying either CTRL-S or BREAK.

**attribute:** A file characteristic that you can set or clear. TurboDOS supports four attributes: archived, read-only, global, and FIFO.

**autoload:** A facility which allows a program or command sequence to be executed automatically without explicit user action.

**automatic spooling:** A printing method in which print output is first accumulated in a disk file, then automatically queued for background printing.

**backspace:** A key on most console keyboards used to correct typing errors by deleting incorrect keystrokes.

**backup:** Copy of a file or disk made to protect against loss in case of human error or equipment failure. Also, the act of making such backup copies.

**bad block:** Spot on a disk which is defective and unusable. TurboDOS allows such bad blocks to be detected, marked, and avoided.

**banked memory:** A hardware technique in which multiple memory banks are installed in a microcomputer, together with a mechanism for switching from one bank to another under software control. This approach is commonly used to allow more than 64K of memory to be used with an 8-bit microprocessor such as the Z80.

**batch processing:** Processing under the control of a pre-defined sequence of commands (see "do-file").

**bit:** Short for "binary digit" which can take the values 0 or 1, the smallest unit of information. (See "byte", "kilobyte", and "megabyte".)

**boot tracks:** See "reserved tracks".

**buffer:** An area of memory used to hold data temporarily during processing. TurboDOS provides an elaborate disk buffer facility in order to speed performance by reducing the frequency of disk accesses.

**byte:** Basic unit of information, consisting of 8 bits. A byte of information can represent one ASCII character, or an integer between 0 and 255. (See "bit", "kilobyte", and "megabyte".)

**cold start:** Initial start-up of TurboDOS, which involves reading a copy of the TurboDOS operating system from disk into the computer's memory.

**command:** An instruction you give to TurboDOS, telling it to run a particular program. Also, any of the more than 30 standard programs furnished with the TurboDOS operating system.

**command prompt:** A symbol (e.g., "0A}") displayed on your console to indicate that TurboDOS is ready to accept a command. The command prompt consists of the current user number (e.g., "0"), the current drive letter (e.g., "A"), and the character "}".

**command string:** A sequence of TurboDOS commands that you key in together on a single line. The commands in a command string must be separated by the backslant \ character.

**command tail:** Arguments which follow the program name in a command. TurboDOS passes the command tail to the program.

**confirmation:** Feature of various TurboDOS commands that allows you to approve or cancel each file operation before it is done.

**console:** Hardware device that allows you to interact with your computer, usually consisting of a keyboard and a display screen.

**CP/M:** Short for "Control Program/Microcomputers", a widely-used operating system for single-user microcomputer systems. CP/M is a registered trademark of Digital Research Inc.

**CTRL:** A special key on most console keyboards for entering non- printing control characters. To enter the character "CTRL-X", you have to hold down the CTRL key while you press X.

**current directory:** On a drive with directories, the one that is used whenever you name a file on that drive. Each drive has its own (TurboDOS86 only).

**current drive:** The disk drive which is used by default whenever you don't specify any drive explicitly.

**cursor:** An indicator on your console screen (usually a box or underline) which shows you where the next character you type will appear.

**data:** Any kind of information (numbers, text, formulas, pictures, etc.) that may be used as input to or output from a computer program.

**default:** The value assumed by TurboDOS implicitly when you do not specify an argument explicitly.

**delimiter:** Character that separates one argument or command from another.

**de-spooling:** Background printing from a print file on disk.

**diagnostic:** A message displayed on your console to tell you that a processing error has occurred, and often prompting you to choose among alternative methods of recovering from the error.

**direct printing:** Routing of print output directly to a printer on a character-by-character basis. (See "spooling".)

**directory:** A table of contents maintained by TurboDOS on each disk to keep track of files stored on the disk.

**disk:** A rotating magnetic medium used by computer systems to store programs and data. (See "floppy disk" and "hard disk".)

**diskette:** See "floppy disk".

**do-file:** A file containing a pre-defined sequence of TurboDOS commands. (See "batch processing").

**drive:** A hardware device which reads and writes on magnetic disks, (much as a tape recorder records and plays magnetic tape). TurboDOS identifies each drive with a letter between A and P.

**dump:** A display or printout of information consisting of the hexadecimal representation of each byte of data. (See "hexadecimal").

**echo-print:** A mode in which every character displayed on the console is also echoed to the printer.

**FIFO:** Short for "first-in, first-out". A special kind of file in which data is always written to the end but read from the beginning. FIFOs are used mostly for inter-processor and inter- user communications.

**FIFO attribute:** File attribute which designates that a file is to be accessed using the special FIFO access method.

**file:** Collection of related information stored on disk. Files may contain programs or data.

**file attribute:** See "attribute".

**file lock:** Mechanism to prevent several users from trying to access or modify a file at the same time.

**file name:** The name you assign to a file so that you can identify it later. TurboDOS keeps track of your files by name.

**file type:** An optional extension to a file name used to group similar files together.

**floppy disk:** Inexpensive removable disks which use a flexible magnetic medium that spins inside a cardboard jacket. Floppy disks come in 8-inch and 5.25-inch diameter sizes (smaller ones are being introduced). They may be recorded on one or both sides, and commonly have capacities of 150 to 1,500 kilobytes.

**format:** The way in which data on disk is organized into tracks and sectors. Also, the process of initializing a disk with the desired format.

**global attribute:** File attribute which designates that a file saved under user number 0 is to be accessible from any user number. Global files provide a convenient way to make selected files available to all users. For example, TurboDOS commands and other common programs are often given the global attribute.

**hard disk:** High-performance disks which use one or several rigid magnetic platters which spin inside a sealed chamber. Hard disks offer much greater storage capacity than floppy disks, typically 5 to 50 megabytes or more.

**hard sectored:** Disk whose format is fixed by the hardware itself.

**hardware:** Physical equipment comprising a computer system (as distinguished from the programs that run on it).

**hashed directory:** A directory format that uses a sophisticated technique to make directory look-up much faster than possible with a linear directory. Hashed directories are especially suited for use on hard disks with big directories.

**hexadecimal:** Numeric notation using base 16, which is often a convenient way to represent non-textual information. The sixteen hexadecimal digits are represented by the characters 0-9 and A-F.

**incremental backup:** An efficient backup procedure whereby backup copies are made only of files which have been created or modified since the last backup cycle. (See "archived attribute".)

**kilobyte:** Unit of information consisting of 1,024 bytes and abbreviated by the letter "K". Each page of this document contains about 3K of information. (See "byte".)

**linear directory:** A simple directory format compatible with CP/M and suitable for use on floppy disks. (See "hashed directory".)

**local command:** A command which requires direct access to disk drive and controller hardware, and consequently may be executed only in the processor to which the disk is attached.

**log-off:** Procedure for terminating a console session on a multi- user system. After log-off, a log-on is required before your console can be used again. (See "log-on".)

**log-on:** Procedure for starting a console session on a multi-user system. You must identify yourself by entering your user-id and possibly a security password before TurboDOS will allow you to make use of the computer.

**loosely-coupled network:** Multi-processor system in which the various processors are physically separated (often built into user consoles), and connected with some sort of communications path.

**manual queuing:** Submitting files for background printing by using the QUEUE command.

**manual spooling:** A printing method in which print output is accumulated in a disk file, but _not_ automatically queued for background printing.

**master processor:** In a networking system, a processor whose primary function is to manage disk drives, printers, and other shared peripherals on behalf of other (slave) processors.

**megabyte:** Unit of information consisting of 1,024 kilobytes (1,048,576 bytes). The entire set of TurboDOS manuals contains roughly a megabyte of information. (See "byte" and "kilobyte".)

**memory:** Hardware in a computer system which stores information. (See "random-access memory".)

**MP/M:** Multi-user version of the CP/M operating system, which uses time-sharing to support multiple users. MP/M is a registered trademark of Digital Research Inc. (See "CP/M", "time- sharing".)

**multi-processor:** System composed of several microcomputers networked together. (See "microprocessor", "networking".)

**multi-user:** System capable of supporting several user activities at several consoles simultaneously. (See "networking", "time- sharing".)

**nested do-file:** A do-file executed from within another do-file.

**networking:** Coordinating a system of interconnected microcomputers. Generally, a separate microcomputer supports each user console. One or more additional microcomputers manage the disks, printers, and other shared devices of the system.

**operating system:** A program which supervises the operation of application programs, and which manages memory, disk drives, consoles, printers, and other hardware resources of a computer system. TurboDOS is an operating system.

**parameter:** A place-marker in a do-file that indicates where a variable argument is to be substituted when the do-file is executed. (See "argument", "do-file".)

**password:** A security code used to validate a user-id during the log-on procedure. (See "log-on", "user-id".)

**peripheral device:** A hardware device attached to a microcomputer for purposes of input or output of information. Typical peripheral devices include disk drives, consoles and printers.

**print job:** A unit of printed output, generally the output produced by one application program.

**print queue:** A list of print jobs to be printed in the background.

**printer:** Hardware device that produces printed hardcopy of textual information.

**privileged log-on:** A user who has logged-on successfully to a privileged user-id, enabling him to access various protected commands and features of TurboDOS.

**program:** Instructions for performing a processing task, coded so that they can be interpreted by the computer hardware.

**prompt:** Symbol displayed on the console by a program to advise you what to do next.

**queue:** See "print queue".

**random-access memory (RAM):** The primary high-speed memory of a microcomputer, used to hold programs in execution and data being processed.

**read-after-write:** When writing data to disk, immediately reading it back to make sure it was recorded properly.

**read-only attribute:** File attribute which designates that a file may be read but not modified or deleted. This helps you protect important files against accidental distruction. A drive may also be set read-only.

**record:** Grouping of related data within a file. In TurboDOS, often refers to a block of data 128-bytes long.

**record lock:** Mechanism to prevent several users from trying to access or modify the same record of a file at the same time.

**recovery:** Procedure to restart processing after encountering an error.

**remote console:** Using a console attached to a slave processor to control activities in a master processor.

**reserved tracks:** Designated tracks on a disk required by certain hardware configurations to support system start-up, and not otherwise used by TurboDOS.

**sector:** Portion of a track on disk. A disk is formatted into a fixed number of sectors per track.

**server processor:** See "master processor".

**slave processor:** In a networking system, a processor whose primary function is to interact with a console and run application programs. (See "master processor".)

**soft sectored:** Disk whose format is determined by pre-recording formatting information onto the disk.

**software:** Computer programs (as distinguished from the hardware they run on).

**spooling:** Routing of print output to a disk file, instead of directly to a printer. (See "de-spooling", "direct printing".)

**subdirectory:** A directory within another directory, on a FAT drive or a drive of the file server tdfsd (TurboDOS86 only).

**syntax:** Format for entering a given command.

**tightly-coupled network:** Multi-processor system in which the various processors are co-located. (See "loosely-coupled network".)

**time-sharing:** Technique for supporting multiple users with one microprocessor, whereby the processing time of the single processor is shared among the various users.

**track:** Concentric ring on a disk, upon which data is magnetically recorded. A track is subdivided into sectors.

**transient program area (TPA):** Memory space available to run commands and application programs.

**user-id:** Identification of an authorized user, used for security purposes on a multi-user system.

**user number:** Number from 0 to 31 assigned to a file which it is created. User numbers can be used to organize files into separate libraries.

**volume label:** The name you assign to a particular disk.

**warm start:** Termination of a command or application program.

**wild card:** Special characters (? and *) used in a file name to match any character in the corresponding position.

**Winchester disk:** A non-removable form of hard disk, in which rigid magnetic platters spin inside of a hermetically sealed vessel to ensure freedom from contamination.

**word processor:** An application program designed for composing, editing, printing, and otherwise manipulating text.

**Z80:** An 8-bit microprocessor created by Zilog, Inc.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
