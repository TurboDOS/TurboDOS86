/* wolfSSL and wolfSSH want these names. Nothing that we use asks for the time. */
#ifndef WOLF_TIME_H
#define WOLF_TIME_H
typedef long time_t;
time_t time(time_t *t);
#endif
