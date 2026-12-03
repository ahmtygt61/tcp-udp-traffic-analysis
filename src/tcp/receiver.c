#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define DEFAULT_PORT 5000
#define DEFAULT_OUTPUT_FILE "received_tcp.bin"
#define RECV_BUF_SIZE 4096

typedef struct {
    int port;
    const char *output_path;
    const char *csv_path;
    uint64_t expected_bytes;
    int has_expected_bytes;
} receiver_config_t;

static void print_usage(const char *prog) {
    fprintf(stderr,
            "Usage: %s [port] [output_file] [--expected-bytes <count>] [--csv <path>]\n"
            "Defaults: port=%d output_file=%s\n",
            prog, DEFAULT_PORT, DEFAULT_OUTPUT_FILE);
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

static int parse_expected_bytes(const char *str, uint64_t *out_bytes) {
    char *end = NULL;
    errno = 0;
    unsigned long long val = strtoull(str, &end, 10);
    if (errno != 0 || end == str || *end != '\0' || str[0] == '-' ||
        val > (unsigned long long)UINT64_MAX) {
        return -1;
    }
    *out_bytes = (uint64_t)val;
    return 0;
}

static int parse_args(int argc, char **argv, receiver_config_t *cfg) {
    cfg->port = DEFAULT_PORT;
    cfg->output_path = DEFAULT_OUTPUT_FILE;
    cfg->csv_path = NULL;
    cfg->expected_bytes = 0;
    cfg->has_expected_bytes = 0;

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
        if (strcmp(argv[i], "--expected-bytes") == 0) {
            if (i + 1 >= argc ||
                parse_expected_bytes(argv[i + 1], &cfg->expected_bytes) != 0) {
                fprintf(stderr, "Error: --expected-bytes requires a non-negative byte count.\n");
                return -1;
            }
            cfg->has_expected_bytes = 1;
            i++;
            continue;
        }

        switch (pos) {
            case 0:
                cfg->port = parse_port(argv[i]);
                if (cfg->port < 0) {
                    fprintf(stderr, "Error: invalid port '%s' (expected 1-65535).\n", argv[i]);
                    return -1;
                }
                break;
            case 1:
                cfg->output_path = argv[i];
                break;
            case 2:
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

static int create_listen_socket(int port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        fprintf(stderr, "Error: socket() failed: %s\n", strerror(errno));
        return -1;
    }

    int opt = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        fprintf(stderr, "Warning: setsockopt(SO_REUSEADDR) failed: %s\n", strerror(errno));
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);

    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        fprintf(stderr, "Error: bind(port=%d) failed: %s\n", port, strerror(errno));
        close(sock);
        return -1;
    }

    if (listen(sock, 1) < 0) {
        fprintf(stderr, "Error: listen() failed: %s\n", strerror(errno));
        close(sock);
        return -1;
    }

    return sock;
}

static int write_all(FILE *fp, const uint8_t *buf, size_t len) {
    size_t offset = 0;
    while (offset < len) {
        size_t written = fwrite(buf + offset, 1, len - offset, fp);
        if (written == 0) {
            return -1;
        }
        offset += written;
    }
    return 0;
}

static int64_t timespec_diff_ns(const struct timespec *end, const struct timespec *start) {
    return (int64_t)(end->tv_sec - start->tv_sec) * 1000000000LL +
           (int64_t)(end->tv_nsec - start->tv_nsec);
}

static int emit_csv(FILE *out, uint64_t received_bytes, double duration_s, double goodput_mbps,
                    const char *status) {
    if (fprintf(out,
                "received_bytes,duration_s,goodput_mbps,received_packets,lost_packets,"
                "packet_loss_pct,status\n") < 0 ||
        fprintf(out, "%llu,%.6f,%.6f,,,,%s\n",
                (unsigned long long)received_bytes, duration_s, goodput_mbps, status) < 0) {
        return -1;
    }
    return 0;
}

static int write_csv_results(const char *csv_path, uint64_t received_bytes, double duration_s,
                             double goodput_mbps, const char *status) {
    if (emit_csv(stdout, received_bytes, duration_s, goodput_mbps, status) != 0 ||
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
        int write_failed = emit_csv(csv_fp, received_bytes, duration_s, goodput_mbps, status) != 0;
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
    receiver_config_t cfg;
    int parse_rc = parse_args(argc, argv, &cfg);
    if (parse_rc != 0) {
        return (parse_rc > 0) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    signal(SIGPIPE, SIG_IGN);

    FILE *out_fp = fopen(cfg.output_path, "wb");
    if (out_fp == NULL) {
        fprintf(stderr, "Error: cannot open output file '%s': %s\n",
                cfg.output_path, strerror(errno));
        write_csv_results(cfg.csv_path, 0, 0.0, 0.0, "FAILED");
        return EXIT_FAILURE;
    }

    int listen_sock = create_listen_socket(cfg.port);
    if (listen_sock < 0) {
        fclose(out_fp);
        write_csv_results(cfg.csv_path, 0, 0.0, 0.0, "FAILED");
        return EXIT_FAILURE;
    }

    fprintf(stderr, "Listening on port %d...\n", cfg.port);

    struct sockaddr_in peer_addr;
    socklen_t peer_len = sizeof(peer_addr);
    int client_sock = -1;
    for (;;) {
        client_sock = accept(listen_sock, (struct sockaddr *)&peer_addr, &peer_len);
        if (client_sock < 0) {
            if (errno == EINTR) {
                continue;
            }
            fprintf(stderr, "Error: accept() failed: %s\n", strerror(errno));
            close(listen_sock);
            fclose(out_fp);
            write_csv_results(cfg.csv_path, 0, 0.0, 0.0, "FAILED");
            return EXIT_FAILURE;
        }
        break;
    }

    char peer_ip[INET_ADDRSTRLEN] = "unknown";
    inet_ntop(AF_INET, &peer_addr.sin_addr, peer_ip, sizeof(peer_ip));
    fprintf(stderr, "Accepted connection from %s:%u\n", peer_ip, ntohs(peer_addr.sin_port));

    uint8_t buf[RECV_BUF_SIZE];
    uint64_t received_bytes = 0;
    int transfer_ok = 1;
    int has_data = 0;
    struct timespec t_first = {0, 0};
    struct timespec t_last = {0, 0};

    for (;;) {
        ssize_t n = recv(client_sock, buf, sizeof(buf), 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            fprintf(stderr, "Error: recv() failed: %s\n", strerror(errno));
            transfer_ok = 0;
            break;
        }
        if (n == 0) {
            /* Peer closed write side cleanly (EOF). */
            break;
        }

        struct timespec now;
        if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
            fprintf(stderr, "Error: clock_gettime failed: %s\n", strerror(errno));
            transfer_ok = 0;
            break;
        }
        if (!has_data) {
            t_first = now;
            has_data = 1;
        }
        t_last = now;

        if (write_all(out_fp, buf, (size_t)n) != 0) {
            fprintf(stderr, "Error: failed writing '%s': %s\n",
                    cfg.output_path, strerror(errno));
            transfer_ok = 0;
            break;
        }
        received_bytes += (uint64_t)n;
    }

    if (cfg.has_expected_bytes && received_bytes != cfg.expected_bytes) {
        fprintf(stderr, "Error: expected %llu bytes but received %llu bytes.\n",
                (unsigned long long)cfg.expected_bytes,
                (unsigned long long)received_bytes);
        transfer_ok = 0;
    }

    if (fclose(out_fp) != 0) {
        fprintf(stderr, "Error: failed closing '%s': %s\n",
                cfg.output_path, strerror(errno));
        transfer_ok = 0;
    }
    if (close(client_sock) != 0) {
        fprintf(stderr, "Error: failed closing client connection: %s\n", strerror(errno));
        transfer_ok = 0;
    }
    if (close(listen_sock) != 0) {
        fprintf(stderr, "Error: failed closing listening socket: %s\n", strerror(errno));
        transfer_ok = 0;
    }

    double duration_s = 0.0;
    double goodput_mbps = 0.0;
    if (has_data) {
        int64_t elapsed_ns = timespec_diff_ns(&t_last, &t_first);
        if (elapsed_ns > 0) {
            duration_s = (double)elapsed_ns / 1000000000.0;
            goodput_mbps = ((double)received_bytes * 8.0) / (duration_s * 1000000.0);
        }
    }

    const char *status = "OK";
    if (!transfer_ok) {
        status = (received_bytes > 0) ? "INCOMPLETE" : "FAILED";
    } else if (received_bytes == 0) {
        status = "FAILED";
    }

    int csv_ok = write_csv_results(cfg.csv_path, received_bytes, duration_s, goodput_mbps,
                                   status) == 0;
    return (strcmp(status, "OK") == 0 && csv_ok) ? EXIT_SUCCESS : EXIT_FAILURE;
}
