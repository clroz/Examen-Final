# Examen Final — ataque de suplantación y mitigación

**Video demostrativo:** [Examen Final — ataque de suplantación y mitigación](https://youtu.be/jT6BWOttwXs)

**Estudiante:** Starlin Campusano  
**Matrícula:** 20221745  
**Entorno:** laboratorio aislado de PNETLab; solo se usaron los seis nodos ya presentes.

## Propósito

Comprobar en una red de laboratorio el riesgo de aceptar paquetes IP con una dirección de origen falsificada. Primero se verifica conectividad legítima y se capturan tres datagramas UDP falsificados en el servidor. Después se habilita uRPF estricto y una ACL antispoofing en la interfaz que recibe tráfico del atacante. La prueba final confirma los descartes y que el tráfico legítimo desde Kali continúa llegando al servidor.

## Topología

La conexión física/lógica sigue el laboratorio existente en PNETLab. R1 y R2 comparten la VLAN de tránsito a través del switch; la LAN del servidor y PC cuelga de R2, y el atacante Kali de R1.

El nodo atacante existente utiliza la imagen oficial mínima [Kali Linux Docker `kalilinux/kali-rolling`](https://www.kali.org/docs/containers/official-kalilinux-docker-images/). Se conservó el nodo y su enlace al switch.

```mermaid
flowchart LR
    A["Kali — Starlin Campusano<br/>192.168.46.10"] ---|VLAN 46 · Gi0/2| SW["Switch IOSvL2<br/>STARLIN-20221745-SW"]
    SW ---|Trunk VLAN 46,47 · Gi0/3 ↔ Fa0/0| R1["Router 1<br/>STARLIN-20221745-R1"]
    SW ---|Trunk VLAN 45,47 · Gi1/0 ↔ Fa0/0| R2["Router 2<br/>STARLIN-20221745-R2"]
    SW ---|VLAN 45 · Gi0/0| S["Servidor Ubuntu<br/>192.168.45.10"]
    SW ---|VLAN 45 · Gi0/1| U["PC Usuario<br/>192.168.45.20"]
    R1 ---|VLAN 47 · 192.168.47.1/29 ↔ 192.168.47.2/29| R2
```

![Topología del laboratorio existente en PNETLab](images/topologia_pnet.png)

## Direccionamiento

La matrícula termina en **45**. Se asignaron las redes 192.168.45.0/24 y 192.168.46.0/24 a los segmentos finales, más 192.168.47.0/29 para el tránsito entre routers.

| Equipo/interfaz | Segmento | Dirección | Puerta de enlace / función |
|---|---|---:|---|
| R1 Fa0/0.46 | VLAN 46 | 192.168.46.1/24 | Gateway Kali; entrada protegida |
| Kali eth1 | VLAN 46 | 192.168.46.10/24 | 192.168.46.1 |
| R1 Fa0/0.47 | VLAN 47 | 192.168.47.1/29 | Tránsito a R2 |
| R2 Fa0/0.47 | VLAN 47 | 192.168.47.2/29 | Tránsito a R1 |
| Switch Vlan47 | VLAN 47 | 192.168.47.3/29 | Administración; gateway 192.168.47.1 |
| R2 Fa0/0.45 | VLAN 45 | 192.168.45.1/24 | Gateway servidor y PC |
| Servidor eth1 | VLAN 45 | 192.168.45.10/24 | 192.168.45.1 |
| PC Usuario eth1 | VLAN 45 | 192.168.45.20/24 | 192.168.45.1 |

Los routers usan rutas estáticas recíprocas: R1 enruta 192.168.45.0/24 vía 192.168.47.2 y R2 enruta 192.168.46.0/24 vía 192.168.47.1. La asignación temporal de IP de los tres contenedores se realiza con `tools/pnet_setup_endpoints.sh` en el host PNETLab.

## Implementación y comprobaciones

### Conectividad base

Se comprobó, antes del ataque, que el servidor alcanza su gateway y la PC; Kali alcanza su gateway y el servidor cruzando ambos routers. Las pruebas ICMP de dos paquetes dieron 0 % de pérdida.

### Ataque de prueba

Desde el nodo **Kali** se enviaron únicamente tres paquetes UDP al servidor `192.168.45.10:9999`, usando como origen falso `192.168.45.77`. Antes de la mitigación, el capturador del servidor recibió los tres y mostró la dirección falsificada como origen. Esto demuestra que sin validación de origen un equipo puede suplantar otra red y facilitar evasión de filtros basados en IP, atribución incorrecta y ataques de reflexión.

El capturador utiliza sockets de paquetes en `eth1` y el emisor está limitado a un máximo de cinco datagramas por ejecución. Ambos scripts están en `tools/`.

![Antes de la mitigación: Kali envía tres datagramas con origen falsificado](images/antes_kali_sender.png)

![Antes de la mitigación: el servidor observa 192.168.45.77 como origen](images/evidencia_servidor.png)

### Mitigación

En R1, sobre `FastEthernet0/0.46`, se configuraron:

- **uRPF estricto** (`ip verify unicast source reachable-via rx`): compara la ruta de retorno a la IP origen con la interfaz por la que llegó el paquete; descarta el paquete cuando no coincide.
- **ACL de entrada `ANTI-SPOOF-KALI-IN`**: bloquea como origen las redes corporativas 192.168.45.0/24 y de tránsito 192.168.47.0/29, permite 192.168.46.0/24 y descarta otros orígenes.

La ACL restringe las fuentes válidas que pueden ingresar desde el segmento Kali; uRPF verifica el camino inverso según la tabla de rutas. Se aplican conjuntamente para reforzar la validación de origen en el borde del segmento atacante.

### Resultado posterior

Con uRPF activo y la ACL separada para comprobar el control, un paquete falsificado elevó el contador de la interfaz a **1 descarte** (`show ip interface FastEthernet0/0.46`). Al cierre, `show ip traffic` mostró **3 descartes uRPF acumulados** en el router. Con ambas protecciones activas, la ACL registró **3 coincidencias** en la regla que niega 192.168.45.0/24 al repetir el envío falsificado; el log de IOS confirmó que descartó esos tres datagramas. El servidor no los recibió.

El tráfico legítimo desde Kali continuó funcionando: dos pings al servidor respondieron y un datagrama UDP con origen real 192.168.46.10 fue recibido por el capturador. La regla de permiso de la ACL contabilizó los paquetes legítimos.

![Después de la mitigación: se repite el envío falsificado y un envío legítimo desde Kali](images/despues_kali.png)

![R1 muestra uRPF, el registro de los descartes y los contadores de la ACL](images/router_final.png)

![Después de la mitigación: el servidor registra el origen legítimo 192.168.46.10](images/despues_servidor.png)

## Configuraciones de red

- [R1 — configuración en ejecución](configs/Router1.cfg)
- [R2 — configuración en ejecución](configs/Router2.cfg)
- [Switch — configuración en ejecución](configs/Switch.cfg)

## Scripts

- [Captura UDP en el servidor](tools/capture_udp.py)
- [Emisor UDP de bajo volumen para Kali](tools/send_udp_test.c)
- [Asignación de direcciones a los nodos Docker existentes en PNETLab](tools/pnet_setup_endpoints.sh)
- [Despliegue de scripts al servidor y del emisor a Kali](tools/pnet_deploy_tools.sh)

## Reproducción en PNETLab

1. Inicia los seis nodos ya existentes. En el host PNETLab ejecuta `tools/pnet_setup_endpoints.sh` y luego `tools/pnet_deploy_tools.sh`.
2. En la consola del servidor ejecuta `python3 -u /tmp/capture_udp.py`.
3. Antes de mitigar, en la consola Kali ejecuta `/tmp/send_udp_test 192.168.45.77 192.168.45.10 3`; el servidor debe mostrar los tres datagramas.
4. En R1 aplica las líneas de ACL y uRPF que aparecen en `configs/Router1.cfg` a `FastEthernet0/0.46`.
5. Repite el comando de tres paquetes. En R1 consulta `show ip interface FastEthernet0/0.46` y `show access-lists ANTI-SPOOF-KALI-IN`; el servidor no debe registrar el origen falsificado.
6. Desde Kali envía un datagrama legítimo con `printf 'prueba-legitima\n' > /dev/udp/192.168.45.10/9999` y ejecuta `ping -c 2 192.168.45.10`. El servidor debe recibir el UDP y contestar los pings.

> Las direcciones asignadas a las interfaces de los contenedores son temporales y deben volver a configurarse si se detienen/recrean. Los equipos Cisco conservan su configuración en NVRAM.

## Video y entrega

El video se publicará en YouTube después de grabar la demostración en vivo con fecha/hora, rostro y voz del estudiante, dentro del límite de 10 minutos. El enlace se colocará al inicio de este README y en el archivo `StarlinCampusano_20221745_EF.txt` una vez que el autor comparta el enlace final.
