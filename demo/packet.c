#include <stdio.h>
#include <stdlib.h>

/* Sample C module for sigmap demo */
struct Packet {
    int id;
    int len;
};

int parse_packet(const char *buf, int len) {
    if (!buf || len <= 0) {
        return -1;
    }
    int sum = 0;
    for (int i = 0; i < len; i++) {
        if (buf[i] == '\n' || buf[i] == '\r') {
            break;
        }
        sum += (unsigned char)buf[i];
    }
    // TODO: validate CRC32 checksum before accepting packet
    return sum;
}

int main(void) {
    const char *sample = "hello sigmap\n";
    printf("checksum=%d\n", parse_packet(sample, 13));
    return 0;
}
