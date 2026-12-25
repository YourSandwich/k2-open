// SPDX-License-Identifier: GPL-2.0-only
/*
 * A made-up tlsc6x touch chip on a made-up I2C bus, for linux/test_disk.sh. What is written to its parameter `report`, the 18 bytes
 * of the chip's answer in hexadecimal, stands in its registers when it raises the interrupt.
 */
#include <linux/hex.h>
#include <linux/i2c.h>
#include <linux/interrupt.h>
#include <linux/irq.h>
#include <linux/irq_sim.h>
#include <linux/irqdomain.h>
#include <linux/module.h>

#define CHIP 0x2e
#define REPORT 18

static u8 registers[256];
static struct irq_domain *domain;
static struct i2c_client *chip;
static int interrupt;

static int transfer(struct i2c_adapter *bus, struct i2c_msg *messages, int count)
{
	static u8 at;
	int i, j;

	for (i = 0; i < count; i++) {
		struct i2c_msg *message = &messages[i];

		if (message->addr != CHIP)
			return -ENXIO;
		for (j = 0; j < message->len; j++) {
			if (message->flags & I2C_M_RD)
				message->buf[j] = registers[at++];
			else if (j == 0)
				at = message->buf[0];
			else
				registers[at++] = message->buf[j];
		}
	}
	return count;
}

static u32 functionality(struct i2c_adapter *bus)
{
	return I2C_FUNC_I2C;
}

static const struct i2c_algorithm algorithm = { .xfer = transfer, .functionality = functionality };
static struct i2c_adapter bus = { .owner = THIS_MODULE, .name = "emulated touch bus", .algo = &algorithm };

static int set_report(const char *text, const struct kernel_param *parameter)
{
	if (strlen(text) < 2 * REPORT || hex2bin(registers, text, REPORT))
		return -EINVAL;
	return irq_set_irqchip_state(interrupt, IRQCHIP_STATE_PENDING, true);
}

static const struct kernel_param_ops report_ops = { .set = set_report };
module_param_cb(report, &report_ops, NULL, 0200);
MODULE_PARM_DESC(report, "what the chip answers next, 18 bytes in hexadecimal");

static int __init start(void)
{
	struct i2c_board_info info = { I2C_BOARD_INFO("ft6236", CHIP) };
	int error;

	domain = irq_domain_create_sim(NULL, 1);
	if (IS_ERR(domain))
		return PTR_ERR(domain);
	info.irq = interrupt = irq_create_mapping(domain, 0);
	error = i2c_add_adapter(&bus);
	if (error)
		goto no_bus;
	chip = i2c_new_client_device(&bus, &info);
	if (!IS_ERR(chip))
		return 0;
	error = PTR_ERR(chip);
	i2c_del_adapter(&bus);
no_bus:
	irq_dispose_mapping(interrupt);
	irq_domain_remove_sim(domain);
	return error;
}

static void __exit stop(void)
{
	i2c_unregister_device(chip);
	i2c_del_adapter(&bus);
	irq_dispose_mapping(interrupt);
	irq_domain_remove_sim(domain);
}

module_init(start);
module_exit(stop);
MODULE_DESCRIPTION("made-up tlsc6x touch chip");
MODULE_LICENSE("GPL");
