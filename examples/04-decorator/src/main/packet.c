#include "private/packet.h"
#include "chgen_macros.h"

#define /* @pub */ NET_API __attribute__((visibility("default")))
#define /* @pub */ NET_PURE __attribute__((pure))
#define /* @pub */ NET_PACKED __attribute__((packed))

PUB struct NET_PACKED packet {
    char type;
    int size;
    union packet_body {
        int number;
        char text[4];
    } body;
};

PUB NET_API struct packet *packet_next(struct packet *p) {
    return p + 1;
}

PUB NET_API NET_PURE int packet_size(const struct packet *p) {
    return p->size;
}

PUB [[nodiscard]] int packet_check(const struct packet *p) {
    return p->size >= 0;
}
