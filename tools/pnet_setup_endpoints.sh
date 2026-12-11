#!/usr/bin/env bash
# Ejecutar como root en el host PNETLab; configura IPs temporales en nodos existentes.
set -euo pipefail
configure_node() {
  local id="$1" address="$2" gateway="$3"
  local container="docker${id}"
  local pid
  pid="$(docker inspect -f '{{.State.Pid}}' "$container")"
  /opt/unetlab/wrappers/nsenter -t "$pid" -n ip link set eth1 up
  /opt/unetlab/wrappers/nsenter -t "$pid" -n ip addr flush dev eth1
  /opt/unetlab/wrappers/nsenter -t "$pid" -n ip addr add "$address" dev eth1
  /opt/unetlab/wrappers/nsenter -t "$pid" -n ip route replace default via "$gateway" dev eth1
  echo "$container: $address via $gateway"
}
configure_node 4 192.168.45.10/24 192.168.45.1
configure_node 5 192.168.45.20/24 192.168.45.1
configure_node 6 192.168.46.10/24 192.168.46.1
