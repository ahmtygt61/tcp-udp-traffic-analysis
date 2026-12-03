#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <math.h>
#include <netdb.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define DEFAULT_IP "127.0.0.1"
#define DEFAULT_PORT "5000"
#define DEFAULT_FILE "test_data/payload.bin"
#define DEFAULT_RATE_MBPS 5.0
#define APP_CHUNK_SIZE 1000

typedef struct {
    const char *ip;
    const char *port;
    const char *file_path;
    double target_mbps;
    const char *csv_path;
} sender_config_t;

static void print_usage(const char *prog) {
    fprintf(stderr,
            "Usage: %s [ip] [port] [file_path] [target_mbps] [--csv <path>]\n"
            "Defaults: ip=%s port=%s file=%s target_mbps=%.2f\n",
            prog, DEFAULT_IP, DEFAULT_PORT, DEFAULT_FILE, DEFAULT_RATE_MBPS);
}

static int parse_port(const char *str) {
    char *end = NULL;
    errno = 0;
    long val = strtol(str, &end, 10);
    if (errno != 0 || end == str || *end != '\0' || val < 1 || val > 65535) {
        return -1;
    }
    return (int)val;
}

static int parse_rate(const char *str, double *out_rate) {
    char *end = NULL;
    errno = 0;
    double val = strtod(str, &end);
    if (errno != 0 || end == str || *end != '\0' || !isfinite(val) || val <= 0.0) {
        return -1;
    }
    *out_rate = val;
    return 0;
}

static int parse_args(int argc, char **argv, sender_config_t *cfg) {
    cfg->ip = DEFAULT_IP;
    cfg->port = DEFAULT_PORT;
    cfg->file_path = DEFAULT_FILE;
    cfg->target_mbps = DEFAULT_RATE_MBPS;
    cfg->csv_path = NULL;

    int pos = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 1;
        }
        if (strcmp(argv[i], "--csv") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --csv requires a file path.\n");
                return -1;
            }
            cfg->csv_path = argv[++i];
            continue;
        }

        switch (pos) {
            case 0:
                cfg->ip = argv[i];
                break;
            case 1:
                if (parse_port(argv[i]) < 0) {
                    fprintf(stderr, "Error: invalid port '%s' (expected 1-65535).\n", argv[i]);
                    return -1;
                }
                cfg->port = argv[i];
                break;
            case 2:
                cfg->file_path = argv[i];
                break;
            case 3:
                if (parse_rate(argv[i], &cfg->target_mbps) < 0) {
                    fprintf(stderr, "Error: invalid target rate '%s' Mbps.\n", argv[i]);
                    return -1;
                }
                break;
            case 4:
                cfg->csv_path = argv[i];
                break;
            default:
                fprintf(stderr, "Error: unexpected argument '%s'.\n", argv[i]);
                return -1;
        }
        pos++;
    }
    return 0;
}

static int connect_tcp(const char *ip, const char *port) {
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *res = NULL;
    int gai_err = getaddrinfo(ip, port, &hints, &res);
    if (gai_err != 0) {
        fprintf(stderr, "Error: getaddrinfo(%s:%s): %s\n", ip, port, gai_strerror(gai_err));
        return -1;
    }

    int sock = -1;
    int last_errno = 0;
    for (struct addrinfo *p = res; p != NULL; p = p->ai_next) {
        sock = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sock < 0) {
            last_errno = errno;
            continue;
        }
        if (connect(sock, p->ai_addr, p->ai_addrlen) == 0) {
            break;
        }
        last_errno = errno;
        close(sock);
        sock = -1;
    }

    freeaddrinfo(res);
    if (sock < 0) {
        fprintf(stderr, "Error: connect to %s:%s failed: %s\n", ip, port, strerror(last_errno));
    }
    return sock;
}

static int send_all(int sock, const uint8_t *buf, size_t len, size_t *bytes_written) {
    size_t offset = 0;
    while (offset < len) {
        ssize_t n = send(sock, buf + offset, len - offset, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            *bytes_written = offset;
            return -1;
        }
        if (n == 0) {
            *bytes_written = offset;
            return -1;
        }
        offset += (size_t)n;
    }
    *bytes_written = offset;
    return 0;
}

static int64_t timespec_diff_ns(const struct timespec *end, const struct timespec *start) {
    return (int64_t)(end->tv_sec - start->tv_sec) * 1000000000LL +
           (int64_t)(end->tv_nsec - start->tv_nsec);
}

static void sleep_ns(int64_t ns) {
    if (ns <= 0) {
        return;
    }
    struct timespec req;
    req.tv_sec = ns / 1000000000LL;
    req.tv_nsec = ns % 1000000000LL;
    while (nanosleep(&req, &req) == -1 && errno == EINTR) {
        /* Resume remaining sleep if interrupted by a signal. */
    }
}

static void pace_transfer(const struct timespec *t_start, uint64_t sent_bytes, double target_mbps) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return;
    }
    double target_ns_f = ((double)sent_bytes * 8.0 * 1000.0) / target_mbps;
    int64_t target_ns = (int64_t)target_ns_f;
    int64_t elapsed_ns = timespec_diff_ns(&now, t_start);
    if (target_ns > elapsed_ns) {
        sleep_ns(target_ns - elapsed_ns);
    }
}

static int emit_csv(FILE *out, uint64_t sent_bytes, double duration_s, double rate_mbps,
                    const char *status) {
    if (fprintf(out, "sent_bytes,duration_s,send_rate_mbps,sent_packets,status\n") < 0 ||
        fprintf(out, "%llu,%.6f,%.6f,,%s\n",
                (unsigned long long)sent_bytes, duration_s, rate_mbps, status) < 0) {
        return -1;
    }
    return 0;
}

static int write_csv_results(const char *csv_path, uint64_t sent_bytes, double duration_s,
                             double rate_mbps, const char *status) {
    if (emit_csv(stdout, sent_bytes, duration_s, rate_mbps, status) != 0 ||
        fflush(stdout) != 0) {
        fprintf(stderr, "Error: failed writing CSV results to stdout: %s\n", strerror(errno));
        return -1;
    }
    if (csv_path != NULL) {
        FILE *csv_fp = fopen(csv_path, "w");
        if (csv_fp == NULL) {
            fprintf(stderr, "Error: failed to open CSV output '%s': %s\n",
                    csv_path, strerror(errno));
            return -1;
        }
        int write_failed = emit_csv(csv_fp, sent_bytes, duration_s, rate_mbps, status) != 0;
        if (fclose(csv_fp) != 0) {
            write_failed = 1;
        }
        if (write_failed) {
            fprintf(stderr, "Error: failed writing CSV output '%s': %s\n",
                    csv_path, strerror(errno));
            return -1;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    sender_config_t cfg;
    int parse_rc = parse_args(argc, argv, &cfg);
    if (parse_rc != 0) {
        return (parse_rc > 0) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    /* Prevent SIGPIPE from terminating the process if the receiver closes early. */
    signal(SIGPIPE, SIG_IGN);

    FILE *fp = fopen(cfg.file_path, "rb");
    if (fp == NULL) {
        fprintf(stderr, "Error: cannot open input file '%s': %s\n",
                cfg.file_path, strerror(errno));
        write_csv_results(cfg.csv_path, 0, 0.0, 0.0, "FAILED");
        return EXIT_FAILURE;
    }

    int sock = connect_tcp(cfg.ip, cfg.port);
    if (sock < 0) {
        fclose(fp);
        write_csv_results(cfg.csv_path, 0, 0.0, 0.0, "FAILED");
        return EXIT_FAILURE;
    }

    uint8_t buf[APP_CHUNK_SIZE];
    uint64_t sent_bytes = 0;
    int transfer_ok = 1;
    int timer_started = 0;
    struct timespec t_start = {0, 0};
    struct timespec t_end = {0, 0};

    for (;;) {
        size_t nread = fread(buf, 1, sizeof(buf), fp);
        if (nread == 0) {
            if (ferror(fp)) {
                fprintf(stderr, "Error: failed reading '%s': %s\n",
                        cfg.file_path, strerror(errno));
                transfer_ok = 0;
            }
            break;
        }

        if (!timer_started) {
            if (clock_gettime(CLOCK_MONOTONIC, &t_start) != 0) {
                fprintf(stderr, "Error: clock_gettime failed: %s\n", strerror(errno));
                transfer_ok = 0;
                break;
            }
            timer_started = 1;
        } else {
            pace_transfer(&t_start, sent_bytes, cfg.target_mbps);
        }

        size_t sent_chunk = 0;
        if (send_all(sock, buf, nread, &sent_chunk) != 0) {
            fprintf(stderr, "Error: send failed: %s\n", strerror(errno));
            sent_bytes += (uint64_t)sent_chunk;
            transfer_ok = 0;
            break;
        }
        sent_bytes += (uint64_t)sent_chunk;
    }

    if (timer_started) {
        if (clock_gettime(CLOCK_MONOTONIC, &t_end) != 0) {
            fprintf(stderr, "Error: clock_gettime failed: %s\n", strerror(errno));
            transfer_ok = 0;
        }
    }

    /* Half-close write direction and wait for peer FIN to verify clean TCP teardown. */
    if (shutdown(sock, SHUT_WR) == 0) {
        uint8_t drain;
        for (;;) {
            ssize_t r = recv(sock, &drain, 1, 0);
            if (r == 0) {
                break;
            }
            if (r < 0) {
                if (errno == EINTR) {
                    continue;
                }
                fprintf(stderr, "Error: connection error during teardown: %s\n", strerror(errno));
                transfer_ok = 0;
                break;
            }
        }
    } else {
        fprintf(stderr, "Error: shutdown(SHUT_WR) failed: %s\n", strerror(errno));
        transfer_ok = 0;
    }

    if (close(sock) != 0) {
        fprintf(stderr, "Error: failed closing connection: %s\n", strerror(errno));
        transfer_ok = 0;
    }
    if (fclose(fp) != 0) {
        fprintf(stderr, "Error: failed closing input file '%s': %s\n",
                cfg.file_path, strerror(errno));
        transfer_ok = 0;
    }

    double duration_s = 0.0;
    double send_rate_mbps = 0.0;
    if (timer_started) {
        int64_t elapsed_ns = timespec_diff_ns(&t_end, &t_start);
        if (elapsed_ns > 0) {
            duration_s = (double)elapsed_ns / 1000000000.0;
            send_rate_mbps = ((double)sent_bytes * 8.0) / (duration_s * 1000000.0);
        }
    }

    const char *status = "OK";
    if (!transfer_ok) {
        status = (sent_bytes > 0) ? "INCOMPLETE" : "FAILED";
    } else if (sent_bytes == 0) {
        status = "FAILED";
    }

    int csv_ok = write_csv_results(cfg.csv_path, sent_bytes, duration_s, send_rate_mbps,
                                   status) == 0;
    return (transfer_ok && sent_bytes > 0 && csv_ok) ? EXIT_SUCCESS : EXIT_FAILURE;
}
