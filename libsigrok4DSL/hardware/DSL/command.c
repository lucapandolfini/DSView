/*
 * This file is part of the libsigrok project.
 *
 * Copyright (C) 2013 Bert Vermeulen <bert@biot.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */


#include "../../libsigrok-internal.h"
#include "command.h"
#include "dsl.h"
#include <assert.h>
#include <stdlib.h>
#include "../../log.h"

SR_PRIV int command_ctl_wr(libusb_device_handle *devhdl, struct ctl_wr_cmd cmd)
{
    int ret;

    assert(devhdl);

    /* These carry no address, and the callers never set one: they reuse a
     * ctl_wr_cmd whose offset is whatever the previous command left in it.
     * Real hardware ignores it, but a device that routes them wrongly then
     * acts on a random address - MSO-E8 firmware wrote INTRDY's data byte into
     * its EEPROM that way. Send a defined zero instead. */
    switch (cmd.header.dest) {
    case DSL_CTL_PROG_B:
    case DSL_CTL_SYS:
    case DSL_CTL_LED:
    case DSL_CTL_INTRDY:
    case DSL_CTL_WORDWIDE:
        cmd.header.offset = 0;
        break;
    default:
        break;
    }

    /* Send the control command. */
    ret = libusb_control_transfer(devhdl, LIBUSB_REQUEST_TYPE_VENDOR |
            LIBUSB_ENDPOINT_OUT, CMD_CTL_WR, 0x0000, 0x0000,
            (unsigned char *)&cmd, cmd.header.size+sizeof(struct ctl_header), 3000);
    if (ret < 0) {
        sr_err("Unable to send CMD_CTL_WR command(dest:%d/offset:%d/size:%d): %s.",
               cmd.header.dest, cmd.header.offset, cmd.header.size,
               libusb_error_name(ret));
        return SR_ERR;
    }

    return SR_OK;
}

/*
 * Between asking the firmware for a value (CMD_CTL_RD_PRE) and reading it
 * (CMD_CTL_RD). Every register or status read waits this long, so it adds up:
 * opening a DSLogic takes about 40 reads, mostly in the security check, which
 * is 0.4 s of waiting at 10 ms. The firmware protocol is not documented, so it
 * is unknown how much of the 10 ms the firmware needs. The default stays 10 ms;
 * DSVIEW_USB_READ_DELAY_US sets another value (in microseconds, 0 to 100000)
 * to try a shorter one on real hardware without rebuilding.
 */
#define CTL_RD_DELAY_US_DEFAULT (10 * 1000)

static gulong ctl_rd_delay_us(void)
{
    static gsize once = 0;
    static gulong delay_us = CTL_RD_DELAY_US_DEFAULT;

    if (g_once_init_enter(&once)) {
        const char *env = g_getenv("DSVIEW_USB_READ_DELAY_US");
        if (env != NULL && *env != '\0') {
            char *end = NULL;
            unsigned long v = strtoul(env, &end, 10);
            if (end != env && *end == '\0' && v <= 100000) {
                delay_us = v;
                sr_info("USB read delay: %lu us (DSVIEW_USB_READ_DELAY_US).", v);
            } else {
                sr_warn("Ignoring DSVIEW_USB_READ_DELAY_US=\"%s\": not 0 to 100000.", env);
            }
        }
        g_once_init_leave(&once, 1);
    }
    return delay_us;
}

SR_PRIV int command_ctl_rd(libusb_device_handle *devhdl, struct ctl_rd_cmd cmd)
{
    int ret;

    assert(devhdl);

    /* Send the control message. */
    ret = libusb_control_transfer(devhdl, LIBUSB_REQUEST_TYPE_VENDOR |
            LIBUSB_ENDPOINT_OUT, CMD_CTL_RD_PRE, 0x0000, 0x0000,
            (unsigned char *)&cmd, sizeof(struct ctl_header), 3000);
    if (ret < 0) {
        sr_err("Unable to send CMD_CTL_RD_PRE command(dest:%d/offset:%d/size:%d): %s.",
               cmd.header.dest, cmd.header.offset, cmd.header.size,
               libusb_error_name(ret));
        return SR_ERR;
    }

    g_usleep(ctl_rd_delay_us());

    /* Send the control message. */
    ret = libusb_control_transfer(devhdl, LIBUSB_REQUEST_TYPE_VENDOR |
        LIBUSB_ENDPOINT_IN, CMD_CTL_RD, 0x0000, 0x0000,
        (unsigned char *)cmd.data, cmd.header.size, 3000);

    if (ret < 0) {
        sr_err("Unable to send CMD_CTL_RD command: %s.",
               libusb_error_name(ret));
        return SR_ERR;
    }

    return SR_OK;
}
