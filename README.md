# Comparative Analysis of TCP and UDP Traffic

## Computer Networks — Project 13

This project compares the behavior of TCP and UDP under different network conditions using real network experiments. The C11/POSIX socket applications transmit the same binary file, allowing transfer duration, packet loss, goodput, protocol overhead and packet traffic to be compared.

## 1. Project Features

- TCP and UDP sender and receiver applications
- Target-rate pacing
- UDP sequence numbers for packet loss detection
- CSV measurement output
- Artificial packet loss with tc/netem
- Wireshark packet analysis and protocol overhead comparison
- 42 network experiments, 84 raw CSV files and 42 PCAPNG captures
- 15 annotated Wireshark screenshots and five comparison graphs

## 2. Technologies

| Technology | Purpose |
|---|---|
| C11 | Network application development |
| GCC | Compilation |
| POSIX Socket API | TCP and UDP communication |
| Linux / Ubuntu | Development and testing |
| Hyper-V | Virtual network environment |
| Makefile | Shared build process |
| Wireshark / tshark / dumpcap | Traffic capture and analysis |
| tc/netem | Artificial packet loss |
| Python | Automated testing and data analysis |
| PowerShell / .NET | Graph generation |
| Git / GitHub | Version control and team coordination |

## 3. System Architecture

```text
Sender VM                              Receiver VM
192.168.56.10                          192.168.56.11
     |                                      |
     |------ Hyper-V Private Switch --------|
     |                                      |
  tc/netem                            Traffic Capture
  Packet Loss                         Wireshark
```

The experiments were conducted between two Ubuntu Server 24.04 VMs running on Hyper-V. Artificial packet loss was applied only to the sender's outgoing test interface; traffic was captured at the receiver. TCP provides a reliable connection-oriented byte stream. The UDP application has no acknowledgment or automatic retransmission mechanism.

## 4. Common Technical Standards

| Parameter | Value |
|---|---|
| TCP port | 5000 |
| UDP port | 5001 |
| Common test data | 10,000,000 bytes |
| Application chunk | 1,000 bytes |
| UDP sequence number | 4 bytes |
| Initial sequence number | 0 |
| Full UDP payload | 1,004 bytes |
| UDP packets in common test | 10,000 |
| Baseline target rate | 5 Mbps |
| Timing | CLOCK_MONOTONIC |
| Measurement output | CSV |

A 1,000-byte application chunk does not represent a TCP segment size.

### UDP Datagram Payload

```text
+------------------+----------------------+
| Sequence Number  | Application Data     |
| 4 bytes          | 1000 bytes           |
+------------------+----------------------+
```

The sequence number uses `uint32_t` in network byte order. It is excluded from useful application data.

## 5. Repository Structure

```text
tcp-udp-traffic-analysis/
├── src/
│   ├── tcp/
│   └── udp/
├── scripts/
├── test_data/
│   └── payload.bin
├── results/
│   ├── tcp/
│   ├── udp/
│   └── comparison/
├── captures/
│   ├── tcp/
│   └── udp/
├── graphs/
├── docs/
├── tests/
├── Makefile
├── README.md
└── .gitignore
```

## 6. Installation

On Ubuntu or Debian-based Linux:

```bash
sudo apt update
sudo apt install build-essential git python3 wireshark tshark iproute2 iperf3
```

Clone the repository:

```bash
git clone -b develop https://github.com/ahmtygt61/tcp-udp-traffic-analysis.git
cd tcp-udp-traffic-analysis
```

Windows users can run the project under WSL. Keep data files on the Linux filesystem for performance tests.

## 7. Build

```bash
make       # Build all applications
make tcp   # Build TCP applications
make udp   # Build UDP applications
make clean # Remove build outputs
```

Executables: `tcp_sender`, `tcp_receiver`, `udp_sender`, `udp_receiver`.

The applications are compiled with C11 and `-O2 -Wall -Wextra -Wpedantic -Werror`.

## 8. Common Test Data

The repository includes `test_data/payload.bin`, the original file used in the comparative experiments. Do not regenerate or overwrite it when reproducing those experiments.

```bash
wc -c test_data/payload.bin
sha256sum test_data/payload.bin
```

Expected size: 10,000,000 bytes.

SHA-256:

```text
55720ea9a5fdd469cedbe29f0ccd66a585a20a9c3baa2d3133157d0c9e423876
```

Prepare a Linux filesystem working directory for localhost tests:

```bash
mkdir -p /tmp/tcpudp-demo
cp test_data/payload.bin /tmp/tcpudp-demo/payload.bin
```

## 9. Running the Applications

Run the sender and receiver in separate terminals in the repository root. Start the receiver first.

### 9.1 TCP Receiver

```bash
./tcp_receiver 5000 /tmp/tcpudp-demo/received_tcp.bin --expected-bytes 10000000
```

### 9.2 TCP Sender

```bash
./tcp_sender 127.0.0.1 5000 /tmp/tcpudp-demo/payload.bin 5
```

### 9.3 UDP Receiver

```bash
UDP_FIRST_TIMEOUT_S=120 ./udp_receiver 5001 /tmp/tcpudp-demo/received_udp.bin 10000
```

### 9.4 UDP Sender

```bash
./udp_sender 127.0.0.1 5001 /tmp/tcpudp-demo/payload.bin 5
```

The last sender argument specifies target rate in Mbps. The last UDP receiver argument specifies the expected datagram count. The UDP receiver does not overwrite existing output files; choose a new output filename for each repeat. For transfers between separate machines, replace `127.0.0.1` with the receiver's test-network IP address.

### 9.5 File Integrity Verification

After a lossless transfer:

```bash
cmp test_data/payload.bin /tmp/tcpudp-demo/received_tcp.bin && echo "TCP PASS"
cmp test_data/payload.bin /tmp/tcpudp-demo/received_udp.bin && echo "UDP PASS"
sha256sum test_data/payload.bin /tmp/tcpudp-demo/received_tcp.bin /tmp/tcpudp-demo/received_udp.bin
```

## 10. Experimental Scenarios

| Test ID | Configured packet loss | Target rate |
|---|---:|---:|
| T01 | 0% | 5 Mbps |
| T02 | 1% | 5 Mbps |
| T03 | 5% | 5 Mbps |
| T04 | 10% | 5 Mbps |
| T05 | 0% | 1 Mbps |
| T06 | 0% | 10 Mbps |
| T07 | 0% | 50 Mbps |

Each scenario was repeated three times for both protocols: 7 × 2 × 3 = 42 runs.

See [Network Setup](docs/network_setup.md) and [Test Methodology](docs/test_methodology.md) for the network configuration and experiment reproduction steps.

## 11. Measurement Methods

### Goodput

```text
Goodput (Mbps) = (Useful received bytes × 8)
                 / (Receive duration × 1,000,000)
```

Protocol headers and the UDP sequence number are excluded from useful data.

### UDP Packet Loss

```text
Loss (%) = (Packets sent - Unique packets received)
           / Packets sent × 100
```

The UDP receiver uses the expected packet count; the final analysis checks the actual sender count. TCP retransmission counts and UDP application-level loss are different metrics.

### Timing

Both send and receive durations use `CLOCK_MONOTONIC`. TCP connection establishment and UDP timeout waiting are excluded from transfer duration.

## 12. CSV Output

Sender:

```csv
sent_bytes,duration_s,send_rate_mbps,sent_packets,status
```

Receiver:

```csv
received_bytes,duration_s,goodput_mbps,received_packets,lost_packets,packet_loss_pct,status
```

TCP leaves UDP-specific packet-count and loss fields empty. Measurements can be redirected to CSV files:

```bash
./tcp_sender 127.0.0.1 5000 /tmp/tcpudp-demo/payload.bin 5 > /tmp/tcp_sender.csv
```

TCP also supports `--csv`. TCP status values: `OK`, `INCOMPLETE`, `FAILED`. UDP status values across sender and receiver: `complete`, `incomplete`, `no_data`, `error`. Successful sender status alone does not prove complete delivery.

## 13. Main Findings

The following values are arithmetic means of three repetitions at a 5 Mbps target rate.

| Configured loss | TCP goodput (Mbps) | UDP goodput (Mbps) | Actual UDP loss |
|---|---:|---:|---:|
| 0% | 5.0009 | 5.0000 | 0% |
| 1% | 5.0004 | 4.9511 | 0.987% |
| 5% | 4.9985 | 4.7584 | 4.843% |
| 10% | 4.6548 | 4.5071 | 9.873% |

- TCP delivered the expected 10,000,000 bytes in every common experiment.
- Useful UDP data decreased as artificial packet loss increased.
- In lossless conditions, both protocols achieved goodput close to the target rate.
- TCP transfer duration varied more at 10% loss.
- UDP had lower header and control overhead in receiver captures.

The results apply to the low-latency virtual test network. Neither protocol is assumed to be superior under all network conditions.

## 14. Graphs

- [Transfer Duration Comparison](graphs/transfer_duration_comparison.png)
- [Packet Loss and Useful Received Data](graphs/loss_vs_received_data.png)
- [Packet Loss and Goodput](graphs/loss_vs_goodput.png)
- [Target Rate and Goodput](graphs/target_rate_vs_goodput.png)
- [Protocol Overhead Comparison](graphs/protocol_overhead_comparison.png)

![Protocol Overhead Comparison](graphs/protocol_overhead_comparison.png)

## 15. Integration Tests

```bash
python3 tests/test_udp.py
```

All 12 UDP automated test groups passed. Final integration tests were conducted on 12 December 2026 using a clean repository copy.

| Test | Result |
|---|---|
| Makefile build commands | PASS |
| Compiler warning check | PASS |
| Common payload size and SHA-256 | PASS |
| UDP automated tests | 12/12 PASS |
| TCP normal transfer | PASS |
| UDP normal transfer — Linux filesystem | PASS |
| TCP file integrity | PASS |
| UDP file integrity | PASS |
| TCP incomplete data detection | PASS |

The TCP receiver expected 10,000 bytes, received 5,000 bytes and correctly reported `INCOMPLETE`.

### WSL Environment Note

The first UDP final test using the Windows filesystem (`/mnt/c`) showed 14.77% packet loss. A repeat after moving the data files to the Linux filesystem (`/tmp`) completed with zero packet loss and a matching SHA-256 hash. File I/O performance is a possible factor, but the exact cause was not independently established.

## 16. Measurement Limitations

- Both VMs ran on the same physical computer.
- Artificial packet loss was applied only to sender egress.
- Traffic was captured at the receiver; packets dropped at the sender are absent.
- GRO can affect the observed TCP frame and header counts.
- Overhead graphs use actual receiver-capture measurements. Estimated sender costs are treated separately.
- Each condition was repeated three times.

## 17. Team Members and Responsibilities

| Team member | Responsibility |
|---|---|
| Ahmet Yiğit | Team leadership, project infrastructure, standards, Makefile, integration and final delivery |
| Hasan Demir | TCP sender and receiver |
| Elif Yırtıcı | UDP sender and receiver |
| Burak Özyurt | Network environment and common experiments |
| Ahmet Öztürk | TCP traffic and protocol overhead analysis |
| Utku Çal | UDP traffic analysis, comparison tables and graphs |

Task allocation, development progress and code reviews were tracked through GitHub Issues, commits and Pull Requests.

See [Individual Contributions](docs/contributions.md) for individual responsibilities.
