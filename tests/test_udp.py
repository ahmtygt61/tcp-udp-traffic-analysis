#!/usr/bin/env python3
"""Compile and exercise the C applications on loopback; no root or netem needed."""
import csv
import hashlib
import io
import json
import os
from pathlib import Path
import select
import socket
import struct
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
results = []


def row(text):
    data = list(csv.DictReader(io.StringIO(text)))
    assert len(data) == 1, text
    return data[0]


def port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


with tempfile.TemporaryDirectory(prefix='udp-test-') as tmp:
    tmp = Path(tmp)
    sender, receiver = tmp / 'sender', tmp / 'receiver'
    for name, executable in [('sender', sender), ('receiver', receiver)]:
        subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Wpedantic',
                        '-Werror', '-O2', str(ROOT / 'src/udp' / f'{name}.c'),
                        '-o', str(executable)], check=True)

    def start(expected, name, idle='0.3', initial='0.5'):
        p = port()
        output = tmp / f'{name}.bin'
        env = dict(os.environ, UDP_IDLE_TIMEOUT_S=idle, UDP_FIRST_TIMEOUT_S=initial)
        proc = subprocess.Popen([str(receiver), str(p), str(output), str(expected)],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                text=True, env=env)
        if not select.select([proc.stderr], [], [], 5)[0]:
            proc.kill()
            raise AssertionError('Receiver did not become ready')
        ready = proc.stderr.readline()
        assert ready.startswith('Ready'), ready
        return p, output, proc

    def finish(proc, expected_rc):
        out, err = proc.communicate(timeout=10)
        assert proc.returncode == expected_rc, (out, err)
        return row(out), err

    def transfer(size, rate, name):
        source = tmp / 'input.bin'
        source.write_bytes(os.urandom(size))
        p, output, proc = start((size + 999) // 1000, name, idle='3', initial='10')
        sent = subprocess.run([str(sender), '127.0.0.1', str(p), str(source), str(rate)],
                              capture_output=True, text=True, timeout=40)
        assert sent.returncode == 0, sent.stderr
        sr = row(sent.stdout)
        rr, err = finish(proc, 0)
        assert source.read_bytes() == output.read_bytes()
        assert int(sr['sent_bytes']) == int(rr['received_bytes']) == size
        assert int(sr['sent_packets']) == int(rr['received_packets']) == (size + 999) // 1000
        assert rr['lost_packets'] == '0'
        assert sr['status'] == rr['status'] == 'complete'
        if size >= 100000:
            assert abs(float(sr['send_rate_mbps']) - rate) / rate < 0.15, sr
        if size <= 1000:
            assert rr['goodput_mbps'] == ''
        results.append(dict(test=name, result='PASS', sender=sr, receiver=rr,
                            sha256=hashlib.sha256(source.read_bytes()).hexdigest()))

    transfer(10_000_000, 5, 'default_10MB_5Mbps')
    transfer(100_000, 1, 'rate_1Mbps')
    transfer(100_000, 10, 'rate_10Mbps')
    transfer(2047, 5, 'partial_last_chunk')
    transfer(123, 5, 'single_packet')
    transfer(0, 5, 'empty_file')

    # Inject known sequence patterns to exercise logic independently of sender.
    p, output, proc = start(4, 'loss_reorder_duplicate')
    started = time.monotonic()
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        def send(seq, data):
            s.sendto(struct.pack('!I', seq) + data, ('127.0.0.1', p))
            time.sleep(0.02)
        send(2, b'C' * 1000)
        send(0, b'A' * 1000)
        send(2, b'X' * 1000)  # duplicate must not replace C
        send(4, b'X' * 1000)  # out of range
        send(0xffffffff, b'X' * 1000)
        send(1, b'X')        # short non-final chunk
        send(1, b'X' * 1001) # oversized
        s.sendto(b'bad', ('127.0.0.1', p))
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as other:
            other.sendto(struct.pack('!I', 1) + b'B' * 1000, ('127.0.0.1', p))
        send(3, b'D' * 17)
    rr, err = finish(proc, 2)
    assert rr['received_packets'] == '3' and rr['lost_packets'] == '1'
    assert rr['packet_loss_pct'] == '25.000000' and rr['received_bytes'] == '2017'
    assert rr['status'] == 'incomplete'
    assert 'duplicates=1 out_of_order=1 invalid=5 foreign=1' in err, err
    assert output.read_bytes() == b'A' * 1000 + bytes(1000) + b'C' * 1000 + b'D' * 17
    assert time.monotonic() - started - float(rr['duration_s']) >= 0.25
    results.append(dict(test='loss_reorder_duplicate_invalid_foreign', result='PASS', receiver=rr, diagnostics=err.strip()))

    # Tail loss cannot be repaired or assigned an exact original file length.
    p, output, proc = start(2, 'tail_loss')
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.sendto(struct.pack('!I', 0) + b'A' * 1000, ('127.0.0.1', p))
    rr, err = finish(proc, 2)
    assert rr['lost_packets'] == '1' and output.stat().st_size == 1000
    assert rr['duration_s'] == '0.000000000' and rr['goodput_mbps'] == ''
    results.append(dict(test='tail_loss', result='PASS', receiver=rr))

    p, output, proc = start(1, 'no_first_packet')
    rr, err = finish(proc, 2)
    assert rr['status'] == 'no_data' and rr['packet_loss_pct'] == '100.000000'
    assert rr['duration_s'] == '0.000000000' and rr['goodput_mbps'] == ''
    results.append(dict(test='no_first_packet', result='PASS', receiver=rr))

    # Noise does not extend the initial or idle deadlines.
    for valid_first in (False, True):
        p, output, proc = start(2, f'noise_{valid_first}')
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            packet = struct.pack('!I', 0) + b'A' * 1000 if valid_first else b'bad'
            start_time = time.monotonic()
            while proc.poll() is None and time.monotonic() - start_time < 2:
                s.sendto(packet, ('127.0.0.1', p))
                time.sleep(0.02)
        rr, err = finish(proc, 2)
        assert time.monotonic() - start_time < 1.5
        results.append(dict(test=f'bounded_noise_timeout_{valid_first}', result='PASS', receiver=rr))

    invalid_args = [
        [str(sender)],
        [str(sender), 'invalid', '5001', str(tmp/'input.bin'), '5'],
        [str(sender), '127.0.0.1', '0', str(tmp/'input.bin'), '5'],
        [str(sender), '127.0.0.1', '5001', str(tmp/'input.bin'), 'nan'],
        [str(sender), '127.0.0.1', '5001', str(tmp/'input.bin'), '0'],
        [str(sender), '127.0.0.1', '5001', str(tmp/'missing'), '5'],
        [str(receiver), '5001', str(tmp/'bad.bin'), '-1'],
        [str(receiver), '5001', str(tmp/'bad.bin'), '4294967297'],
        [str(receiver), '5001', str(tmp/'input.bin'), '1'],
    ]
    for args in invalid_args:
        result = subprocess.run(args, capture_output=True, text=True, timeout=2)
        assert result.returncode == 1, (args, result)
        assert row(result.stdout)['status'] == 'error'
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as occupied:
        occupied.bind(('0.0.0.0', 0))
        result = subprocess.run([str(receiver), str(occupied.getsockname()[1]),
                                 str(tmp/'bind.bin'), '1'], capture_output=True, text=True)
        assert result.returncode == 1 and row(result.stdout)['status'] == 'error'
    results.append(dict(test='invalid_arguments_missing_input_existing_output_bind_error', result='PASS'))

print(json.dumps(results, indent=2))
