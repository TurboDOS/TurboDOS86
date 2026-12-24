/* test_zone.c - compares zone.c with the time zones of Linux, "make test-zone": every
 * half hour from 1980 to the end of 2105, both ways. It runs here, not on TurboDOS. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "zone.h"

static int failed;

static void fail(const char *what, const char *zone, time_t t, uint32_t is)
{
    struct tm *g = gmtime(&t);
    if (failed++ < 10) printf("%s %s: %04d-%02d-%02d %02d:%02d UTC gives %u, not %u\n", what, zone,
                              g->tm_year + 1900, g->tm_mon + 1, g->tm_mday, g->tm_hour, g->tm_min, is, (unsigned)t);
}

static uint32_t from(const struct tm *l)
{
    return zone_utc((uint16_t)((l->tm_year - 80) << 9 | (l->tm_mon + 1) << 5 | l->tm_mday),
                    (uint16_t)(l->tm_hour << 11 | l->tm_min << 5 | l->tm_sec / 2));
}

static void zone(const char *name, int first_year, const char *hours, const char *rule)
{
    unsigned n = 0, twice = 0;

    setenv("TZ", name, 1);
    tzset();
    if (localtime(&(time_t){0})->tm_gmtoff == 0 && atoi(hours) != 0) { printf("no time zone %s here\n", name); failed++; return; }
    if (!zone_set(hours, rule)) { printf("%s %s was not taken\n", hours, rule); failed++; return; }
    for (time_t t = 315532800; t < 4291747200; t += 1800, n++) {        /* to 2106 */
        time_t before = t - 3600;
        struct tm l = *localtime(&t), b = *localtime(&before);
        uint32_t is;
        if (l.tm_year < 80 || l.tm_year + 1900 < first_year) continue;
        is = from(&l);
        if (b.tm_isdst > 0 && l.tm_isdst == 0 && b.tm_hour == l.tm_hour) {     /* the second time */
            twice++;
            if (is != (uint32_t)before) fail("second hour", name, t, is);
        } else if (is != (uint32_t)t) fail("UTC", name, t, is);
    }
    printf("%-20s %u times, %u in an hour that comes twice\n", name, n, twice);
}

int main(void)
{
    static const char *const bad[][2] = { { "", NULL }, { "-", NULL }, { "-13", NULL }, { "15", NULL }, { "+14:30", NULL },
        { "5:60", NULL }, { "5:3", NULL }, { "5:", NULL }, { "EST", NULL }, { "-5x", NULL }, { "-5", "UK" }, { "100", NULL } };

    zone("UTC", 1980, "0", NULL);
    zone("America/New_York", 1980, "-5", "US");
    zone("America/Los_Angeles", 1980, "-8", "us");
    zone("America/Phoenix", 1980, "-7", NULL);
    zone("Europe/Berlin", 1981, "+1", "EU");            /* in 1980 it began in April */
    zone("Europe/Helsinki", 1983, "2", "EU");
    zone("Asia/Kolkata", 1980, "+5:30", NULL);
    for (time_t t = 315532800; t < 4294967295; t += 40001) {
        struct zone_time z;
        struct tm *g = gmtime(&t);
        zone_split((uint32_t)t, &z);
        if ((int)z.year != g->tm_year + 1900 || (int)z.month != g->tm_mon + 1 || (int)z.day != g->tm_mday
            || (int)z.hour != g->tm_hour || (int)z.minute != g->tm_min || (int)z.second != g->tm_sec) fail("split", "", t, 0);
    }
    for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); i++)
        if (zone_set(bad[i][0], bad[i][1])) { printf("TIMEZONE %s was taken\n", bad[i][0]); failed++; }
    if (zone_utc(0, 0) != 0) { printf("no date gives a time\n"); failed++; }
    printf(failed ? "%d FAILED\n" : "all right\n", failed);
    return failed != 0;
}
