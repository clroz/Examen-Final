#!/usr/bin/env bash
# Ejecutar como root en el host PNETLab con los nodos docker4 y docker6 encendidos.
set -euo pipefail
LABTOOLS="${1:-$PWD/tools}"
gcc -O2 -Wall -Wextra "$LABTOOLS/send_udp_test.c" -o /tmp/send_udp_test
docker cp "$LABTOOLS/capture_udp.py" docker4:/tmp/capture_udp.py
docker cp /tmp/send_udp_test docker6:/tmp/send_udp_test
docker exec docker6 chmod 0755 /tmp/send_udp_test
echo 'Capturador en docker4:/tmp/capture_udp.py; emisor en Kali docker6:/tmp/send_udp_test'
