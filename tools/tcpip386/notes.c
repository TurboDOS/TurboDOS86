/* notes.c - not too many lines on our console, see notes.h */
#include <stdio.h>

#include "notes.h"
#include "lwip/sys.h"

#define NOTES       10          /* lines of each kind in NOTES_MS */
#define NOTES_MS    60000

bool notes_may_print(struct notes *n)
{
    if (n->hidden == 0 && sys_now() - n->start >= NOTES_MS) { n->start = sys_now(); n->shown = 0; }
    if (n->shown < NOTES) { n->shown++; return true; }
    n->hidden++;
    return false;
}

void notes_poll(struct notes *n)
{
    if (n->hidden == 0 || sys_now() - n->start < NOTES_MS) return;
    printf("TCPIP: %s: %u more %s\n", n->server, n->hidden, n->what);
    n->hidden = n->shown = 0;
    n->start = sys_now();
}
