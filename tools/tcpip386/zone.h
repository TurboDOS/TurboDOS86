/* Local time and UTC, see zone.c */
#ifndef ZONE_H
#define ZONE_H

#include <stdbool.h>
#include <stdint.h>

/* The TIMEZONE line: hours "-5", "+5:30", and rule "US", "EU" or NULL for no summer
 * time. False: it cannot be understood. Without a call local time is UTC. */
bool zone_set(const char *hours, const char *rule);
/* What was set, like "UTC-5, summer time US" */
void zone_print(void);

/* A date and time as DOS has them, in local time, as seconds since 1970 in UTC; 0: there
 * is no date */
uint32_t zone_utc(uint16_t date, uint16_t time);

struct zone_time { unsigned year, month, day, hour, minute, second; };
/* The other way round, without any zone */
void zone_split(uint32_t seconds, struct zone_time *t);

#endif
