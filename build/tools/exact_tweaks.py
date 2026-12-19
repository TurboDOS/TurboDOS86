#!/usr/bin/env python3
"""exact_tweaks.py DIR  Module-specific layout tweaks (no byte changes) that
reproduce the shipped symbol order where joinlabels.py cannot."""
import re, sys, os
os.chdir(sys.argv[1])
if os.path.exists('DSPSGL.A'):
    # DISDSP first appears late in the shipped symbol table, so the two
    # earlier JMP/CALLs must have used a local label at the same address.
    s = open('DSPSGL.A').read()
    s, n = re.subn(r'(\t(?:JMP|CALL)\t)DISDSP(\t)', r'\1L007C\2', s)
    assert n == 2
    s = s.replace('DISDSP::', 'L007C:\t\t\t\t;[exact: original reached DISDSP through a local label]\nDISDSP::', 1)
    open('DSPSGL.A', 'w').write(s)
