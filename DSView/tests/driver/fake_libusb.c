/*
 * A stand-in for libusb: see fake_libusb.h.
 */

#include "fake_libusb.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "command.h"

int fake_opens, fake_closes, fake_claims, fake_releases;
int fake_submits, fake_cancels, fake_live_transfers;
int fake_ctl_count;
long fake_bulk_out_bytes;
int fake_cpu_reset_set, fake_cpu_reset_released;
uint8_t fake_hw_status;
uint8_t fake_hdl_version;
int fake_hw_status_reads;
fake_hw_status_fn fake_hw_status_seq;
fake_reg_read_fn fake_reg_read;
fake_ctl_fail_fn fake_ctl_fail;

enum { PENDING, DONE, CANCELLED };

struct entry {
    struct libusb_transfer *transfer;
    int state;
    int length;
    enum libusb_transfer_status status;
};

#define MAX_PENDING 256
static struct entry pending[MAX_PENDING];
static int num_pending;
static int fail_submit_at;
static int events_locked;
static int last_read_dest = -1;
static uint16_t last_read_offset;

void fake_reset(void)
{
    assert(num_pending == 0);
    fake_opens = fake_closes = fake_claims = fake_releases = 0;
    fake_submits = fake_cancels = 0;
    fake_ctl_count = 0;
    fake_bulk_out_bytes = 0;
    fake_cpu_reset_set = fake_cpu_reset_released = 0;
    fake_hw_status = 0xff;
    fake_hdl_version = 0;
    fake_hw_status_reads = 0;
    fake_hw_status_seq = NULL;
    fake_reg_read = NULL;
    fake_ctl_fail = NULL;
    fail_submit_at = 0;
    last_read_dest = -1;
    last_read_offset = 0;
}

void fake_fail_submit_at(int n)
{
    fail_submit_at = n;
}

int fake_pending_count(void)
{
    return num_pending;
}

struct libusb_transfer *fake_pending(int i)
{
    assert(i >= 0 && i < num_pending);
    return pending[i].transfer;
}

struct libusb_transfer *fake_oldest_waiting(void)
{
    for (int i = 0; i < num_pending; i++)
        if (pending[i].state == PENDING)
            return pending[i].transfer;
    return NULL;
}

static int find(struct libusb_transfer *transfer)
{
    for (int i = 0; i < num_pending; i++)
        if (pending[i].transfer == transfer)
            return i;
    return -1;
}

void fake_complete(struct libusb_transfer *transfer, int length,
                   enum libusb_transfer_status status)
{
    int i = find(transfer);
    assert(i >= 0 && pending[i].state == PENDING);
    assert(length <= transfer->length);
    pending[i].state = DONE;
    pending[i].length = length;
    pending[i].status = status;
}

int fake_handle_events(void)
{
    struct entry ready[MAX_PENDING];
    int n = 0, i, j;

    /* Callbacks never run while a thread holds the event lock. */
    assert(events_locked == 0);

    /* Take the finished ones out first: a callback may resubmit. */
    for (i = 0, j = 0; i < num_pending; i++) {
        if (pending[i].state == PENDING)
            pending[j++] = pending[i];
        else
            ready[n++] = pending[i];
    }
    num_pending = j;

    for (i = 0; i < n; i++) {
        struct libusb_transfer *t = ready[i].transfer;
        if (ready[i].state == CANCELLED) {
            t->status = LIBUSB_TRANSFER_CANCELLED;
            t->actual_length = 0;
        } else {
            t->status = ready[i].status;
            t->actual_length = ready[i].length;
        }
        t->callback(t);
    }
    return n;
}

/* ---- transfers ---------------------------------------------------------- */

struct libusb_transfer *libusb_alloc_transfer(int iso_packets)
{
    (void)iso_packets;
    fake_live_transfers++;
    return calloc(1, sizeof(struct libusb_transfer));
}

void libusb_free_transfer(struct libusb_transfer *transfer)
{
    if (transfer == NULL)
        return;
    assert(find(transfer) < 0);
    fake_live_transfers--;
    free(transfer);
}

int libusb_submit_transfer(struct libusb_transfer *transfer)
{
    fake_submits++;
    if (fail_submit_at != 0 && fake_submits == fail_submit_at)
        return LIBUSB_ERROR_IO;
    assert(find(transfer) < 0);
    assert(num_pending < MAX_PENDING);
    pending[num_pending].transfer = transfer;
    pending[num_pending].state = PENDING;
    num_pending++;
    return LIBUSB_SUCCESS;
}

int libusb_cancel_transfer(struct libusb_transfer *transfer)
{
    int i = find(transfer);
    if (i < 0 || pending[i].state != PENDING)
        return LIBUSB_ERROR_NOT_FOUND;
    pending[i].state = CANCELLED;
    fake_cancels++;
    return LIBUSB_SUCCESS;
}

int libusb_handle_events_timeout_completed(libusb_context *ctx, struct timeval *tv, int *completed)
{
    (void)ctx; (void)tv; (void)completed;
    fake_handle_events();
    return 0;
}

int libusb_handle_events_timeout(libusb_context *ctx, struct timeval *tv)
{
    return libusb_handle_events_timeout_completed(ctx, tv, NULL);
}

void libusb_lock_events(libusb_context *ctx)
{
    (void)ctx;
    assert(events_locked == 0); /* Not recursive in libusb either. */
    events_locked++;
}

void libusb_unlock_events(libusb_context *ctx)
{
    (void)ctx;
    assert(events_locked == 1);
    events_locked--;
}

void libusb_interrupt_event_handler(libusb_context *ctx)
{
    (void)ctx;
}

const struct libusb_pollfd **libusb_get_pollfds(libusb_context *ctx)
{
    (void)ctx;
    return NULL;
}

/* ---- synchronous transfers ---------------------------------------------- */

int libusb_control_transfer(libusb_device_handle *dev_handle, uint8_t request_type,
                            uint8_t bRequest, uint16_t wValue, uint16_t wIndex,
                            unsigned char *data, uint16_t wLength, unsigned int timeout)
{
    int in = (request_type & LIBUSB_ENDPOINT_IN) != 0;
    int dest = (in && bRequest == CMD_CTL_RD) ? last_read_dest : -1;

    (void)dev_handle; (void)wIndex; (void)timeout;
    fake_ctl_count++;

    if (fake_ctl_fail != NULL && fake_ctl_fail(request_type, bRequest, wValue, dest))
        return LIBUSB_ERROR_IO;

    if (!in && bRequest == CMD_CTL_RD_PRE) {
        last_read_dest = ((const struct ctl_header *)data)->dest;
        last_read_offset = ((const struct ctl_header *)data)->offset;
        return wLength;
    }
    if (in && bRequest == CMD_CTL_RD) {
        memset(data, 0, wLength);
        switch (last_read_dest) {
        case DSL_CTL_FW_VERSION:
            data[0] = 2; /* DSL_REQUIRED_VERSION_MAJOR */
            break;
        case DSL_CTL_HW_STATUS:
            fake_hw_status_reads++;
            data[0] = fake_hw_status_seq != NULL ?
                      fake_hw_status_seq(fake_hw_status_reads) : fake_hw_status;
            break;
        case DSL_CTL_I2C_STATUS:
            if (wLength == 1 && fake_reg_read != NULL &&
                fake_reg_read(last_read_offset, &data[0]))
                break;
            data[wLength - 1] = fake_hdl_version; /* HDL_VERSION_ADDR */
            break;
        default:
            break;
        }
        return wLength;
    }
    /* EZ-USB: the CPU reset register. */
    if (bRequest == 0xa0 && wValue == 0xe600 && wLength == 1) {
        if (data[0])
            fake_cpu_reset_set++;
        else
            fake_cpu_reset_released++;
    }
    return wLength;
}

int libusb_bulk_transfer(libusb_device_handle *dev_handle, unsigned char endpoint,
                         unsigned char *data, int length, int *transferred, unsigned int timeout)
{
    (void)dev_handle; (void)endpoint; (void)data; (void)timeout;
    fake_bulk_out_bytes += length;
    *transferred = length;
    return 0;
}

/* ---- devices -------------------------------------------------------------- */

static int next_handle = 0x3000;

int libusb_open(libusb_device *dev, libusb_device_handle **dev_handle)
{
    (void)dev;
    fake_opens++;
    *dev_handle = (libusb_device_handle *)(intptr_t)(next_handle += 0x10);
    return 0;
}

void libusb_close(libusb_device_handle *dev_handle)
{
    assert(dev_handle != NULL);
    fake_closes++;
}

int libusb_claim_interface(libusb_device_handle *dev_handle, int interface_number)
{
    (void)dev_handle; (void)interface_number;
    fake_claims++;
    return 0;
}

int libusb_release_interface(libusb_device_handle *dev_handle, int interface_number)
{
    (void)dev_handle; (void)interface_number;
    fake_releases++;
    return 0;
}

int libusb_kernel_driver_active(libusb_device_handle *dev_handle, int interface_number)
{
    (void)dev_handle; (void)interface_number;
    return 0;
}

int libusb_detach_kernel_driver(libusb_device_handle *dev_handle, int interface_number)
{
    (void)dev_handle; (void)interface_number;
    return 0;
}

int libusb_set_configuration(libusb_device_handle *dev_handle, int configuration)
{
    (void)dev_handle; (void)configuration;
    return 0;
}

uint8_t libusb_get_bus_number(libusb_device *dev) { (void)dev; return 1; }
uint8_t libusb_get_device_address(libusb_device *dev) { (void)dev; return 2; }

const char *libusb_error_name(int errcode)
{
    static char buf[32];
    snprintf(buf, sizeof(buf), "LIBUSB_ERROR(%d)", errcode);
    return buf;
}

/* Used by code the tests do not reach. */
int libusb_get_device_descriptor(libusb_device *dev, struct libusb_device_descriptor *desc)
{ (void)dev; (void)desc; return LIBUSB_ERROR_NOT_SUPPORTED; }
int libusb_get_string_descriptor_ascii(libusb_device_handle *h, uint8_t i, unsigned char *d, int l)
{ (void)h; (void)i; (void)d; (void)l; return LIBUSB_ERROR_NOT_SUPPORTED; }
