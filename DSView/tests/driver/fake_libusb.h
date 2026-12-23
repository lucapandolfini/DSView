/*
 * A stand-in for libusb, enough for the DSLogic/DSCope driver code
 * (libsigrok4DSL/hardware/DSL) and the EZ-USB firmware upload: transfers are
 * held until the test completes them, control transfers answer like the
 * DreamSourceLab firmware, and everything the driver opens, claims and
 * allocates is counted.
 */

#ifndef FAKE_LIBUSB_H
#define FAKE_LIBUSB_H

#include <libusb.h>
#include <stdint.h>

#define FAKE_DEVICE ((libusb_device *)0x1000)
#define FAKE_CONTEXT ((libusb_context *)0x2000)

/* Counters, reset by fake_reset(). */
extern int fake_opens, fake_closes, fake_claims, fake_releases;
extern int fake_submits, fake_cancels, fake_live_transfers;
extern int fake_ctl_count;
extern long fake_bulk_out_bytes;
/* EZ-USB CPU reset requests: set (1) and released (0). */
extern int fake_cpu_reset_set, fake_cpu_reset_released;

/* Value of DSL_CTL_HW_STATUS reads, and of the FPGA version register. */
extern uint8_t fake_hw_status;
extern uint8_t fake_hdl_version;

/* DSL_CTL_HW_STATUS reads since fake_reset(). If fake_hw_status_seq is set,
 * it gives the value of the nth read (1 = the first) instead of
 * fake_hw_status, for a status that changes while the driver waits. */
extern int fake_hw_status_reads;
typedef uint8_t (*fake_hw_status_fn)(int nth);
extern fake_hw_status_fn fake_hw_status_seq;

/*
 * Answers a read of one FPGA register (dsl_rd_reg(): DSL_CTL_I2C_STATUS at
 * offset addr). Return 1 with *value set to answer it; 0 leaves the default
 * answer. Not called for other reads.
 */
typedef int (*fake_reg_read_fn)(uint16_t addr, uint8_t *value);
extern fake_reg_read_fn fake_reg_read;

/*
 * Called before a control transfer is answered. Return 1 to fail it with
 * LIBUSB_ERROR_IO. dest is the DSL command destination of a read (the one
 * named by the preceding CMD_CTL_RD_PRE), or -1.
 */
typedef int (*fake_ctl_fail_fn)(uint8_t request_type, uint8_t request,
                                uint16_t value, int dest);
extern fake_ctl_fail_fn fake_ctl_fail;

void fake_reset(void);

/* The submit with this number (1 = the first after fake_reset()) fails. */
void fake_fail_submit_at(int n);

/* Pending transfers, oldest first, including completed and cancelled ones
 * whose callbacks have not run yet. */
int fake_pending_count(void);
struct libusb_transfer *fake_pending(int i);
/* The oldest transfer still waiting for data, or NULL. */
struct libusb_transfer *fake_oldest_waiting(void);

/* Make a pending transfer complete with length bytes; it comes back from
 * the next event handling. */
void fake_complete(struct libusb_transfer *transfer, int length,
                   enum libusb_transfer_status status);

/* Run the callbacks of completed and cancelled transfers, as
 * libusb_handle_events_*() would. Returns how many ran. */
int fake_handle_events(void);

#endif
