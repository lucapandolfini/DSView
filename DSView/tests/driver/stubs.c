/*
 * What the driver files need from the rest of libsigrok4DSL, reduced to what
 * the tests check: the packets sent to DSView are counted, the log is dropped
 * (or printed with DRIVER_TEST_LOG=1).
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "libsigrok-internal.h"
#include "stubs.h"

xlog_writer *sr_log = NULL;
char DS_RES_PATH[500] = "/nonexistent";
struct ds_trigger *trigger = NULL;

struct packet_counts packets;
int last_error;

static void log_line(const char *level, const char *format, va_list ap)
{
    static int on = -1;
    if (on < 0)
        on = getenv("DRIVER_TEST_LOG") != NULL;
    if (!on)
        return;
    fprintf(stderr, "  [%s] ", level);
    vfprintf(stderr, format, ap);
    fputc('\n', stderr);
}

#define LOG_FN(name, level) \
    int name(xlog_writer *wr, const char *format, ...) \
    { va_list ap; (void)wr; va_start(ap, format); log_line(level, format, ap); va_end(ap); return 0; }

LOG_FN(xlog_err, "err")
LOG_FN(xlog_warn, "warn")
LOG_FN(xlog_info, "info")
LOG_FN(xlog_dbg, "dbg")
LOG_FN(xlog_detail, "detail")

SR_PRIV int ds_data_forward(const struct sr_dev_inst *sdi, const struct sr_datafeed_packet *packet)
{
    (void)sdi;
    switch (packet->type) {
    case SR_DF_LOGIC:
        packets.logic++;
        packets.logic_bytes += ((const struct sr_datafeed_logic *)packet->payload)->length;
        break;
    case SR_DF_TRIGGER:
        packets.trigger++;
        break;
    case SR_DF_END:
        packets.end++;
        break;
    default:
        packets.other++;
        break;
    }
    return SR_OK;
}

SR_PRIV void ds_set_last_error(int error)
{
    last_error = error;
}

#define TRIG_FN(name) \
    SR_PRIV uint16_t name(uint16_t stage, uint16_t msc, uint16_t lsc, gboolean qutr_mode, gboolean half_mode) \
    { (void)stage; (void)msc; (void)lsc; (void)qutr_mode; (void)half_mode; return 0; }

TRIG_FN(ds_trigger_get_mask0)
TRIG_FN(ds_trigger_get_value0)
TRIG_FN(ds_trigger_get_edge0)
TRIG_FN(ds_trigger_get_mask1)
TRIG_FN(ds_trigger_get_value1)
TRIG_FN(ds_trigger_get_edge1)

SR_PRIV struct sr_channel *sr_channel_new(uint16_t index, int type, gboolean enabled, const char *name)
{
    struct sr_channel *ch = g_new0(struct sr_channel, 1);
    ch->index = index;
    ch->type = type;
    ch->enabled = enabled;
    ch->name = g_strdup(name);
    return ch;
}

SR_PRIV void sr_dev_inst_free(struct sr_dev_inst *sdi) { (void)sdi; }
SR_PRIV void sr_usb_dev_inst_free(struct sr_usb_dev_inst *usb) { (void)usb; }
SR_PRIV void sr_serial_dev_inst_free(struct sr_serial_dev_inst *serial) { (void)serial; }
