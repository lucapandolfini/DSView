/*
 * Tests of the DSLogic/DSCope driver code (libsigrok4DSL/hardware/DSL) and of
 * the EZ-USB firmware upload, against a fake libusb (fake_libusb.c): how
 * captures start, end, stop and fail, without a device.
 *
 * DRIVER_TEST_LOG=1 prints the driver's log.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "hardware/DSL/dsl.h"
#include "fake_libusb.h"
#include "stubs.h"

static int failures;

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        failures++; \
    } \
} while (0)

#define CHECK_EQ(a, b) do { \
    long long va_ = (long long)(a), vb_ = (long long)(b); \
    if (va_ != vb_) { \
        fprintf(stderr, "FAIL %s:%d: %s == %s (%lld != %lld)\n", \
                __FILE__, __LINE__, #a, #b, va_, vb_); \
        failures++; \
    } \
} while (0)

/* ---- a device --------------------------------------------------------- */

static struct sr_context sr_ctx = { .libusb_ctx = FAKE_CONTEXT };
static struct drv_context drvc = { .sr_ctx = &sr_ctx };
static struct sr_dev_driver driver = { .name = "test", .priv = &drvc };

/* USB 3 models have an entry for each port speed. */
static const struct DSL_profile *profile_named(const char *model, enum libusb_speed speed)
{
    for (int i = 0; supported_DSLogic[i].vid; i++)
        if (strcmp(supported_DSLogic[i].model, model) == 0 &&
            supported_DSLogic[i].usb_speed == speed)
            return &supported_DSLogic[i];
    fprintf(stderr, "no profile %s\n", model);
    exit(2);
}

static struct sr_dev_inst *new_device(const struct DSL_profile *prof, int mode, int channels)
{
    struct sr_dev_inst *sdi = g_new0(struct sr_dev_inst, 1);
    struct DSL_context *devc = g_new0(struct DSL_context, 1);
    struct sr_usb_dev_inst *usb = g_new0(struct sr_usb_dev_inst, 1);

    devc->profile = prof;
    devc->cb_data = sdi;
    usb->usb_dev = FAKE_DEVICE;
    usb->devhdl = (libusb_device_handle *)0x4000;
    sdi->priv = devc;
    sdi->conn = usb;
    sdi->driver = &driver;
    sdi->mode = mode;
    sdi->status = SR_ST_ACTIVE;
    for (int i = 0; i < channels; i++)
        sdi->channels = g_slist_append(sdi->channels,
                                       sr_channel_new(i, SR_CHANNEL_LOGIC, TRUE, "ch"));
    return sdi;
}

static void free_channel(gpointer data)
{
    struct sr_channel *ch = data;
    g_free(ch->name);
    g_free(ch);
}

/* Frees what new_device() made, so that a leak report shows the driver's. */
static void free_device(struct sr_dev_inst *sdi)
{
    g_slist_free_full(sdi->channels, free_channel);
    g_free(sdi->conn);
    g_free(sdi->priv);
    g_free(sdi);
}

/* What dev_acquisition_start() does around dsl_start_transfers(). */
static int start_capture(struct sr_dev_inst *sdi, uint64_t limit, gboolean stream,
                         uint64_t samplerate, gboolean loop)
{
    struct DSL_context *devc = sdi->priv;
    int ret;

    devc->limit_samples = limit;
    devc->stream = stream;
    devc->is_loop = loop;
    devc->cur_samplerate = samplerate;
    devc->num_samples = 0;
    devc->num_bytes = 0;
    devc->status = DSL_INIT;
    devc->num_transfers = 0;
    devc->submitted_transfers = 0;
    devc->actual_samples = (limit + SAMPLES_ALIGN) & ~SAMPLES_ALIGN;
    devc->actual_bytes = devc->actual_samples / DSLOGIC_ATOMIC_SAMPLES *
                         dsl_en_ch_num(sdi) * DSLOGIC_ATOMIC_SIZE;
    devc->abort = FALSE;
    dsl_reset_capture_state(devc);
    memset(&packets, 0, sizeof(packets));

    ret = dsl_start_transfers(sdi);
    if (ret == SR_OK)
        devc->status = DSL_START;
    return ret;
}

/* The trigger header, which comes first. */
static void complete_header(struct sr_dev_inst *sdi)
{
    struct DSL_context *devc = sdi->priv;
    struct libusb_transfer *t = devc->transfers[0];
    struct ds_trigger_pos *pos = (struct ds_trigger_pos *)t->buffer;

    memset(pos, 0, t->length);
    pos->check_id = TRIG_CHECKID;
    fake_complete(t, t->length, LIBUSB_TRANSFER_COMPLETED);
    fake_handle_events();
}

/* The oldest pending data transfer comes back full; the callbacks of
 * transfers cancelled meanwhile run too. */
static void complete_next_data(void)
{
    struct libusb_transfer *t = fake_oldest_waiting();
    if (t != NULL) {
        memset(t->buffer, 0x5a, t->length);
        fake_complete(t, t->length, LIBUSB_TRANSFER_COMPLETED);
    }
    fake_handle_events();
}

static gint64 seconds_ago(int s)
{
    return g_get_monotonic_time() - (gint64)s * 1000 * 1000;
}

/* ---- tests ------------------------------------------------------------ */

/* Item 8: a buffer-mode capture is read back with several transfers queued,
 * and the ones left over at the end are cancelled, so that it ends. */
static void test_buffer_readback(const char *model, enum libusb_speed speed, int expected_queue)
{
    struct sr_dev_inst *sdi = new_device(profile_named(model, speed), LOGIC, 16);
    struct DSL_context *devc = sdi->priv;
    int steps = 0;

    fprintf(stderr, "buffer-mode readback, %s\n", model);
    fake_reset();
    CHECK_EQ(start_capture(sdi, SR_MHZ(10), FALSE, SR_MHZ(100), FALSE), SR_OK);
    CHECK_EQ(fake_pending_count(), 1 + expected_queue);

    complete_header(sdi);
    CHECK_EQ(packets.trigger, 1);
    CHECK_EQ(devc->status, DSL_DATA);

    while (packets.end == 0 && fake_pending_count() > 0 && steps++ < 10000)
        complete_next_data();

    CHECK_EQ(packets.end, 1);
    CHECK_EQ(packets.logic_bytes, devc->actual_bytes);
    CHECK_EQ(fake_pending_count(), 0);
    CHECK_EQ(fake_cancels, expected_queue - 1);
    CHECK_EQ(fake_live_transfers, 0);
    CHECK_EQ(devc->status, DSL_FINISH);
    CHECK(devc->transfers == NULL);
    free_device(sdi);
}

/* Item 9: the stream queue holds 200 ms at USB 2, but the poll interval
 * stays what it was with 100 ms. */
static void test_stream_queue(void)
{
    struct sr_dev_inst *sdi = new_device(profile_named("DSLogic", LIBUSB_SPEED_HIGH), LOGIC, 3);
    struct DSL_context *devc = sdi->priv;
    /* 100 MHz x 3 channels = 37500 bytes/ms; a transfer holds 20 ms,
     * rounded up to 512 bytes: 750080. */
    const unsigned int buffer = 750080, bytes_per_ms = 37500;
    const unsigned int queue = (200u * bytes_per_ms + buffer - 1) / buffer;   /* 10 */
    const unsigned int poll_n = (100u * bytes_per_ms + buffer - 1) / buffer;  /* 5 */
    const unsigned int old_timeout = buffer * poll_n / bytes_per_ms;

    fprintf(stderr, "stream queue and poll interval, USB 2\n");
    fake_reset();
    CHECK_EQ(start_capture(sdi, SR_MHZ(10), TRUE, SR_MHZ(100), FALSE), SR_OK);
    CHECK_EQ(fake_pending_count(), 1 + queue);
    CHECK_EQ(dsl_get_timeout(sdi), old_timeout + old_timeout / 4);

    /* Stop: the device finishes the transfers. */
    dsl_dev_acquisition_stop(sdi, NULL);
    while (fake_pending_count() > 0)
        complete_next_data();
    CHECK_EQ(packets.end, 1);
    CHECK_EQ(fake_live_transfers, 0);
    (void)devc;
    free_device(sdi);
}

/* Item 5: after a stop, transfers the device never finishes are cancelled
 * once nothing has come back for a while, and the capture ends. */
static void test_stalled_stop(void)
{
    struct sr_dev_inst *sdi = new_device(profile_named("DSLogic", LIBUSB_SPEED_HIGH), LOGIC, 16);
    struct DSL_context *devc = sdi->priv;
    int queued;

    fprintf(stderr, "stop with a device that stops answering\n");
    fake_reset();
    CHECK_EQ(start_capture(sdi, SR_MHZ(10), FALSE, SR_MHZ(100), FALSE), SR_OK);
    complete_header(sdi);
    complete_next_data();
    queued = fake_pending_count();

    dsl_dev_acquisition_stop(sdi, NULL);
    CHECK(devc->abort);
    CHECK(devc->abort_time != 0);

    /* Right after the stop: nothing is cancelled. */
    dsl_cancel_stalled_transfers(sdi);
    CHECK_EQ(fake_cancels, 0);

    /* Long after the stop, but a transfer came back just now: the device is
     * still sending (a long upload), nothing is cancelled. */
    devc->abort_time = seconds_ago(10);
    devc->last_transfer_time = g_get_monotonic_time();
    dsl_cancel_stalled_transfers(sdi);
    CHECK_EQ(fake_cancels, 0);

    /* Nothing for 3 s: cancelled, and the capture ends. */
    devc->last_transfer_time = seconds_ago(3);
    dsl_cancel_stalled_transfers(sdi);
    CHECK_EQ(fake_cancels, queued);
    fake_handle_events();
    CHECK_EQ(packets.end, 1);
    CHECK_EQ(fake_pending_count(), 0);
    CHECK_EQ(fake_live_transfers, 0);
    CHECK_EQ(devc->status, DSL_FINISH);

    /* Once only. */
    dsl_cancel_stalled_transfers(sdi);
    CHECK_EQ(fake_cancels, queued);
    free_device(sdi);
}

/* Item 6: a start that fails part way leaves no transfer behind and sends
 * no end packet; the next start works. */
static void test_failed_start(void)
{
    struct sr_dev_inst *sdi = new_device(profile_named("DSLogic", LIBUSB_SPEED_HIGH), LOGIC, 16);
    struct DSL_context *devc = sdi->priv;
    int steps = 0;

    fprintf(stderr, "a start that fails part way\n");

    /* The third submit (the second data transfer) fails. */
    fake_reset();
    fake_fail_submit_at(3);
    CHECK(start_capture(sdi, SR_MHZ(10), FALSE, SR_MHZ(100), FALSE) != SR_OK);
    CHECK_EQ(fake_pending_count(), 0);
    CHECK_EQ(fake_live_transfers, 0);
    CHECK_EQ(packets.end, 0);
    CHECK_EQ(devc->submitted_transfers, 0);
    CHECK(devc->transfers == NULL);

    /* The header transfer fails. */
    fake_reset();
    fake_fail_submit_at(1);
    CHECK(start_capture(sdi, SR_MHZ(10), FALSE, SR_MHZ(100), FALSE) != SR_OK);
    CHECK_EQ(fake_pending_count(), 0);
    CHECK_EQ(fake_live_transfers, 0);
    CHECK_EQ(packets.end, 0);
    CHECK(devc->transfers == NULL);

    /* And then a normal capture. */
    fake_reset();
    CHECK_EQ(start_capture(sdi, SR_MHZ(10), FALSE, SR_MHZ(100), FALSE), SR_OK);
    complete_header(sdi);
    while (packets.end == 0 && fake_pending_count() > 0 && steps++ < 10000)
        complete_next_data();
    CHECK_EQ(packets.end, 1);
    CHECK_EQ(packets.logic_bytes, devc->actual_bytes);
    CHECK_EQ(fake_live_transfers, 0);
    free_device(sdi);
}

/* Item 5: in loop mode, a transfer whose resubmit fails is still counted,
 * so the capture can end. */
static void test_loop_resubmit_failure(void)
{
    struct sr_dev_inst *sdi = new_device(profile_named("DSLogic", LIBUSB_SPEED_HIGH), LOGIC, 16);
    struct DSL_context *devc = sdi->priv;

    fprintf(stderr, "loop mode with a failed resubmit\n");
    fake_reset();
    CHECK_EQ(start_capture(sdi, SR_MHZ(10), FALSE, SR_MHZ(100), TRUE), SR_OK);
    complete_header(sdi);
    complete_next_data();

    /* The resubmit after the next transfer fails. */
    fake_fail_submit_at(fake_submits + 1);
    complete_next_data();
    CHECK_EQ(devc->status, DSL_DATA);

    /* Stop: the device finishes the remaining transfers. */
    dsl_dev_acquisition_stop(sdi, NULL);
    while (fake_pending_count() > 0)
        complete_next_data();
    CHECK_EQ(packets.end, 1);
    CHECK_EQ(devc->submitted_transfers, 0);
    CHECK_EQ(fake_live_transfers, 0);
    free_device(sdi);
}

static char bitfile[64];

/* Fails the hardware status reads from the nth one (1 = the first) on. */
static int fail_status_from;
static int status_reads_seen;

static int fail_status_reads(uint8_t request_type, uint8_t request, uint16_t value, int dest)
{
    (void)request_type; (void)request; (void)value;
    return dest == DSL_CTL_HW_STATUS && ++status_reads_seen >= fail_status_from;
}

/* Item 2: FPGA configuration fails when the FPGA does not answer, instead
 * of looping forever. */
static void test_fpga_config(void)
{
    gint64 t0;
    double elapsed;

    fprintf(stderr, "FPGA configuration\n");

    fake_reset();
    fake_hw_status = 0xff;
    CHECK_EQ(dsl_fpga_config((libusb_device_handle *)0x4000, bitfile), SR_OK);
    CHECK_EQ(fake_bulk_out_bytes, 5000);

    /* INIT_B never rises. */
    fake_reset();
    fake_hw_status = 0;
    t0 = g_get_monotonic_time();
    CHECK_EQ(dsl_fpga_config((libusb_device_handle *)0x4000, bitfile), SR_ERR);
    elapsed = (g_get_monotonic_time() - t0) / 1e6;
    CHECK(elapsed >= DSL_FPGA_WAIT_MS / 1000.0 && elapsed < DSL_FPGA_WAIT_MS / 1000.0 + 2);
    CHECK_EQ(fake_bulk_out_bytes, 0);

    /* DONE never rises: everything else does. */
    fake_reset();
    fake_hw_status = 0xff & ~bmFPGA_DONE;
    CHECK_EQ(dsl_fpga_config((libusb_device_handle *)0x4000, bitfile), SR_ERR);
    CHECK_EQ(fake_bulk_out_bytes, 5000);

    /* A status read fails while waiting for GPIF_DONE (the second read) or
     * FPGA_DONE (the third), after the image was sent: an error at once.
     * These waits used to end on a failed read as if the bit had come, and
     * the configuration was reported as done. */
    for (int from = 2; from <= 3; from++) {
        fake_reset();
        fail_status_from = from;
        status_reads_seen = 0;
        fake_ctl_fail = fail_status_reads;
        t0 = g_get_monotonic_time();
        CHECK_EQ(dsl_fpga_config((libusb_device_handle *)0x4000, bitfile), SR_ERR);
        elapsed = (g_get_monotonic_time() - t0) / 1e6;
        CHECK(elapsed < 0.5);
        CHECK_EQ(fake_bulk_out_bytes, 5000);
        CHECK_EQ(status_reads_seen, from);
    }

    /* No file: nothing is sent to the device. */
    fake_reset();
    CHECK_EQ(dsl_fpga_config((libusb_device_handle *)0x4000, "/nonexistent.bin"), SR_ERR);
    CHECK_EQ(fake_ctl_count, 0);
}

/* SYS_CLR at once, GPIF_DONE only from the 20th status read on. */
static uint8_t gpif_done_late(int nth)
{
    return nth < 20 ? bmSYS_CLR : 0xff;
}

/* Arming a capture waits for GPIF_DONE after sending the settings, instead
 * of failing the start when a single read comes before it. */
static void test_fpga_arm(void)
{
    struct sr_dev_inst *sdi = new_device(profile_named("DSLogic", LIBUSB_SPEED_HIGH), LOGIC, 16);
    struct DSL_context *devc = sdi->priv;
    struct ds_trigger trig;

    fprintf(stderr, "arming a capture\n");

    memset(&trig, 0, sizeof(trig));
    trigger = &trig;
    devc->cur_samplerate = SR_MHZ(100);
    devc->limit_samples = SR_MHZ(10);
    devc->actual_samples = SR_MHZ(10);

    fake_reset();
    CHECK_EQ(dsl_fpga_arm(sdi), SR_OK);
    CHECK(fake_bulk_out_bytes > 0);
    CHECK_EQ(fake_hw_status_reads, 2);

    fake_reset();
    fake_hw_status_seq = gpif_done_late;
    CHECK_EQ(dsl_fpga_arm(sdi), SR_OK);
    CHECK_EQ(fake_hw_status_reads, 20);

    trigger = NULL;
    free_device(sdi);
}

/* The security block: ready from the secu_ready_from-th read of its control
 * register on, never "passed"; its data register reads 0. */
static int secu_ready_from;
static int secu_ctrl_reads;

static int secu_regs(uint16_t addr, uint8_t *value)
{
    if (addr == SEC_CTRL_ADDR) {
        *value = ++secu_ctrl_reads >= secu_ready_from ? bmSECU_READY : 0;
        return 1;
    }
    if (addr == SEC_DATA_ADDR || addr == SEC_DATA_ADDR + 1) {
        *value = 0;
        return 1;
    }
    return 0;
}

static int fail_i2c_status_reads(uint8_t request_type, uint8_t request, uint16_t value, int dest)
{
    (void)request_type; (void)request; (void)value;
    return dest == DSL_CTL_I2C_STATUS;
}

/* The security check waits for the security block by time as well as by
 * count, so that a shorter DSVIEW_USB_READ_DELAY_US (0 here) does not make
 * it give up on a working device. */
static void test_security_check(void)
{
    struct sr_dev_inst *sdi = new_device(profile_named("DSLogic U3Pro16", LIBUSB_SPEED_SUPER), LOGIC, 16);
    uint16_t encryption[SECU_STEPS] = { 0 };
    gint64 t0;
    double elapsed;

    fprintf(stderr, "security check\n");

    /* Ready at once. */
    fake_reset();
    secu_ready_from = 1;
    secu_ctrl_reads = 0;
    fake_reg_read = secu_regs;
    CHECK_EQ(dsl_secuCheck(sdi, encryption, SECU_STEPS), SR_OK);

    /* Ready after more reads than SECU_TRY_CNT, but within DSL_SECU_WAIT_MS:
     * the count alone gave up here. */
    fake_reset();
    secu_ready_from = 3 * SECU_TRY_CNT;
    secu_ctrl_reads = 0;
    fake_reg_read = secu_regs;
    CHECK_EQ(dsl_secuCheck(sdi, encryption, SECU_STEPS), SR_OK);

    /* Never ready: gives up after DSL_SECU_WAIT_MS. */
    fake_reset();
    secu_ready_from = G_MAXINT;
    secu_ctrl_reads = 0;
    fake_reg_read = secu_regs;
    t0 = g_get_monotonic_time();
    CHECK_EQ(dsl_secuCheck(sdi, encryption, SECU_STEPS), SR_ERR);
    elapsed = (g_get_monotonic_time() - t0) / 1e6;
    CHECK(elapsed >= DSL_SECU_WAIT_MS / 1000.0 && elapsed < DSL_SECU_WAIT_MS / 1000.0 + 1);
    CHECK(secu_ctrl_reads >= SECU_TRY_CNT);

    /* The register cannot be read: an error without waiting. */
    fake_reset();
    fake_ctl_fail = fail_i2c_status_reads;
    t0 = g_get_monotonic_time();
    CHECK_EQ(dsl_secuCheck(sdi, encryption, SECU_STEPS), SR_ERR);
    elapsed = (g_get_monotonic_time() - t0) / 1e6;
    CHECK(elapsed < DSL_SECU_WAIT_MS / 1000.0);

    free_device(sdi);
}

static int fail_firmware_chunks(uint8_t request_type, uint8_t request, uint16_t value, int dest)
{
    (void)request_type; (void)dest;
    return request == 0xa0 && value != 0xe600;
}

/* Item 1: a failed firmware upload is reported, leaves the CPU in reset and
 * closes the device. */
static void test_firmware_upload(void)
{
    fprintf(stderr, "firmware upload\n");

    fake_reset();
    CHECK_EQ(ezusb_upload_firmware(FAKE_DEVICE, 1, bitfile), SR_OK);
    CHECK_EQ(fake_cpu_reset_set, 1);
    CHECK_EQ(fake_cpu_reset_released, 1);
    CHECK_EQ(fake_opens, fake_closes);

    fake_reset();
    CHECK_EQ(ezusb_upload_firmware(FAKE_DEVICE, 1, "/nonexistent.fw"), SR_ERR);
    CHECK_EQ(fake_cpu_reset_released, 0);
    CHECK_EQ(fake_opens, 1);
    CHECK_EQ(fake_closes, 1);

    fake_reset();
    fake_ctl_fail = fail_firmware_chunks;
    CHECK_EQ(ezusb_upload_firmware(FAKE_DEVICE, 1, bitfile), SR_ERR);
    CHECK_EQ(fake_cpu_reset_released, 0);
    CHECK_EQ(fake_opens, fake_closes);
}

static int fail_dest;
static int fail_read_of(uint8_t request_type, uint8_t request, uint16_t value, int dest)
{
    (void)request_type; (void)request; (void)value;
    return dest == fail_dest;
}

/* Item 3: an open that fails part way closes the device. */
static void test_failed_open(void)
{
    struct sr_dev_inst *sdi;
    struct sr_usb_dev_inst *usb;
    gboolean fpga_done;

    fprintf(stderr, "an open that fails part way\n");

    /* The firmware version cannot be read. */
    sdi = new_device(profile_named("DSLogic", LIBUSB_SPEED_HIGH), LOGIC, 16);
    usb = sdi->conn;
    usb->devhdl = NULL;
    sdi->status = SR_ST_INACTIVE;
    fake_reset();
    fail_dest = DSL_CTL_FW_VERSION;
    fake_ctl_fail = fail_read_of;
    CHECK(dsl_dev_open(&driver, sdi, &fpga_done) != SR_OK);
    CHECK_EQ(fake_opens, 1);
    CHECK_EQ(fake_closes, 1);
    CHECK_EQ(fake_claims, 0);
    CHECK(usb->devhdl == NULL);

    /* The hardware status cannot be read, after the interface is claimed. */
    fake_reset();
    fail_dest = DSL_CTL_HW_STATUS;
    fake_ctl_fail = fail_read_of;
    CHECK(dsl_dev_open(&driver, sdi, &fpga_done) != SR_OK);
    CHECK_EQ(fake_opens, fake_closes);
    CHECK_EQ(fake_claims, fake_releases);
    CHECK_EQ(sdi->status, SR_ST_INACTIVE);
    CHECK(usb->devhdl == NULL);

    /* The FPGA is a version this build does not support: still reported as
     * incompatible, but closed. */
    fake_reset();
    fake_hw_status = bmFPGA_DONE;
    fake_hdl_version = DSL_HDL_VERSION + 1;
    CHECK(dsl_dev_open(&driver, sdi, &fpga_done) != SR_OK);
    CHECK_EQ(sdi->status, SR_ST_INCOMPATIBLE);
    CHECK_EQ(fake_opens, fake_closes);
    CHECK_EQ(fake_claims, fake_releases);

    /* Opening again with a supported FPGA works, from a fresh handle. */
    fake_reset();
    fake_hw_status = bmFPGA_DONE;
    fake_hdl_version = DSL_HDL_VERSION;
    CHECK_EQ(dsl_dev_open(&driver, sdi, &fpga_done), SR_OK);
    CHECK_EQ(sdi->status, SR_ST_ACTIVE);
    CHECK_EQ(fake_opens, 1);
    CHECK_EQ(fake_closes, 0);
    CHECK_EQ(fake_claims, 1);
    free_device(sdi);
}

int main(void)
{
    FILE *f;
    char buf[5000];

    /* The status reads would otherwise each wait 10 ms. */
    setenv("DSVIEW_USB_READ_DELAY_US", "0", 1);

    snprintf(bitfile, sizeof(bitfile), "/tmp/drivertest-%d.bin", (int)getpid());
    f = fopen(bitfile, "wb");
    memset(buf, 0xa5, sizeof(buf));
    fwrite(buf, 1, sizeof(buf), f);
    fclose(f);

    test_buffer_readback("DSLogic", LIBUSB_SPEED_HIGH, 4);
    test_buffer_readback("DSLogic U3Pro16", LIBUSB_SPEED_SUPER, 8);
    test_buffer_readback("DSLogic U3Pro16", LIBUSB_SPEED_HIGH, 4);
    test_stream_queue();
    test_stalled_stop();
    test_failed_start();
    test_loop_resubmit_failure();
    test_fpga_config();
    test_fpga_arm();
    test_security_check();
    test_firmware_upload();
    test_failed_open();

    unlink(bitfile);

    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    fprintf(stderr, "all driver tests passed\n");
    return 0;
}
