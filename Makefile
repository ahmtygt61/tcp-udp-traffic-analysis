
CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror

TCP_TARGETS = tcp_sender tcp_receiver
UDP_TARGETS = udp_sender udp_receiver

TARGETS = $(TCP_TARGETS) $(UDP_TARGETS)

.PHONY: all tcp udp clean

all: $(TARGETS)

tcp: $(TCP_TARGETS)

udp: $(UDP_TARGETS)

tcp_sender: src/tcp/sender.c
	$(CC) $(CFLAGS) $< -o $@

tcp_receiver: src/tcp/receiver.c
	$(CC) $(CFLAGS) $< -o $@

udp_sender: src/udp/sender.c src/udp/common.h
	$(CC) $(CFLAGS) $< -o $@

udp_receiver: src/udp/receiver.c src/udp/common.h
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -f $(TARGETS)
