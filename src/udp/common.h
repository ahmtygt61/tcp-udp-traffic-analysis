#ifndef UDP_COMMON_H
#define UDP_COMMON_H
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define CHUNK_SIZE 1000u
#define HEADER_SIZE 4u
#define MAX_PACKETS (UINT64_C(1) << 32)

static inline int parse_uint(const char *s, uint64_t max, uint64_t *out)
{
    char *end;
    if (!s || *s < '0' || *s > '9') return -1;
    errno = 0;
    unsigned long long n = strtoull(s, &end, 10);
    if (errno || *end || n > max) return -1;
    *out = n;
    return 0;
}

static inline int parse_positive(const char *s, double *out)
{
    char *end;
    if (!s || !*s) return -1;
    errno = 0;
    double n = strtod(s, &end);
    if (errno || *end || !isfinite(n) || n <= 0) return -1;
    *out = n;
    return 0;
}

static inline double monotonic_now(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) < 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

/* Empty CSV field means no meaningful rate can be calculated. */
static inline void print_rate(uint64_t bytes, double duration)
{
    if (duration > 0 && isfinite(duration))
        printf("%.6f", (double)bytes * 8 / duration / 1e6);
}
#endif
