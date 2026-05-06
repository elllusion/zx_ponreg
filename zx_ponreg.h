/* SPDX-License-Identifier: GPL-2.0 */
/*
 * zx_ponreg.h - Public interface for FPGA register access driver
 *
 * This header file should be included by user-space applications
 * and kernel modules that need to interact with the fpga driver.
 */

#ifndef _ZX_PONREG_H
#define _ZX_PONREG_H

#include <linux/types.h>
#include <linux/ioctl.h>

/* Device name */
#define FPGA_DEVICE_NAME    "fpga"
#define FPGA_DEVICE_PATH    "/dev/fpga"

/* Major device number (same as original driver) */
#define FPGA_MAJOR          222

/* IOCTL command numbers - matching original driver */
#define FPGA_IOCTL_CMD_BASE     0x00
#define FPGA_IOCTL_READ         0
#define FPGA_IOCTL_WRITE        1

/*
 * IOCTL data structure
 * Total size: 12 bytes (3 x 32-bit integers)
 * This matches the original driver's layout exactly
 */
struct fpga_reg_data {
    __u32 reg;      /* Register index/offset */
    __u32 data;     /* Data value for write operations */
    __u32 count;    /* Number of registers for bulk read */
};

/*
 * Helper macro to calculate data size for access_ok() checks
 * Compatible with older kernels that require size parameter
 */
#if defined(__KERNEL__)
#include <linux/version.h>

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5,0,0)
#define FPGA_ACCESS_OK(arg) \
    access_ok(arg, sizeof(struct fpga_reg_data))
#else
#define FPGA_ACCESS_OK(arg) \
    access_ok(VERIFY_READ, arg, sizeof(struct fpga_reg_data))
#endif
#endif

/* User-space helper functions can be implemented using these definitions */
#ifndef __KERNEL__

#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>

/*
 * User-space helper: Open the FPGA device
 * Returns file descriptor or -1 on error
 */
static inline int fpga_device_open(void)
{
    return open(FPGA_DEVICE_PATH, O_RDWR);
}

/*
 * User-space helper: Close the FPGA device
 */
static inline void fpga_device_close(int fd)
{
    close(fd);
}

/*
 * User-space helper: Read FPGA registers
 * @fd: File descriptor from fpga_device_open()
 * @reg: Starting register index
 * @count: Number of registers to read
 * Returns 0 on success, -1 on error
 */
static inline int fpga_read_regs(int fd, unsigned int reg, unsigned int count)
{
    struct fpga_reg_data data;
    data.reg = reg;
    data.data = 0;
    data.count = count;
    return ioctl(fd, FPGA_IOCTL_READ, &data);
}

/*
 * User-space helper: Write FPGA register
 * @fd: File descriptor from fpga_device_open()
 * @reg: Register index
 * @value: Value to write
 * Returns 0 on success, -1 on error
 */
static inline int fpga_write_reg(int fd, unsigned int reg, unsigned int value)
{
    struct fpga_reg_data data;
    data.reg = reg;
    data.data = value;
    data.count = 0;
    return ioctl(fd, FPGA_IOCTL_WRITE, &data);
}

#endif /* __KERNEL__ */

#endif /* _ZX_PONREG_H */
