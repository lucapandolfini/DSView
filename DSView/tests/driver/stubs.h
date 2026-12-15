#ifndef DRIVER_TEST_STUBS_H
#define DRIVER_TEST_STUBS_H

#include <stdint.h>

/* Packets the driver sent to DSView. */
struct packet_counts {
    int logic;
    uint64_t logic_bytes;
    int trigger;
    int end;
    int other;
};

extern struct packet_counts packets;
extern int last_error;

#endif
