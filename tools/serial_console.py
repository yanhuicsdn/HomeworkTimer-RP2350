import argparse
import fcntl
import glob
import os
import select
import struct
import sys
import termios
import time
import tty


def main():
    parser = argparse.ArgumentParser(description="HomeworkTimer USB serial console")
    parser.add_argument("--port")
    parser.add_argument("--seconds", type=float, default=12)
    parser.add_argument("--command", action="append", default=[])
    arguments = parser.parse_args()
    ports = glob.glob("/dev/cu.usbmodem*")
    if arguments.port is None and len(ports) != 1:
        parser.error(f"Choose --port; found {ports}")
    port = arguments.port or ports[0]
    descriptor = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        tty.setraw(descriptor, termios.TCSANOW)
        attributes = termios.tcgetattr(descriptor)
        attributes[4] = termios.B115200
        attributes[5] = termios.B115200
        attributes[2] |= termios.CLOCAL | termios.CREAD
        termios.tcsetattr(descriptor, termios.TCSANOW, attributes)
        fcntl.ioctl(descriptor, termios.TIOCMBIS, struct.pack("I", termios.TIOCM_DTR))
        time.sleep(0.2)
        payload = "".join(command + "\n" for command in arguments.command).encode()
        while payload:
            select.select([], [descriptor], [], 1)
            try:
                sent = os.write(descriptor, payload)
            except BlockingIOError:
                continue
            payload = payload[sent:]
        deadline = time.monotonic() + arguments.seconds
        while time.monotonic() < deadline:
            readable, _, _ = select.select([descriptor], [], [], min(0.2, max(0, deadline - time.monotonic())))
            if readable:
                data = os.read(descriptor, 8192)
                if not data:
                    break
                sys.stdout.buffer.write(data)
                sys.stdout.buffer.flush()
    finally:
        os.close(descriptor)


if __name__ == "__main__":
    main()
