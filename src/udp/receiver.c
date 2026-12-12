#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include "common.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int timeout_setting(const char *name, double *value)
{
    const char *s = getenv(name);
    return s && (parse_positive(s, value) || *value > 86400) ? -1 : 0;
}

int main(int argc, char **argv)
{
    uint64_t port, expected = 0, count = 0, bytes = 0;
    uint64_t duplicates = 0, reordered = 0, invalid = 0, foreign = 0;
    uint32_t highest = 0;
    double first_timeout = 10, idle_timeout = 3, first = 0, last = 0;
    int sock = -1, file = -1, rc = 1;
    unsigned char *seen = NULL;
    const char *status = "error";
    puts("received_bytes,duration_s,goodput_mbps,received_packets,lost_packets,packet_loss_pct,status");
    if (argc != 4 || parse_uint(argv[1], 65535, &port) || !port ||
        parse_uint(argv[3], MAX_PACKETS, &expected) ||
        timeout_setting("UDP_FIRST_TIMEOUT_S", &first_timeout) ||
        timeout_setting("UDP_IDLE_TIMEOUT_S", &idle_timeout)) {
        fprintf(stderr, "Usage: %s PORT OUTPUT_FILE EXPECTED_PACKETS\n", argv[0]);
        goto finish;
    }
    seen = calloc((size_t)((expected + 7) / 8) + 1, 1);
    if (!seen) { perror("calloc"); goto finish; }
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { perror("socket"); goto finish; }
    struct sockaddr_in local = {.sin_family = AF_INET,
        .sin_port = htons((uint16_t)port), .sin_addr.s_addr = htonl(INADDR_ANY)};
    if (bind(sock, (struct sockaddr *)&local, sizeof(local)) < 0) {
        perror("bind"); goto finish;
    }
    /* Never silently overwrite a prior experiment or the sender's input. */
    file = open(argv[2], O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (file < 0) { perror("open output"); goto finish; }
    fprintf(stderr, "Ready on UDP port %" PRIu64 "\n", port);
    double deadline = monotonic_now() + first_timeout;
    struct sockaddr_in peer = {0};
    while (count < expected) {
        double remaining = deadline - monotonic_now();
        if (remaining <= 0) {
            status = count ? "incomplete" : "no_data";
            rc = 2;
            goto finish;
        }
        struct pollfd pfd = {.fd = sock, .events = POLLIN};
        int ready = poll(&pfd, 1, (int)(remaining * 1000) + 1);
        if (ready < 0) {
            if (errno == EINTR) continue;
            perror("poll"); goto finish;
        }
        if (!ready) continue;
        if (!(pfd.revents & POLLIN)) {
            fprintf(stderr, "Socket poll error\n"); goto finish;
        }
        unsigned char buffer[HEADER_SIZE + CHUNK_SIZE + 1];
        struct sockaddr_in source;
        socklen_t source_len = sizeof(source);
        ssize_t n = recvfrom(sock, buffer, sizeof(buffer), 0,
                             (struct sockaddr *)&source, &source_len);
        double arrival = monotonic_now();
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("recvfrom"); goto finish;
        }
        if (n <= HEADER_SIZE || n > HEADER_SIZE + CHUNK_SIZE) { invalid++; continue; }
        uint32_t seq;
        memcpy(&seq, buffer, HEADER_SIZE);
        seq = ntohl(seq);
        size_t useful = (size_t)n - HEADER_SIZE;
        if ((uint64_t)seq >= expected ||
            ((uint64_t)seq != expected - 1 && useful != CHUNK_SIZE)) {
            invalid++; continue;
        }
        if (count && (source.sin_addr.s_addr != peer.sin_addr.s_addr ||
                      source.sin_port != peer.sin_port)) { foreign++; continue; }
        unsigned char mask = (unsigned char)(1u << (seq % 8));
        if (seen[seq / 8] & mask) { duplicates++; continue; }
        size_t written = 0;
        while (written < useful) {
            ssize_t w = pwrite(file, buffer + HEADER_SIZE + written, useful - written,
                               (off_t)((uint64_t)seq * CHUNK_SIZE + written));
            if (w < 0 && errno == EINTR) continue;
            if (w <= 0) { perror("pwrite"); goto finish; }
            written += (size_t)w;
        }
        if (!count) { first = arrival; peer = source; }
        else if (seq < highest) reordered++;
        if (seq > highest) highest = seq;
        seen[seq / 8] |= mask;
        count++;
        bytes += useful;
        last = arrival;
        /* Only new valid data extends the deadline, never noise or duplicates. */
        deadline = arrival + idle_timeout;
    }
    status = "complete";
    rc = 0;
finish:
    if (file >= 0 && close(file) != 0) { perror("close output"); status = "error"; rc = 1; }
    if (sock >= 0 && close(sock) != 0) { perror("close socket"); status = "error"; rc = 1; }
    free(seen);
    double duration = count > 1 && last > first ? last - first : 0;
    printf("%" PRIu64 ",%.9f,", bytes, duration);
    print_rate(bytes, duration);
    printf(",%" PRIu64 ",%" PRIu64 ",", count, expected - count);
    if (expected) printf("%.6f", (double)(expected - count) * 100 / (double)expected);
    printf(",%s\n", status);
    fprintf(stderr, "duplicates=%" PRIu64 " out_of_order=%" PRIu64
            " invalid=%" PRIu64 " foreign=%" PRIu64 "\n",
            duplicates, reordered, invalid, foreign);
    return rc;
}
