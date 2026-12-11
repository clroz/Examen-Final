#include <arpa/inet.h>
#include <errno.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define PAYLOAD_SIZE 48
static uint16_t ip_checksum(const void *data, size_t len) {
    const uint16_t *p = data;
    uint32_t sum = 0;
    while (len > 1) { sum += *p++; len -= 2; }
    if (len) sum += *(const uint8_t *)p;
    while (sum >> 16) sum = (sum & 0xffff) + (sum >> 16);
    return (uint16_t)~sum;
}
int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "Usage: %s <source-ip> <destination-ip> <count 1-5>\n", argv[0]);
        return 2;
    }
    int count = atoi(argv[3]);
    if (count < 1 || count > 5) { fprintf(stderr, "count must be 1..5\n"); return 2; }
    struct in_addr src, dst;
    if (inet_pton(AF_INET, argv[1], &src) != 1 || inet_pton(AF_INET, argv[2], &dst) != 1) {
        fprintf(stderr, "invalid IPv4 address\n"); return 2;
    }
    int fd = socket(AF_INET, SOCK_RAW, IPPROTO_RAW);
    if (fd < 0) { perror("socket"); return 1; }
    int one = 1;
    if (setsockopt(fd, IPPROTO_IP, IP_HDRINCL, &one, sizeof(one)) < 0) { perror("IP_HDRINCL"); return 1; }
    unsigned char packet[sizeof(struct iphdr) + sizeof(struct udphdr) + PAYLOAD_SIZE];
    struct iphdr *ip = (struct iphdr *)packet;
    struct udphdr *udp = (struct udphdr *)(packet + sizeof(*ip));
    char *payload = (char *)(packet + sizeof(*ip) + sizeof(*udp));
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_addr = dst };
    for (int n = 1; n <= count; ++n) {
        snprintf(payload, PAYLOAD_SIZE, "Starlin-20221745-lab-sequence-%d", n);
        size_t plen = strlen(payload);
        memset(ip, 0, sizeof(*ip));
        ip->version = 4; ip->ihl = 5;
        ip->tot_len = htons(sizeof(*ip) + sizeof(*udp) + plen);
        ip->id = htons((uint16_t)n); ip->ttl = 64; ip->protocol = IPPROTO_UDP;
        ip->saddr = src.s_addr; ip->daddr = dst.s_addr;
        ip->check = ip_checksum(ip, sizeof(*ip));
        udp->source = htons(41000 + n); udp->dest = htons(9999);
        udp->len = htons(sizeof(*udp) + plen); udp->check = 0;
        if (sendto(fd, packet, sizeof(*ip) + sizeof(*udp) + plen, 0, (struct sockaddr *)&to, sizeof(to)) < 0) {
            perror("sendto"); close(fd); return 1;
        }
        printf("sent %d/%d: %s -> %s:9999 (UDP test)\n", n, count, argv[1], argv[2]);
        fflush(stdout); usleep(250000);
    }
    close(fd);
    return 0;
}
