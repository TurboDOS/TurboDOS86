[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Appendix A: TASM Assembler

The TASM assembler is a two-pass relocatable assembler for 8086-family microprocessors, intended for use in conjunction with the TurboDOS linker (TLINK).

### Operating Instructions

The assembler is invoked with the following command:

```
TASM sourcefn {objectfn} {-options}
```

The "sourcefn" argument identifies an ASCII text file containing one or more assembly language source modules. If "sourcefn" does not contain an explicit type, the default type .A is assumed.

The "objectfn" argument specifies the name of the object file to be created by TASM in the relocatable format required by TLINK. If "objectfn" does not contain an explicit type, the default type .O is used. If "objectfn" is omitted from the command altogether, the object file is given the same name as the source file except that type .O is used.

Options are always preceded by a "-" prefix, and may appear before, between, or after the file names. Several options may be concatenated after a single "-" prefix.

| Option | Explanation |
|---|---|
| -C | List to console, not to printer |
| -E | Allow archaic equates "=", "=:" |
| -L | Listing only, no object file |
| -S | Produce sorted symbol table |
| -U | Produce unsorted symbol table |
| -X | List only source lines in error |
| -1 | Allow 80186 instructions |

### Lexical Conventions

### Names

A name is composed of upper case letters A-Z, lower case letters a-z, digits 0-9, and the underscore "_" character. The first character of a name may not be a digit. Upper and lower case letters are treated as different characters. Names may be of any length, but only the first eight characters are significant.

### Keywords

The size specifiers BYTE and WORD, and the machine registers AL, BL, CL, DL, AH, BH, CH, DH, AX, BX, CX, DX, SP, BP, SI, DI, CS, DS, SS, and ES are reserved as keywords, and may not be used otherwise. Keywords may be spelled in upper or lower case.

### Location Counter

The special symbol period "." represents the location counter value at the start of the current instruction, and may be used in expressions wherever a name would be appropriate. For example:

```
JMP  .    ;an infinite loop
```

### Numeric Constants

Only integer constants up to a significance of 16 bits are permitted. A sequence of digits is normally interpreted as an unsigned decimal constant. However, a sequence of digits with a leading 0 is taken to be an octal constant (in which the digits 8 and 9 are invalid). A sequence of digits preceded by 0x (or 0X) is taken to be a hexadecimal constant. Hexadecimal digits include the digits 0-9 and the letters A-F (which may be upper or lower case).

### Character Constants

A character constant is a single ASCII character enclosed in apostrophes, as in 'x'. The value of a character constant is the numerical value of the character expressed in seven-bit ASCII code. Certain non-graphic characters, the apostrophe and the backslant may be represented in character constants according to the following table of escape sequences:

| ASCII Character | Representation |
|---|---|
| line feed | \n |
| horizontal tab | \t |
| back space | \b |
| carriage return | \r |
| form feed | \f |
| apostrophe | \' |
| backslant | \\ |
| null character | \0 |
| any octal code | \ddd |

The escape sequence \ddd consists of the backslant followed by 1, 2 or 3 octal digits that specify the ASCII code value of the desired character.

### Strings

A string is a sequence of characters surrounded by quotes, as in "string". In a string, the quote character may be represented by the escape sequence \" and all of the escape sequences described for character constants may be used as well. No implicit string terminator is implied; if a null-terminated string is desired, it must be written as "string\0".

### White Space

White space (spaces and tabs) may be used freely between tokens, but not within names, keywords or constants. White space is required to separate adjacent names, keywords or constants that are not separated by punctuation (for instance, between an instruction and its operands).

Blank lines are always ignored, and may be used freely anywhere.

### Comments

Comments are introduced by a semicolon ";" and continue until the end of the line.

### Expressions

An expression is a sequence of names, constants, operators and parentheses that can be evaluated to yield a value. The order of evaluation is determined by the precedence and associativity of operators, unless explicitly overridden with parentheses.

### Unary Operators

The following unary prefix operators are permitted in expressions:

| Operator | Explanation |
|---|---|
| - | two's complement (negate) |
| ~ | one's complement |
| ! | logical not |

The unary operators have higher precedence than any binary operator, and are evaluated right-to-left. (For example, -~0 yields 1, while ~-0 yields -1.)

The logical not operator "!" yields a result of 1 (true) if its operand is false (zero), and a result of 0 (false) if its operand is true (nonzero).

### Binary Operators

The following binary infix operators are permitted in expressions:

| Operator | Explanation |
|---|---|
| * | multiply |
| / | divide |
| % | modulus |
| + | add |
| - | subtract |
| >> | shift right |
| << | shift left |
| < | logical less-than |
| > | logical greater-than |
| == | logical equal-to |
| & | bitwise and |
| ^ | bitwise exclusive-or bitwise inclusive-or |
| && | logical and logical or |

Logical operators yield a result of 1 (true) or 0 (false). The logical connectives && and

```
| treat their operands as true (if  nonzero)
```

or false (if zero).

The precedence of binary operators is shown below, with each line representing a lower precedence than the line above it:

```
highest         *       /       %
   :            +       -
   :            >>      <<
   :            <       >       ==
   :            &       ^       |
lowest          &&      ||
```

Binary operators of equal precedence are evaluated left-to-right. (For example, 5-4+3 yields 4.)

### Relocatable Expressions

All operators other than add (+) and subtract (-) require absolute (non-relocatable) operands and yield an absolute result.

The addition operator (+) may be used to add a relocatable operand to an absolute operand, yielding a relocatable result with the same relocation base as the relocatable operand.

The subtraction operator (-) may be used to subtract an absolute operand from a relocatable operand, yielding a relocatable result with the same relocation base as the relocatable operand. Further, the subtraction operator may be used to take the difference between two relocatable operands with the same relocation base, yielding an absolute result.

### External Expressions

A name may be declared to the assembler as external (defined in some other module) by appending the suffix "#" at the end of each reference to the name. Such an external name reference is a relocatable value. The rules for addition and subtraction of relocatable values apply to externals as well:

```
BUFFER#-1    ;valid: rel-abs
BUFFER#+0x10 ;valid: rel+abs
BEG#+LEN#    ;invalid: rel+rel
END#-BEG#    ;invalid: rel-rel
```

The last case above is invalid because each different external name is treated by the assembler as a different relocation base.

### Statements

An assembler statement consists of the following elements in the specified order:

```
1.  a label
2.  one or more instruction prefixes
3.  an instruction or assignment
4.  one or more operands
5.  a comment
```

All of these elements are optional, although items 2 and 4 must be omitted if item 3 is omitted. A label must be followed by a colon ":" or an assignment operator. Multiple operands must be separated by commas. A comment must be introduced by a semicolon.

### Labels

A statement may start with a label, which consists of a name followed by a colon ":", a double-colon "::", or an assignment operator. A double-colon indicates that the label is public (may be referenced by other modules). The label is normally given the current value of the location counter (exception: the label on an assignment or EQU statement).

If a label has two leading underscore characters, such as "__LP:", it is considered to be a local label with scope limited by the preceding and following non-local labels. This allows the same local label to be re-used many times within a module without ambiguity or conflict.

### Assignments

A name may be assigned any desired value by using a double-equals "==" as an assignment operator:

```
TRUE    ==      1
CR      ==      BYTE 0x0D
VAR     ==      WORD -4[BP]
```

or (equivalently) by using the EQU pseudo- instruction with a label:

```
TRUE:   EQU     1
CR:     EQU     BYTE 0x0D
VAR:    EQU     WORD -4[BP]
```

The defining expression (at the right of the assignment or EQU) may be absolute, relocatable or external, but may not contain any forward references. Note that the name is assigned the size (BYTE or WORD) and addressing mode (indexed or immediate) as well as the value and relocation characteristics of the defining expression. So, for example:

```
TABLE   ==      BYTE -8[BP]

        MOV     TABLE[SI],=0
        MOV     BYTE -8[BP+SI],=0
```

The two MOV instructions in the above example are identical.

To make an assignment public, use the assignment operator "==:", or use a double-colon label with the EQU pseudo-instruction:

```
LENGTH    ==:   66    ;LENGTH is public
WIDTH::   EQU   132   ;WIDTH is public
```

NOTE: Invoking TASM with the "-E" option causes the assembler to accept the archaic assignment operators "=" and "=:" as synonyms for "==" and "==:". These archaic forms are not recommended, however, because of syntactic ambiguities with the use of "=" as the immediate-addressing operator.

### Prompted Assignments

An assignment statement with a string operand causes the assembler to display the given string as a prompt (followed by a colon and a space) and to accept a new operand from the console (or do-file) when the statement is encountered during the assembler's pass one:

```
DEBUG   ==   "Debug code? (0=no, 1=yes)"
BUFSIZ  ==:  "Number of buffers (1-16)"
DRIVE:  EQU  "Drive letter ('A'...'P')"
VERS::  EQU  "Enter version number"
```

In response to such a prompt, the assembler will accept any valid expression that would be legal in a non-prompted assignment. If the expression entered is not valid, the assembler asks that it be re-entered.

### Instruction Prefixes

A machine instruction may be preceded by a segment-override prefix (CS, DS, SS or ES), a repeat prefix (REP, REPE, REPZ, REPNE or REPNZ), the prefix LOCK, or a combination of these. For example:

```
REP MOVS BYTE       ;repeat until CX=0
LOCK CS MOV  BX,RTN ;RTN in CS-segment
```

Alternatively, each prefix may appear as a separate statement:

```
LOCK            ;lock prefix
CS              ;seg-override
MOV     BX,RTN  ;prefixed instr.
```

Note that segment-override prefixes must always be given explicitly, as the assembler never generates them implicitly.

### Instructions

The instruction part of a statement may be either a symbolic machine instruction or a pseudo-instruction. Instructions and pseudo- instructions may be spelled in upper or lower case.

### Addressing Modes

Expressions are presumed to represent direct memory addresses unless immediate or indexed addressing is explicitly indicated. The equals-sign "=" may be used as a prefix to indicate that an immediate value is intended:

```
MOV  AX,=0x1000   ;loads value 0x1000
MOV  AX,0x1000    ;loads word at DS:1000
```

If an address is intended to be used as an immediate operand, the ampersand "&" prefix may be used to indicate "address of":

```
MOV  AX,&BUFFER   ;loads addr of BUFFER
MOV  AX,BUFFER    ;loads word at BUFFER
```

Actually, the effect of the immediate-addressing prefixes "=" and "&" is identical except that the "&" prefix discards any size- attribute which the prefixed expression may have, while the "=" prefix does not.

An indexing expression enclosed in brackets "[...]" may be used to indicate that an indexed addressing mode is intended:

```
MOV  AX,[BX]        ;addr=(BX)
MOV  AX,[BX+SI]     ;addr=(BX)+(SI)
MOV  AX,-4[BP]      ;addr=(BP)-4
MOV  AX,BUFFER[BX]  ;addr=BUFFER+(BX)
```

### Operand Size

Many 8086-family data manipulation instructions can operate on either bytes or words. For most such instructions, the assembler can determine implicitly whether to generate a byte or word instrution:

```
MOV   AX,=0   ;word (AX is word-length)
MOV   AL,=0   ;byte (AL is byte-length)
PUSH  VALUE   ;word (can't PUSH a byte)
```

However, it is necessary to specify the operand length explicitly with the keyword BYTE or WORD if the assembler cannot otherwise determine it:

```
MOV  BYTE -4[BP],=0     ;byte
MOV  WORD -4[BP],=0     ;word
MOV  -4[BP],WORD =0     ;same as above
MOV  -4[BP],=WORD 0     ;ditto
MOV  DL,WORD -4[BP]     ;invalid
```

The last example is invalid because the size attributes of the source (WORD) and destination (BYTE) operands clash.

### Pseudo-Instructions

### Module Identification

The pseudo-instruction MODULE defines the module identification that appears at the top of each TASM listing page and in the in the TLINK module map. The module identification must be enclosed in quotes:

```
MODULE  "MAINPROG"    ;module ident
```

and is truncated to 8 characters if a longer identification is specified.

### Linker Control

The pseudo-instruction TLINK specifies one or more TLINK option letters enclosed in quotes:

```
TLINK  "HX"  ;force TLINK -H and -X opt
```

and causes those options to be in effect whenever the module is processed by TLINK.

### Location Counter

The pseudo-instruction LOC (or ORG) sets the assembler's location counter to the value of its operand. The operand may be any valid absolute, relocatable or external expression, but it must not include forward references:

```
LOC     0x100   ;absolute
LOC     Code#   ;external
```

If the operand is absolute, the assembler will assign absolute addresses to the code and data statements which follow, starting with the given absolute address.

If the operand is relocatable (generally an external name reference), the assembler will assign relocatable addresses relative to the relocation base of the operand. A relocation base may be any external name, but the following special names are recognized by TLINK:

```
LOC     Code#   ;code segment
LOC     Data#   ;data segment
LOC     Extra#  ;extra segment
LOC     Stack#  ;stack segment
```

Note the initial upper-case letter followed by lower-case letters (remember, case is significant in TASM names).

The pseudo-instruction RELOC (or REORG) restores the location counter to the value it had just prior to the preceding LOC (or ORG):

```
        LOC     Code#   ;code segment
START:  MOV     BX,TABLE
        MOV     CX,=TABLEN
__L:    CALL    SUBRTN
        INC     BX
        LOOP    __L
        RETF

        LOC     Data#   ;data segment
TABLE:  BYTE    3,5,7,11,13,17
TABLEN  ==      .-TABLE

        RELOC           ;code seg again
SUBRTN: ...
        RET
```

Note above the "RELOC" statement could be replaced by a second "LOC Code#" (entirely equivalent).

### Data Definition

The pseudo-instruction BYTE (or DB) generates one or more byte-length data values:

```
BYTDAT: BYTE    ZZZ, 4*X, WORD ALPHA
        BYTE    "Hello\r\n\0"
```

The label (if present) is given the BYTE size-attribute. A string operand generates one byte for each character in the string. An operand with an explicit size-attribute WORD generates a word of data. All other operands generate a byte of data.

The pseudo-instruction WORD (or DW) generates one or more word-length data values:

```
WRDDAT: WORD    ALPHA, 234*BETA, BYTE 5
        WORD    "What's the good word\0"
```

The label (if present) is given the WORD size-attribute. A string operand generates one byte for each character in the string. An operand with an explicit size-attribute BYTE generates a byte of data. All other operands generate a word of data.

The pseudo-instruction RES (or RS) causes a specified number of bytes or words to be reserved without initialization:

```
BLOCK:  RES  0x100   ;reserve 256 bytes
BBLOCK: RES  BYTE 64 ;reserve 64 bytes
WBLOCK: RES  WORD 64 ;reserve 64 words
```

If the operand of a labelled RES statement has an explicit size-attribute (BYTE or WORD), then the label is given the same size- attribute. If the operand has an explicit WORD size-attribute, then the statement reserves the specified number of words; otherwise, it reserves the specified number of bytes.

The pseudo-instruction ALIGN causes the next generated item to be word-aligned (that is, assigned an even-numbered address):

```
        ALIGN
WRDDAT: WORD    GAMMA   ;word-aligned
        BYTE    OMEGA
        ALIGN
        RES     WORD 48 ;word-aligned
STACK   ==      .
```

ALIGN is most frequently used before WORD or RES statements.

### End of Module

The pseudo-instruction END terminates a module, and may have an optional operand that specifies a program starting address:

```
        MODULE  "ALPHA"
START:  ...
        ...
        END     START
```

An assembler source file may contain multiple modules. Each module is terminated with an END statement. The END statement following the last module in the file is optional (but recommended).

### Pre-Processor Directives

Pre-processor directives differ from statements in that (1) they always start with a number-sign "#" prefix, (2) they may not have a label, and (3) they do not appear in the assembler listing.

### Listing Control

The #NOLIST directive prevents succeeding statements from appearing in the assembler listing. The #LIST directive re-enables listing after a #NOLIST.

The #RELIST directive restores the listing mode that was in effect just prior to the last #LIST or #NOLIST directive. Nesting is not permitted.

### Listing Format

The #PAGE directive may take three forms:

```
#PAGE  width,length    ;set width+length
#PAGE  width           ;set width only
#PAGE                  ;start a new page
```

The first two forms change the page width and length used for the assembler listing from their default values of 80 columns/line and 66 lines/page. The last form (with no operands) forces the start of a new listing page.

The following directives:

```
#TITLE  "Title of this module"
#SUBTTL "Sub-title of this module"
```

cause the specified strings to be used as a title or subtitle at the top of each page of the assembler listing.

### File Inclusion

A directive of the form:

```
#INCLUDE  "filename"
```

causes the entire contents of the specified source file to be included at that point in the source program. The file name must be enclosed in quotes. If no file type is specified, the default type .A is assumed. If no drive is specified, then the drive of the original "srcefile" argument from the TASM command line is assumed. #INCLUDE directives may be nested.

### Conditional Assembly

Conditional assembly is achieved by using the following directives:

```
#IF     expression
...
#ELSE
...
#ENDIF
```

The #IF-expression must yield an absolute value and must not contain forward references. If the expression evaluates to true (nonzero), any lines between the #ELSE and the #ENDIF are ignored by the assembler. If the expression evaluates to false (zero), any lines between the #IF and the #ELSE (or the #ENDIF if there is no #ELSE) are ignored. #IF-#ELSE-#ENDIF sequences may be nested.

### Repetition

The directives:

```
#REPEAT expression
...
#ENDREP
```

cause any lines between the #REPEAT and #ENDREP directives to be repeated the number of times specified by the #REPEAT-expression. The expression must not contain forward references, and must evaluate to an absolute positive value between 1 and 32,767. Otherwise, the #REPEAT directive is diagnosed and a repeat-factor of one is assumed by the assembler. #REPEAT-#ENDREP may be nested.

### Macro Definition

TASM does not support macros (yet).

### Machine Instructions

This section lists all machine instructions known to the assembler, together with the types of operands they require. Instructions marked "*" are 80186 instructions, and are diagnosed by the assembler unless the "-1" option is specified.

| Instr. | Operands | Explanation |
|---|---|---|
| AAA |  | ASCII adj add |
| AAD |  | ASCII adj div |
| AAM |  | ASCII adj mult |
| AAS |  | ASCII adj subtr |
| ADC | reg,reg/mem reg/mem,reg reg/mem,=immed | add with carry |
| ADD | reg,reg/mem reg/mem,reg reg/mem,=immed | add |
| AND | reg,reg/mem reg/mem,reg reg/mem,=immed | and logical |
| BOUND* | reg,mem | bounds check |
| CALL | label | call near |
| CALLF | label,para | call far |
| CALLFI | reg/mem | call far indir |
| CALLI | reg/mem | call near indir |
| CALLIF | reg/mem | call far indir |
| CBW |  | convert byte/wd |
| CLC |  | clear carry |
| CLD |  | clear direction |
| CLI |  | clear interrupt |
| CMC |  | complemnt carry |
| CMP | reg,reg/mem reg/mem,reg reg/mem,=immed | compare |
| CMPS | BYTE/WORD | compare string |
| CWD |  | convert wd/dblw |
| DAA |  | decimal adj add |
| DAS |  | decimal adj sub |
| DEC | reg/mem | decrement |
| DIV | reg/mem | divide |
| ENTER* | =frame,=nest | enter procedure |
| ESC | const,reg/mem | escape |
| HLT |  | halt |
| IDIV | reg/mem | integer divide |
| IMUL | reg/mem reg,=immed* reg,reg/mem,=immed* | integer multply |
| IN | accum,const accum,DX | input |
| INS* | BYTE/WORD,DX | input string |
| INC | reg/mem | increment |
| INT | const | interrupt |
| INTO |  | interrupt o'flo |
| IRET |  | interrupt ret'n |
| JA | label | jump if above |
| JAE | label | jump if abv/eq |
| JB | label | jump if below |
| JBE | label | jump if blo/eq |
| JC | label | jump if carry |
| JCXZ | label | jump if CX=0 |
| JE | label | jump if equal |
| JG | label | jump if greater |
| JGE | label | jump if grtr/eq |
| JL | label | jump if less |
| JLE | label | jump if less/eq |
| JMP | label | jump near |
| JMPF | label,para | jump far |
| JMPFI | reg/mem | jump far indir |
| JMPI | reg/mem | jump near indir |
| JMPIF | reg/mem | jump far indir |
| JMPS | label | jump short |
| JNA | label | jump not above |
| JNAE | label | jump not abv/eq |
| JNB | label | jump not below |
| JNBE | label | jump not blo/eq |
| JNC | label | jump not carry |
| JNE | label | jump not equal |
| JNG | label | jump not greatr |
| JNGE | label | jump not gtr/eq |
| JNL | label | jump not less |
| JNLE | label | jump not les/eq |
| JNO | label | jump not o'flo |
| JNP | label | jump not parity |
| JNS | label | jump not sign |
| JNZ | label | jump not zero |
| JO | label | jump if o'flo |
| JP | label | jump if parity |
| JPE | label | jump if pty evn |
| JPO | label | jump if pty odd |
| JS | label | jump if sign |
| JZ | label | jump if zero |
| LAHF |  | load AH=flags |
| LDS | reg,reg/mem | load ptr w/DS |
| LEA | reg,reg/mem | load efctv addr |
| LEAVE* |  | leave procedure |
| LES | reg,reg/mem | load ptr w/ES |
| LOCK |  | lock prefix |
| LODS | BYTE/WORD | load string |
| LOOP | label | loop |
| LOOPE | label | loop while eq |
| LOOPNE | label | loop while neq |
| LOOPNZ | label | loop while nonz |
| LOOPZ | label | loop while zero |
| MOV | reg,reg/mem reg/mem,reg reg/mem,=immed seg,reg/mem reg/mem,seg | move |
| MOVS | BYTE/WORD | move string |
| MUL | reg/mem | multiply |
| NEG | reg/mem | negate |
| NOP |  | no operation |
| NOT | reg/mem | logical not |
| OR | reg,reg/mem reg/mem,reg reg/mem,=immed | logical or |
| OUT | const,accum<br>DX,accum | output |
| OUTS* | DX,BYTE/WORD | output string |
| POP | reg/mem seg | pop |
| POPA* |  | pop all |
| POPF |  | pop flags |
| PUSH | reg/mem seg<br>=immed* | push |
| PUSHA* |  | push all |
| PUSHF |  | push flags |
| RCL | reg/mem,=1 reg/mem,CL reg/mem,=immed* | rotate cy left |
| RCR | reg/mem,=1 reg/mem,CL reg/mem,=immed* | rotate cy right |
| REP |  | repeat |
| REPE |  | repeat while eq |
| REPNE |  | repeat while ne |
| REPNZ |  | repeat while nz |
| REPZ |  | repeat while z |
| RET | const | return near |
| RETF | const | return far |
| ROL | reg/mem,=1 reg/mem,CL reg/mem,=immed* | rotate left |
| ROR | reg/mem,=1 reg/mem,CL reg/mem,=immed* | rotate right |
| SAHF |  | store AH=>flags |
| SAL | reg/mem,=1 reg/mem,CL reg/mem,=immed* | shift ar left |
| SAR | reg/mem,=1 reg/mem,CL reg/mem,=immed* | shift ar right |
| SBB | reg,reg/mem reg/mem,reg reg/mem,=immed | subtract borrow |
| SCAS | BYTE/WORD | scan string |
| SHL | reg/mem,=1 reg/mem,CL reg/mem,=immed* | shift left |
| SHR | reg/mem,=1 reg/mem,CL reg/mem,=immed* | shift right |
| STC |  | set carry |
| STD |  | set direction |
| STI |  | set interrupt |
| STOS | BYTE/WORD | store string |
| SUB | reg,reg/mem reg/mem,reg reg/mem,=immed | subtract |
| TEST | reg,reg/mem reg/mem,reg reg/mem,=immed | test |
| WAIT |  | wait |
| XCHG | reg,reg/mem reg/mem,reg | exchange |
| XLAT |  | translate |
| XOR | reg,reg/mem reg/mem,reg reg/mem,=immed | exclusive or |

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
