[TurboDOS 1.4 User's Guide](README.md)

# Chapter 3: Printing

This section teaches you all about printing under TurboDOS, including how to use its print spooling capabilities to best advantage. The printing facilies of TurboDOS are rather elaborate, so there's quite a bit to learn.

### Printing Methods

We'll start by describing the various printing methods supported by TurboDOS. Later, we'll go into detail about the commands used to control printing.

Your system may be equipped with several printers (up to 16 of them), all of which may be in-use simultaneously. Each printer is assigned a letter A-P (just as in the case of disk drives). You can control which printer you want to use at any given time. In a multi-user system, each user can control his print routing independently.

There are two fundamentally different methods of printing in TurboDOS: _direct_ and _spooled_.

### Direct Printing

Print output may be routed directly to any specified printer on a character-by-character basis. This is the simplest method of printing in TurboDOS, and the only method supported by CP/M. Direct printing is useful for very long print jobs (e.g., overnight), and for certain special situations such as single-sheet printing.

Direct printing has some drawbacks, however. For one thing, when you use direct printing, your console is tied up until the print job has finished. Printers are generally the slowest components of any computer system, and you will find they are often a bottleneck limiting how much work you can get done.

Another drawback of direct printing is that it is very awkward to use in a multi-user environment. If two users attempt to print directly to the same printer at the same time, the result is a merged printout that is not likely to be of much use to either user. Thus, direct printing requires that users carefully coordinate among themselves to avoid such conflicts.

You can eliminate both of these problems by using spooled printing.

### Spooled Printing

When you select spooled printing, TurboDOS intercepts the print output from your program and saves it in a print file on disk. This process is called "spooling", and the resulting print file is sometimes called a "spool file".

When the print job is done, TurboDOS automatically starts printing the contents of the print file. This process is called "de- spooling", and takes place in the background independent of your console. You can go ahead and run your next program without waiting for the printing to finish. When the printing is finished, the print file is deleted automatically.

In a multi-user environment, several users may be generating spooled print output at the same time without any interference. As their jobs finish, TurboDOS automatically queues the print files for de-spooling on a first- come first-served basis.

### Print Jobs

When a program generates its first character of print output, a new "print job" begins. If spooled printing is in effect, TurboDOS creates a new print file automatically at this point. Subsequent print output is spooled to this print file until the print job ends, whereupon TurboDOS closes the print file and queues it for de-spooling.

In most cases, the print job ends automatically at the conclusion of the program. However, the print job may also be ended by an end-print attention request from the console, by an explicit end-print request from the program, or by the presence of a reserved end-of-print character in the print output stream (if one is defined for your system).

### Using Print Queues

TurboDOS supports up to 16 print queues, identified by the letters A-P. A print queue is simply a list of print jobs awaiting de- spooled printing. You can assign any printer on your system to de-spool from any print queue. Jobs are always printed from a particular queue on a first-come first-served basis.

The simplest way to use these queues is to assign each printer to a different queue -- for example, printer A to queue A, printer B to queue B, and so on. However, queues may be used in more imaginative ways.

Even if your computer has only one printer, you may want to make use of several print queues to group together print jobs with similar forms requirements and/or priorities. For example, you could use queue A for jobs requiring wide paper, queue B for jobs to be printed on narrow paper, queue C for jobs to be printed on pre-printed invoice forms, queue D for computer-printed checks, and so forth. Whenever the printer is done printing all jobs from one queue, you can re-assign the printer to a different queue after changing to the appropriate kind of paper.

If your system has multiple printers, you can assign two or more printers to the same print queue. In this case, TurboDOS performs automatic load sharing by dividing up the workload among the printers. This technique is appropriate if you don't care which printer is used to print which job.

### Manual Spooling

In addition to the automatic print spooling already described, TurboDOS supports a manual spooling mode in which print output is spooled to a print file but _not_ automatically queued for printing when the print job ends. When you use this mode, the print file remains on disk indefinitely, until you either delete it or manually queue it for printing. TurboDOS provides a special command for manually queuing such files (or any text file, for that matter).

The manual spooling mode is useful in various situations: for example, when you're not sure whether or not you want to print a job; when you need to print several copies of the same job; or when you want to use the print output of one program as the input to some other program.

### De-Spooling

De-spooling is an automatic background activity which generally requires no operator attention. However, TurboDOS lets you exercise control over de-spooling in various ways when necessary.

You can assign any printer to de-spool from any print queue, or place any printer in an "off-line" status (to allow you to change paper or ribbons, for example). You can stop and restart printing on any printer, restart any print job from the beginning, or terminate any print job altogether. These control functions may be exercised from any user console.

Now that we've reviewed the printing capabilities of TurboDOS, let's look at the commands for controlling print routing, queuing, and de-spooling. They are PRINT, QUEUE, and PRINTER.

### Routing Control

The PRINT command controls the routing of print output. In a multi-user system, each user may control his own print routing independently.

### Direct Printing

To select the direct printing mode, you need only specify which printer (A-P) you wish to use:

```
0A}PRINT_PRINTER=B
Printing is to PRINTER B
0A}
```

When using direct printing in a multi-user system, make sure no one else uses that printer until your printing is finished.

### Automatic Spooling

To select the automatic spooling mode, you must specify on which queue (A-P) you want your print job placed. You may also specify the disk drive onto which you want the print file to be written:

```
0A}PRINT_DRIVE=C_QUEUE=A
Printing is to SPOOLER on DRIVE C
            to QUEUE A
0A}PRINT_QUEUE=B
Printing is to SPOOLER on DRIVE C
            to QUEUE B
0A}
```

If you don't specify the spool drive, it will remain the same as before.

### Manual Spooling

To select the manual spooling mode (in which the print file is not automatically queued), the keyword FILE is used:

```
0A}PRINT_FILE
Printing is to SPOOLER on DRIVE C
0A}PRINT_FILE_DRIVE=A
Printing is to SPOOLER on DRIVE A
0A}
```

Again, you need to specify the spool drive only if you want to change it.

### Other Options

You can direct print output to your console with the following command:

```
0A}PRINT_CONSOLE
Printing is to CONSOLE
0A}
```

You can cause print output to be discarded altogether by using this command:

```
0A}PRINT_OFFLINE
Printing is to OFFLINE
0A}
```

Finally, a PRINT command with no parameters displays your current print routing:

```
0A}PRINT
Printing is to SPOOLER on DRIVE A
            to QUEUE A
0A}
```

### Queuing Manually

The QUEUE command lets you manually queue print files (or any text file) for de-spooled printing:

```
0A}QUEUE_TEXTFILE.PRN
0A:TEXTFILE.PRN queued
0A}
```

The QUEUE command lets you specify which queue you want to use, but if you don't (as in the example above) the current queue is used (as set by the last PRINT command). You can specify that you want the file to be deleted after it is printed. You can even use wild-cards in the file name to queue a group of files with a single command. For details on all these variations, refer to the QUEUE command description later in this document.

### De-Spool Control

The PRINTER command lets you control de- spooled printing on any printer in your system. This command may be used by any user from any console.

### Queue Assignment

To assign a printer (A-P) to de-spool from a particular print queue (A-P):

```
0A}PRINTER_A_QUEUE=C
PRINTER A assigned to QUEUE C
0A}
```

If the printer is currently printing, the new assignment takes effect at the end of the current print job.

To display the current de-spool assignment of a particular printer:

```
0A}PRINTER_A
PRINTER A assigned to QUEUE C
0A}
```

To take a specified printer off-line at the end of the current print job:

```
0A}PRINTER_A_OFFLINE
PRINTER A assigned to OFFLINE
0A}
```

The purpose of taking a printer off-line is to prevent subsequent de-spooling to that printer. This is useful when you want to change paper or ribbons, or when you want to reserve the printer for direct printing.

### Print Job Control

To temporarily suspend de-spooling to a specified printer (to correct a paper jam, for example):

```
0A}PRINTER_A_STOP
PRINTER A assigned to QUEUE C (Stopped)
0A}
```

To resume de-spooling from the point it was stopped:

```
0A}PRINTER_A_GO
PRINTER A assigned to QUEUE C
0A}
```

To stop de-spooling to a specified printer and restart the current print job from the beginning when de-spooling is resumed:

```
0A}PRINTER_A_BEGIN
PRINTER A assigned to QUEUE C (Stopped)
0A}
```

To terminate the current print job on a specified printer, and continue with the next queued job:

```
0A}PRINTER_A_TERMINATE
PRINTER A assigned to QUEUE C
0A}
```

The terminated print file is not deleted from disk, so the job may be manually re-queued with the QUEUE command.

### Spooler Errors

If you hear a "beep" and see the following diagnostic message on your console:

```
Spooler Error (Ignore, Abort)
```

it means that the disk to which you were spooling has run out of space in the middle of your print job. TurboDOS has closed your print file (prematurely), but has _not_ queued it for de-spooling.

When you see this message, you must choose one of the two recovery options (Ignore or Abort) by keying the letter I or A.

If you key I (ignore), your print routing is set to "off-line", and your program will continue with any further print output discarded.

If you key A (abort), your program will be terminated.

### Summary

In this section, you've learned all about printing and print spooling in all its many variations.

Next, you will find out more about how TurboDOS processes commands.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
