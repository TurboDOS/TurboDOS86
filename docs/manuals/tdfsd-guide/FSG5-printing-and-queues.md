[TDFSD File Server Guide](README.md)

# Chapter 5: Printing and Queues

This section explains what happens to the print output of TurboDOS computers, and how to use FIFO files on the drives of tdfsd.

### How Printing Works

Print output always becomes a file in the directory "spooldir". Its name consists of the printer letter, date, time and a number:

```
0A}QUEUE B:HELLO.TXT ;Q=A

 0B:HELLO   .TXT   queued
```

```
$ ls /srv/tdos/spool
A-20261224-011718-1.prn  held
```

If you leave out "spooldir", it is the directory "spool" in "sysdir". A file ends with ".part" while it is being written, and with ".prn" when it is complete.

### Printer Commands

To print the jobs, give the printer a Linux command. tdfsd starts it for each finished job and passes the job to its standard input. If the command is successful (exit status 0), tdfsd deletes the file. Otherwise, the file stays in the spool directory.

```
printer A = lpr -P office
printer B = cat >> /srv/tdos/printed.txt
printer C = enscript -B -o - | ps2pdf - "/srv/tdos/pdf/$(date +%s).pdf"
```

Printer A sends its jobs to the Linux printer "office". Printer B collects them in a text file. Printer C makes a PDF file of each job, if the programs "enscript" and "ps2pdf" are installed. The command can use the variable TDFS_JOB, which contains the name of the job file. It must not contain the character "#", which starts a comment.

### Queues and Printers

The commands PRINT, PRINTER and QUEUE work as described in the User's Guide. When tdfsd starts, printer A serves queue A, printer B serves queue B, and so on.

```
0A}PRINT Q=B

Printing is to SPOOLER on DRIVE B to QUEUE B
```

From now on, the output of this computer goes to queue B. TurboDOS first writes it to a file such as "-PRINT-A.001" on the spool drive. tdfsd then makes a print job of this file and deletes it.

A queue without a printer keeps its jobs. In this example, printer C is taken offline, and its job waits until the printer comes back:

```
0A}PRINTER C O

Printer C Assigned to OFFLINE

0A}QUEUE B:HELLO.TXT ;Q=C

 0B:HELLO   .TXT   queued

0A}PRINTER C Q=C

Printer C Assigned to QUEUE C
```

Meanwhile, the job is in the directory "held" in the spool directory.

tdfsd hands a job to Linux as soon as it is complete. The options STOP, GO, BEGIN and TERMINATE of the PRINTER command are therefore accepted, but have no effect. Use the Linux commands "lpq" and "lprm" instead. Assignments that you make with PRINTER are lost when tdfsd is restarted.

### Direct Printing

Output can also go to a printer without a spool file on the drive:

```
0A}PRINT P=A

Printing is to PRINTER A

0A}DIR B: ;L
```

The job ends when the program ends. The result is the same: a file in the spool directory, or a call of the printer command.

### FIFO Files

A FIFO is a file from which records are read in the order in which they were written. Several computers can use it to exchange messages. It works on the drives of tdfsd as on a TurboDOS disk.

One computer creates it:

```
0A}FIFO B:BATCH.DO

FIFO file not found, creating new file
Enter FIFO type (Ram/Disk): D
Suspend processing on full/empty conditions? (Yes/No): Y
Enter maximum number of records (1-65535): 100
FIFO file created
```

Another one sends a message:

```
0A}SEND B:BATCH.DO DIR B:

Message sent to FIFO
```

The first one receives it:

```
0A}RECEIVE B:BATCH.DO

DIR B:
```

If you have answered Y to the second question, a program that reads from an empty FIFO waits until a message arrives.

DELETE does not remove a FIFO. Take the attribute away first:

```
0A}DELETE B:BATCH.DO

 0B:BATCH   .DO    FIFO file, not deleted

0A}SET B:BATCH.DO ;-F

 0B:BATCH   .DO    set to   

0A}DELETE B:BATCH.DO

 0B:BATCH   .DO    deleted
```

There are two differences from a FIFO on a TurboDOS disk. The records of a RAM FIFO are kept in the file, too, and do not get lost when the last program closes it. And every program opens a FIFO in shared mode, so that a waiting reader does not keep the writers out.

A computer with several processors can work off such a queue in the background with the BATCH command. This is described in "pcsmp/README.md" of the TurboDOS86 repository.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
