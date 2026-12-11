#!/usr/bin/env python3
"""Capture UDP/IPv4 frames arriving at eth1 on the isolated lab server."""
import socket
import struct

IFACE = "eth1"
PORT = 9999
sock = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.htons(0x0800))
sock.bind((IFACE, 0))
print(f"Capturing UDP IPv4 on {IFACE}, destination port {PORT}; Ctrl+C to stop", flush=True)
try:
    while True:
        frame, _ = sock.recvfrom(65535)
        if len(frame) < 34 or frame[12:14] != b"\x08\x00":
            continue
        ip = frame[14:]
        ihl = (ip[0] & 0x0F) * 4
        if len(ip) < ihl + 8 or ip[9] != 17:
            continue
        src, dst = socket.inet_ntoa(ip[12:16]), socket.inet_ntoa(ip[16:20])
        sport, dport, length, _ = struct.unpack("!HHHH", ip[ihl:ihl + 8])
        if dport == PORT:
            payload = ip[ihl + 8:ihl + length]
            print(f"UDP src={src}:{sport} dst={dst}:{dport} bytes={len(payload)} payload={payload!r}", flush=True)
except KeyboardInterrupt:
    print("Capture stopped", flush=True)
finally:
    sock.close()
