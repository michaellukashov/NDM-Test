#!/usr/bin/env python3
"""Exercise the real modem_server binary through a pseudo-terminal."""

import os
import pty
import select
import signal
import subprocess
import time


def read_until(master, expected, timeout=2.0):
    data = bytearray()
    deadline = time.monotonic() + timeout
    while expected not in data:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise AssertionError(f"timed out waiting for {expected!r}; received {bytes(data)!r}")
        ready, _, _ = select.select([master], [], [], remaining)
        if not ready:
            continue
        chunk = os.read(master, 4096)
        if not chunk:
            break
        data.extend(chunk)
    return bytes(data)


def send_and_expect(master, command, expected):
    os.write(master, command)
    received = read_until(master, expected)
    if expected not in received:
        raise AssertionError(f"expected {expected!r}; received {received!r}")
    return received


def main():
    server = os.environ["MODEM_SERVER"]
    config = os.environ["MODEM_CONFIG"]
    master, slave = pty.openpty()
    process = subprocess.Popen(
        [server, "--device", os.ttyname(slave), "--config", config],
        stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE,
    )
    try:
        time.sleep(0.05)
        if process.poll() is not None:
            error = process.stderr.read().decode(errors="replace")
            raise AssertionError(f"server exited early with {process.returncode}: {error}")

        first = send_and_expect(master, b"AT\r", b"AT\r\nOK\r\n")
        if first != b"AT\r\nOK\r\n":
            raise AssertionError(f"unexpected AT response: {first!r}")

        echo_disable = send_and_expect(master, b"ATE0\r", b"ATE0\r\nOK\r\n")
        if echo_disable != b"ATE0\r\nOK\r\n":
            raise AssertionError(f"unexpected ATE0 response: {echo_disable!r}")

        no_echo = send_and_expect(master, b"AT\r", b"OK\r\n")
        if no_echo != b"OK\r\n":
            raise AssertionError(f"unexpected no-echo response: {no_echo!r}")

        unknown = send_and_expect(master, b"AT+UNKNOWN\r", b"ERROR\r\n")
        if unknown != b"ERROR\r\n":
            raise AssertionError(f"unexpected unknown response: {unknown!r}")
    finally:
        if process.poll() is None:
            process.send_signal(signal.SIGTERM)
            try:
                process.wait(timeout=2)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        os.close(master)
        os.close(slave)

    if process.returncode != 0:
        error = process.stderr.read().decode(errors="replace")
        raise AssertionError(f"server exited with {process.returncode}: {error}")


if __name__ == "__main__":
    main()
