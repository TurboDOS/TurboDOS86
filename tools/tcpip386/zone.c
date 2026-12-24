/* zone.c - local time and UTC, for the dates that SFTP and FTP give.
 *
 * TurboDOS stamps files with the time of its clock and knows no zones. SFTP and the
 * MDTM of FTP want UTC. So the TIMEZONE line says how far the clock is from it, and by
 * which rule it changes to summer time:
 *
 * US   From 2007 the second Sunday in March to the first in November, before that the
 *      first in April (until 1986 the last one) to the last in October; at 2:00.
 * EU   The last Sunday in March to the last in October (until 1995 in September), at
 *      1:00 UTC.
 *
 * In the hour that comes twice in autumn the first one is taken. test_zone.c compares
 * this with the time zones of Linux.
 */
#include <stdio.h>
#include <string.h>

#include "zone.h"

#define DAY  86400
#define HOUR 3600

static int32_t offset;                  /* seconds, east of UTC */
static enum { NONE, US, EU } summer;

bool zone_set(const char *hours, const char *rule)
{
    int sign = *hours == '-' ? -1 : 1, h = 0, m = 0, digits = 0;

    if (*hours == '-' || *hours == '+') hours++;
    while (*hours >= '0' && *hours <= '9' && digits < 2) { h = h * 10 + *hours++ - '0'; digits++; }
    if (digits == 0) return false;
    if (*hours == ':') {
        if (hours[1] < '0' || hours[1] > '5' || hours[2] < '0' || hours[2] > '9') return false;
        m = (hours[1] - '0') * 10 + hours[2] - '0';
        hours += 3;
    }
    if (*hours != '\0' || h * 60 + m > (sign < 0 ? 12 : 14) * 60) return false;
    if (rule == NULL) summer = NONE;
    else if (!strcasecmp(rule, "US")) summer = US;
    else if (!strcasecmp(rule, "EU")) summer = EU;
    else return false;
    offset = sign * (h * HOUR + m * 60);
    return true;
}

void zone_print(void)
{
    unsigned minutes = (unsigned)(offset < 0 ? -offset : offset) / 60;

    printf("UTC%c%u", offset < 0 ? '-' : '+', minutes / 60);
    if (minutes % 60) printf(":%02u", minutes % 60);
    printf(", %s", summer == US ? "summer time US" : summer == EU ? "summer time EU" : "no summer time");
}

/* Days from 1970 to a day from 1980 on */
static uint32_t days(unsigned year, unsigned month, unsigned day)
{
    static const uint16_t before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    unsigned y = year - 1980;
    /* 1980 was a leap year. 2100 is none, and DOS dates end in 2107. */
    uint32_t n = 3652 + y * 365 + (y + 3) / 4 + before[month - 1] + (day - 1) + (y % 4 == 0 && month > 2);
    return year > 2100 || (year == 2100 && month > 2) ? n - 1 : n;
}

/* The first Sunday on that day or after it. 1970 began on a Thursday. */
static uint32_t sunday(unsigned year, unsigned month, unsigned day)
{
    uint32_t n = days(year, month, day);
    return n + (10 - n % 7) % 7;
}

/* Is that clock on summer time? seconds: since 1970, as the clock shows them */
static bool is_summer(unsigned year, uint32_t seconds)
{
    uint32_t from, to;

    if (summer == NONE) return false;
    if (summer == US) {
        from = year >= 2007 ? sunday(year, 3, 8) : year >= 1987 ? sunday(year, 4, 1) : sunday(year, 4, 24);
        to = year >= 2007 ? sunday(year, 11, 1) : sunday(year, 10, 25);
        from = from * DAY + 2 * HOUR;
        to = to * DAY + 2 * HOUR;
    } else {
        from = sunday(year, 3, 25) * DAY + 1 * HOUR + (uint32_t)offset;
        to = (year >= 1996 ? sunday(year, 10, 25) : sunday(year, 9, 24)) * DAY + 2 * HOUR + (uint32_t)offset;
    }
    return seconds >= from && seconds < to;
}

uint32_t zone_utc(uint16_t date, uint16_t time)
{
    unsigned year = 1980 + (date >> 9), month = date >> 5 & 15, day = date & 31;
    uint32_t t;

    if (month < 1 || month > 12 || day == 0) return 0;
    t = days(year, month, day) * DAY + (time >> 11) * (uint32_t)HOUR + (time >> 5 & 63u) * 60 + (time & 31u) * 2;
    return t - (uint32_t)offset - (is_summer(year, t) ? HOUR : 0);
}

void zone_split(uint32_t seconds, struct zone_time *t)
{
    uint32_t n = seconds / DAY, rest = seconds % DAY;

    t->hour = rest / HOUR;
    t->minute = rest / 60 % 60;
    t->second = rest % 60;
    /* From 1 March 1968 on, so that a leap day is the last one of a year of four */
    n += 671;
    if (n >= 48212) n++;                /* 29 February 2100 does not exist */
    t->year = 1968 + n / 1461 * 4;
    n %= 1461;
    t->year += n == 1460 ? 3 : n / 365;
    n = n == 1460 ? 365 : n % 365;
    t->month = (5 * n + 2) / 153;       /* 0: March */
    t->day = n - (153 * t->month + 2) / 5 + 1;
    t->month += 3;
    if (t->month > 12) { t->month -= 12; t->year++; }
}
