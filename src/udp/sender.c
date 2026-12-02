#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include "common.h"
#include <arpa/inet.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    uint64_t port, bytes = 0, packets = 0;
    double rate, start = 0, end = 0;
    const char *status = "error";
    FILE *input = NULL;
    int sock = -1, rc = 1;
    puts("sent_bytes,duration_s,send_rate_mbps,sent_packets,status");
    if (argc != 5 || parse_uint(argv[2], 65535, &port) || !port ||
        parse_positive(argv[4], &rate) || rate < 0.000001 || rate > 1000000) {
        fprintf(stderr, "Usage: %s IPv4 PORT FILE RATE_MBPS (0.000001..1000000)\n", argv[0]);
        goto finish;
    }
    struct sockaddr_in dest = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};
    if (inet_pton(AF_INET, argv[1], &dest.sin_addr) != 1) {
        fprintf(stderr, "Invalid IPv4 address\n");
        goto finish;
    }
    input = fopen(argv[3], "rb");
    if (!input) { perror("fopen"); goto finish; }
    struct stat st;
    if (fstat(fileno(input), &st) < 0) { perror("fstat"); goto finish; }
    if (!S_ISREG(st.st_mode) || st.st_size < 0 ||
        (uint64_t)st.st_size > MAX_PACKETS * CHUNK_SIZE) {
        fprintf(stderr, "Input must be a regular file fitting the sequence range\n");
        goto finish;
    }
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { perror("socket"); goto finish; }
    unsigned char buffer[HEADER_SIZE + CHUNK_SIZE];
    for (;;) {
        size_t n = fread(buffer + HEADER_SIZE, 1, CHUNK_SIZE, input);
        if (ferror(input)) { perror("fread"); goto finish; }
        if (!n) break;
        if (packets >= MAX_PACKETS) {
            fprintf(stderr, "Sequence range exhausted\n"); goto finish;
        }
        if (packets) {
            /* Absolute deadlines avoid accumulating relative-sleep drift. */
            double deadline = start + (double)bytes * 8 / (rate * 1e6);
            struct timespec ts = {.tv_sec = (time_t)deadline,
                .tv_nsec = (long)((deadline - (double)(time_t)deadline) * 1e9)};
            int err;
            do { err = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL); }
            while (err == EINTR);
            if (err) { errno = err; perror("clock_nanosleep"); goto finish; }
        }
        uint32_t seq = htonl((uint32_t)packets);
        memcpy(buffer, &seq, HEADER_SIZE);
        if (!packets) start = monotonic_now();
        ssize_t sent;
        do { sent = sendto(sock, buffer, n + HEADER_SIZE, 0,
                          (struct sockaddr *)&dest, sizeof(dest)); }
        while (sent < 0 && errno == EINTR);
        end = monotonic_now();
        if (sent < 0) { perror("sendto"); goto finish; }
        if ((size_t)sent != n + HEADER_SIZE) {
            fprintf(stderr, "Incomplete datagram send\n"); goto finish;
        }
        bytes += n;
        packets++;
    }
    status = "complete";
    rc = 0;
finish:
    if (input && fclose(input) != 0) { perror("fclose"); status = "error"; rc = 1; }
    if (sock >= 0 && close(sock) != 0) { perror("close"); status = "error"; rc = 1; }
    double duration = end > start ? end - start : 0;
    printf("%" PRIu64 ",%.9f,", bytes, duration);
    print_rate(bytes, duration);
    printf(",%" PRIu64 ",%s\n", packets, status);
    return rc;
}
