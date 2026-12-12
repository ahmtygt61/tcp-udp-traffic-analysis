# Individual Contributions

## Computer Networks — Project 13
### Comparative Analysis of TCP and UDP Traffic

This document describes each team member's responsibilities and individual contributions. Tasks were tracked through GitHub Issues and completed work through commits and Pull Requests.

## 1. Team Members and Task Allocation

| Team member | GitHub | Responsibility | Issue |
|---|---|---|---|
| Ahmet Yiğit | ahmtygt61 | Team leadership, infrastructure, integration and final delivery | #9, #10 |
| Hasan Demir | hasandemir34 | TCP application development | #1 |
| Elif Yırtıcı | ElifYirtici00 | UDP application development | #3 |
| Burak Özyurt | Burak-Ozyurt | Network environment and comparative experiments | #2, #8 |
| Ahmet Öztürk | Ahmetozturk0 | TCP traffic and protocol overhead analysis | #4, #5 |
| Utku Çal | UtkuCal | UDP traffic analysis, comparison tables and graphs | #6, #7 |

## 2. Individual Contributions

### 2.1 Ahmet Yiğit — Team Leader

- Established the GitHub repository and project management infrastructure.
- Allocated tasks and defined common technical standards and application interfaces.
- Designed the experimental scenarios and test matrix.
- Prepared and updated the README.
- Reviewed pull requests and provided technical feedback.
- Integrated the TCP and UDP applications and prepared the shared Makefile and .gitignore.
- Coordinated the common network experiments.
- Reviewed measurement results, packet analyses and comparison graphs.
- Conducted final build and execution tests using a clean repository copy.
- Verified TCP and UDP file integrity.
- Coordinated report preparation, presentation and final delivery.

**Related work:** Issues #9 and #10; PR #15.

### 2.2 Hasan Demir — TCP Application Development

- Developed the TCP sender and receiver using C11 and POSIX sockets.
- Implemented binary file transfer, partial send/receive handling and rate pacing.
- Managed connection establishment and termination.
- Implemented error handling and expected byte-count validation.
- Measured transfer duration, achieved sending rate and goodput.
- Implemented CSV measurement output and prepared TCP application documentation.

**Main files:**

- `src/tcp/sender.c`
- `src/tcp/receiver.c`
- `docs/tcp_implementation.md`

**Related work:** Issue #1; PR #13.

### 2.3 Elif Yırtıcı — UDP Application Development

- Developed the UDP sender and receiver applications.
- Implemented the four-byte application-level sequence number and pacing.
- Counted unique received datagrams and missing packets.
- Handled duplicates, out-of-order and invalid datagrams.
- Implemented receiver timeouts and sequence-based file writes.
- Implemented CSV output.
- Prepared 12 automated test groups covering normal transfers and error scenarios.
- Prepared UDP implementation documentation.

**Main files:**

- `src/udp/sender.c`
- `src/udp/receiver.c`
- `src/udp/common.h`
- `tests/test_udp.py`
- `docs/udp_implementation.md`

**Related work:** Issue #3; PR #14.

### 2.4 Burak Özyurt — Network Environment and Experiments

- Established two Ubuntu Server virtual machines on Hyper-V.
- Configured sender and receiver network connectivity and prepared setup and loss configuration scripts.
- Created artificial packet loss conditions using Linux tc/netem.
- Validated the test network before the common experiments.
- Used the same binary payload for both protocols.
- Conducted seven experimental conditions with three repetitions per protocol, totaling 42 runs.
- Recorded 84 raw CSV measurement files, 42 PCAPNG captures and sender qdisc statistics.
- Documented network setup and test methodology.

**Main files and directories:**

- `scripts/setup_network.sh`
- `scripts/configure_loss.sh`
- `scripts/reset_network.sh`
- `test_data/payload.bin`
- `results/tcp/`, `results/udp/`
- `captures/tcp/`, `captures/udp/`
- `docs/network_setup.md`
- `docs/test_methodology.md`

**Related work:** Issues #2 and #8; PRs #12 and #16.

### 2.5 Ahmet Öztürk — TCP Traffic and Protocol Overhead Analysis

- Analyzed 21 TCP captures using Wireshark and tshark.
- Examined three-way handshakes, sequence and acknowledgment numbers, TCP header fields and options.
- Evaluated duplicate ACKs, SACK and retransmission behavior.
- Compared normal, lossy and increasing-rate network conditions.
- Examined TCP connection termination and prepared seven annotated screenshots.
- Calculated TCP and UDP protocol overhead, separating the UDP sequence field from the transport header.
- Reported actual receiver-capture measurements separately from estimated sender costs.
- Explained overhead measurement limitations and prepared both analysis documents.

**Main files and directories:**

- `docs/tcp_analysis.md`
- `docs/overhead_analysis.md`
- `captures/tcp/screenshots/`
- `results/comparison/overhead.csv`

**Related work:** Issues #4 and #5; PRs #19 and #20.

### 2.6 Utku Çal — UDP Traffic Analysis and Experimental Findings

- Analyzed 21 UDP captures, including header fields and application sequence numbers.
- Identified missing sequence numbers and evaluated the absence of automatic retransmission.
- Compared normal, lossy and increasing-rate conditions.
- Prepared eight annotated UDP Wireshark screenshots.
- Combined 84 raw CSV measurement files into a comparison table covering 42 runs and 14 protocol/condition averages.
- Evaluated incomplete UDP transfers and variation across repetitions.
- Prepared five graphs covering transfer duration, useful data, goodput, target rate and protocol overhead.
- Used actual receiver-capture overhead measurements without mixing them with sender estimates.
- Prepared the UDP traffic analysis and experimental findings documents.

**Main files and directories:**

- `docs/udp_analysis.md`
- `docs/findings.md`
- `captures/udp/screenshots/`
- `results/comparison/summary.csv`
- `graphs/transfer_duration_comparison.png`
- `graphs/loss_vs_received_data.png`
- `graphs/loss_vs_goodput.png`
- `graphs/target_rate_vs_goodput.png`
- `graphs/protocol_overhead_comparison.png`

**Related work:** Issues #6 and #7; PRs #17 and #18.

## 3. Collaborative Work

The project combined independently assigned tasks under common technical standards. Source code, network configurations, experimental results, captures and analysis documents were integrated into the develop branch through pull requests. Dependencies, progress and technical feedback were tracked on GitHub. Measurement and analysis consistency was reviewed during integration.

## 4. GitHub Work Records

| Pull request | Team member | Work |
|---|---|---|
| #12 | Burak Özyurt | Network setup and documentation |
| #13 | Hasan Demir | TCP applications |
| #14 | Elif Yırtıcı | UDP applications and tests |
| #15 | Ahmet Yiğit | Makefile and integration |
| #16 | Burak Özyurt | Comparative network experiments |
| #17 | Utku Çal | Comparison tables, graphs and findings |
| #18 | Utku Çal | UDP traffic analysis |
| #19 | Ahmet Öztürk | TCP traffic analysis |
| #20 | Ahmet Öztürk | Protocol overhead analysis |

Individual contributions can be traced through the repository's commit history, Issues and Pull Requests.

**Repository:** https://github.com/ahmtygt61/tcp-udp-traffic-analysis
