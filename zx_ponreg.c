/* SPDX-License-Identifier: GPL-2.0 */
/*
 * zx_ponreg - FPGA Register Access Character Device Driver
 * 
 * Compatible with Linux kernel 2.6.32 through 6.x
 * 
 * Original module analysis:
 * - Character device "fpga" with major number 222
 * - 256 minor devices (0-255)
 * - FPGA register base address: 0xF4000000
 * - Exported symbols: fpga_read_reg, fpga_write_reg
 * - ioctl interface for read/write operations
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/device.h>
#include <linux/cdev.h>
#include <linux/uaccess.h>
#include <linux/io.h>
#include <linux/ioctl.h>
#include <linux/version.h>

#if LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,26)
#include <linux/printk.h>
#endif

/* Module metadata */
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Original Author");
MODULE_DESCRIPTION("FPGA register access character device driver");
MODULE_ALIAS("fpga");

/* Device configuration */
#define FPGA_MAJOR          222
#define FPGA_MINOR_COUNT    256
#define FPGA_DEVICE_NAME    "fpga"

/* FPGA register base address */
#define FPGA_REG_BASE       0xF4000000UL
#define FPGA_REG_SIZE       0x1000

/* IOCTL command definitions */
#define FPGA_IOCTL_READ     0
#define FPGA_IOCTL_WRITE    1

/* Structure for ioctl communication (12 bytes = 3 ints) */
struct fpga_ioctl_data {
    unsigned int reg;       /* Register index */
    unsigned int data;      /* Data value */
    unsigned int count;     /* Count for bulk operations */
};

/* Global variables */
static void __iomem *pon_reg_base;
static struct class *fpga_class;
static struct device *fpga_device;

/*
 * Forward declarations for file operations
 * Kernel version compatibility handling
 */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,36)
static long fpga_ioctl(struct file *filp, unsigned int cmd, unsigned long arg);
#else
static int fpga_ioctl(struct inode *inode, struct file *filp, unsigned int cmd, unsigned long arg);
#endif

/*
 * fpga_read_reg - Read a value from FPGA register
 * @reg: Register index
 * 
 * Exported for use by other kernel modules
 * Compatible with older kernels using __iowrite32/__ioread32
 */
unsigned int fpga_read_reg(unsigned int reg)
{
    if (!pon_reg_base) {
        pr_err("fpga: register base not mapped\n");
        return 0;
    }
    return ioread32(pon_reg_base + (reg << 2));
}
EXPORT_SYMBOL(fpga_read_reg);

/*
 * fpga_write_reg - Write a value to FPGA register
 * @reg: Register index
 * @value: Value to write
 * 
 * Exported for use by other kernel modules
 */
void fpga_write_reg(unsigned int reg, unsigned int value)
{
    if (!pon_reg_base) {
        pr_err("fpga: register base not mapped\n");
        return;
    }
    iowrite32(value, pon_reg_base + (reg << 2));
}
EXPORT_SYMBOL(fpga_write_reg);

/*
 * Alias functions for compatibility with original driver naming
 */
unsigned int fpga_read_reg_one(unsigned int reg)
{
    return fpga_read_reg(reg);
}
EXPORT_SYMBOL(fpga_read_reg_one);

void fpga_write_reg_one(unsigned int reg, unsigned int value)
{
    fpga_write_reg(reg, value);
}
EXPORT_SYMBOL(fpga_write_reg_one);

/*
 * fpga_open - Open device handler
 * Always returns success
 */
static int fpga_open(struct inode *inode, struct file *filp)
{
    return 0;
}

/*
 * fpga_release - Release/close device handler
 * Always returns success
 */
static int fpga_release(struct inode *inode, struct file *filp)
{
    return 0;
}

/*
 * fpga_ioctl - IOCTL handler for register read/write operations
 * 
 * Commands:
 *   FPGA_IOCTL_READ (0): Read registers starting from reg index, count times
 *   FPGA_IOCTL_WRITE (1): Write data to register at reg index
 * 
 * Compatible with both old (with inode) and new (without inode) kernel APIs
 */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,36)
static long fpga_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
#else
static int fpga_ioctl(struct inode *inode, struct file *filp, unsigned int cmd, unsigned long arg)
#endif
{
    struct fpga_ioctl_data ioctl_data;
    unsigned int i;
    int ret;

    /* 
     * Validate user space pointer accessibility
     * Compatible with older kernels that used access_ok() differently
     */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5,0,0)
    if (!access_ok(arg, sizeof(struct fpga_ioctl_data)))
#else
    if (!access_ok(VERIFY_READ, arg, sizeof(struct fpga_ioctl_data)))
#endif
    {
        pr_err("fpga: access check failed\n");
        return -EFAULT;
    }

    /* Zero initialize to prevent information leakage */
    memset(&ioctl_data, 0, sizeof(struct fpga_ioctl_data));

    /* Copy data from user space */
    ret = copy_from_user(&ioctl_data, (void __user *)arg, sizeof(struct fpga_ioctl_data));
    if (ret) {
        pr_err("fpga: copy_from_user failed!\n");
        return -EFAULT;
    }

    /* Handle IOCTL commands */
    switch (cmd) {
    case FPGA_IOCTL_READ:
        /* Read multiple registers */
        for (i = 0; i < ioctl_data.count; i++) {
            unsigned int reg_idx = ioctl_data.reg + i;
            unsigned int value = fpga_read_reg(reg_idx);
            pr_info("fpga read: reg=0x%08x, value=0x%08x\n", reg_idx, value);
        }
        break;

    case FPGA_IOCTL_WRITE:
        /* Write to a single register */
        fpga_write_reg(ioctl_data.reg, ioctl_data.data);
        pr_info("fpga write: reg=0x%08x, data=0x%08x\n", ioctl_data.reg, ioctl_data.data);
        break;

    default:
        pr_err("fpga: unknown ioctl command %u\n", cmd);
        return -ENOTTY;
    }

    return 0;
}

/*
 * File operations structure
 * Use appropriate ioctl handler based on kernel version
 */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,36)
static const struct file_operations fpga_fops = {
    .owner          = THIS_MODULE,
    .open           = fpga_open,
    .release        = fpga_release,
    .unlocked_ioctl = fpga_ioctl,
};
#else
static const struct file_operations fpga_fops = {
    .owner          = THIS_MODULE,
    .open           = fpga_open,
    .release        = fpga_release,
    .ioctl          = fpga_ioctl,
};
#endif

/*
 * fpga_init - Module initialization function
 * 
 * Compatibility notes:
 * - Kernel 2.6.x: Use register_chrdev() with major number
 * - Kernel 3.x+: Can also use register_chrdev_region() + cdev_add()
 * - We use register_chrdev() for compatibility with original driver
 * - ioremap() is used to map physical address to kernel virtual address
 * - class_create() API changed in kernel 6.4 (device_create() needs parent)
 */
static int __init fpga_init(void)
{
    int ret;

    printk(KERN_INFO "fpga: initializing driver for " FPGA_DEVICE_NAME "\n");

    /* Register character device with major number 222 */
    ret = register_chrdev(FPGA_MAJOR, FPGA_DEVICE_NAME, &fpga_fops);
    if (ret < 0) {
        printk(KERN_ERR "register fpga driver failed!\n");
        return ret;
    }

    printk(KERN_INFO "register fpga driver success, major=%d\n", FPGA_MAJOR);

    /* Map FPGA register space to kernel virtual address */
    pon_reg_base = ioremap(FPGA_REG_BASE, FPGA_REG_SIZE);
    if (!pon_reg_base) {
        printk(KERN_ERR "fpga: failed to map register space at 0x%lx\n", FPGA_REG_BASE);
        unregister_chrdev(FPGA_MAJOR, FPGA_DEVICE_NAME);
        return -ENOMEM;
    }

    printk(KERN_INFO "fpga: mapped register base at 0x%lx to %p\n", FPGA_REG_BASE, pon_reg_base);

    /* Create device class for automatic /dev node creation */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6,4,0)
    fpga_class = class_create(FPGA_DEVICE_NAME);
#else
    fpga_class = class_create(THIS_MODULE, FPGA_DEVICE_NAME);
#endif
    if (IS_ERR(fpga_class)) {
        printk(KERN_ERR "fpga: failed to create class\n");
        iounmap(pon_reg_base);
        unregister_chrdev(FPGA_MAJOR, FPGA_DEVICE_NAME);
        return PTR_ERR(fpga_class);
    }

    /* Create device node */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(2,6,27)
    fpga_device = device_create(fpga_class, NULL, MKDEV(FPGA_MAJOR, 0), NULL, FPGA_DEVICE_NAME);
#else
    fpga_device = device_create(fpga_class, NULL, MKDEV(FPGA_MAJOR, 0), FPGA_DEVICE_NAME);
#endif
    if (IS_ERR(fpga_device)) {
        printk(KERN_ERR "fpga: failed to create device\n");
        class_destroy(fpga_class);
        iounmap(pon_reg_base);
        unregister_chrdev(FPGA_MAJOR, FPGA_DEVICE_NAME);
        return PTR_ERR(fpga_device);
    }

    printk(KERN_INFO "fpga: device node created at /dev/" FPGA_DEVICE_NAME "\n");

    return 0;
}

/*
 * fpga_exit - Module cleanup function
 * 
 * Properly cleans up all resources in reverse order of initialization
 */
static void __exit fpga_exit(void)
{
    /* Remove device node */
    if (fpga_device) {
        device_destroy(fpga_class, MKDEV(FPGA_MAJOR, 0));
    }

    /* Destroy device class */
    if (fpga_class) {
        class_destroy(fpga_class);
    }

    /* Unregister character device */
    unregister_chrdev(FPGA_MAJOR, FPGA_DEVICE_NAME);

    /* Unmap I/O memory */
    if (pon_reg_base) {
        iounmap(pon_reg_base);
        pon_reg_base = NULL;
    }

    printk(KERN_INFO "fpga: driver removed\n");
}

/* Module entry/exit points */
module_init(fpga_init);
module_exit(fpga_exit);
