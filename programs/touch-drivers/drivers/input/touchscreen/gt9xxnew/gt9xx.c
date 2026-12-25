/* gt9xxnew_ts.ko of Creality's 1.1.8.0, 0x2990 to 0x4ff7. Goodix's driver V2.2 as Allwinner's kernel 5.4.61 for the T113 has it,
 * with Creality's settings; changed in 2026: what those settings switch off is left out.
 *
 * 2010 - 2013 Goodix Technology. Authors: andrew@goodix.com, meta@goodix.com
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be a reference
 * to you, when you are integrating the GOODiX's CTP IC into your system,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 */

#include <linux/irq.h>
#include "gt9xx.h"
#include <linux/pm_runtime.h>

#include <linux/pm.h>

static int gUseDetect;
static int startup(void);

#define KEY_NUM		8
static const char *goodix_ts_name = "goodix-ts";
static struct workqueue_struct *goodix_wq;
struct i2c_client *i2c_connect_client;
u8 config[GTP_CONFIG_MAX_LENGTH + GTP_ADDR_LENGTH]
	= {GTP_REG_CONFIG_DATA >> 8, GTP_REG_CONFIG_DATA & 0xff};
unsigned int ctp_key_list[KEY_NUM] = {KEY_SWITCHVIDEOMODE, KEY_KBDILLUMTOGGLE, KEY_KBDILLUMDOWN, KEY_KBDILLUMUP, KEY_SEND, KEY_REPLY, KEY_FORWARDMAIL, KEY_SAVE};

static s8 gtp_i2c_test(struct i2c_client *client);
void gtp_reset_guitar(struct i2c_client *client, s32 ms);
s32 gtp_send_cfg(struct i2c_client *client);
void gtp_int_sync(s32 ms);

static ssize_t gt91xx_config_read_proc(struct file *, char __user *, size_t, loff_t *);
static ssize_t gt91xx_config_write_proc(struct file *, const char __user *, size_t, loff_t *);

static struct proc_dir_entry *gt91xx_config_proc;
static const struct file_operations config_proc_ops = {
	.owner = THIS_MODULE,
	.read = gt91xx_config_read_proc,
	.write = gt91xx_config_write_proc,
};

extern s32 init_wr_node(struct i2c_client *);
extern void uninit_wr_node(void);

static bool gtp_gesture_wakeup;
static bool gtp_normal_wakeup;
static bool gtp_power_ctrl_sleep;
static bool g_suspend_flag;
unsigned long tp_wakeup_timecheck;
#define GT_LONGPRESS_TIME_MS           1000
#define GT_DEBOUNCE_TIME_MS           1000

typedef enum {
	DOZE_DISABLED = 0,
	DOZE_ENABLED = 1,
	DOZE_WAKEUP = 2,
} DOZE_T;

enum {
	TP_WAKEUP_INIT = 0,
	TP_WAKEUP_TRIGGER,
	TP_WAKEUP_CHECK,
	TP_WAKEUP_DEBOUNCE,
};

static DOZE_T doze_status = DOZE_DISABLED;
static unsigned long idle_data;
static int tp_wakeup_status;
static s8 gtp_enter_doze(struct goodix_ts_data *ts);

u8 grp_cfg_version;

#define CTP_IRQ_NUMBER          (config_info.int_number)
#define CTP_IRQ_MODE		(IRQF_TRIGGER_FALLING)
#define CTP_NAME		("gt9xxnew_ts")
#define SCREEN_MAX_X	(screen_max_x)
#define SCREEN_MAX_Y	(screen_max_y)
static int screen_max_x;
static int screen_max_y;
static int revert_x_flag;
static int revert_y_flag;
static int exchange_x_y_flag;
static __u32 twi_id;
static char irq_pin_name[8];
static u32 debug_mask;
enum {
	DEBUG_INIT = 1U << 0,
	DEBUG_SUSPEND = 1U << 1,
	DEBUG_INT_INFO = 1U << 2,
	DEBUG_X_Y_INFO = 1U << 3,
	DEBUG_KEY_INFO = 1U << 4,
	DEBUG_WAKEUP_INFO = 1U << 5,
	DEBUG_OTHERS_INFO = 1U << 6,
};
#define dprintk(level_mask, fmt, arg...)	do {if (unlikely(debug_mask & level_mask)) \
		printk("***CTP***"fmt, ## arg); \
	} while (0)
module_param_named(debug_mask, debug_mask, int, S_IRUGO | S_IWUSR | S_IWGRP);
static const unsigned short normal_i2c[3] = {0x14, 0x5d, I2C_CLIENT_END};
struct ctp_config_info config_info = {
	.input_type = CTP_TYPE,
	.name = NULL,
	.int_number = 0,
};

static int ctp_detect(struct i2c_client *client, struct i2c_board_info *info)
{
	struct i2c_adapter *adapter = client->adapter;
	int  ret = -1;
	printk("the adapter number is %d\n", adapter->nr);

	if (!i2c_check_functionality(adapter, I2C_FUNC_SMBUS_BYTE_DATA)) {
		printk("======return=====\n");
		return -ENODEV;
	}

	if (twi_id == adapter->nr) {
		printk("%s: addr = %x\n", __func__, client->addr);
		ret = gtp_i2c_test(client);
		printk("detect ret %d\n", ret);
		if (!ret) {
			printk("%s:I2C connection might be something wrong \n", __func__);
			return -ENODEV;
		} else {
			strlcpy(info->type, CTP_NAME, I2C_NAME_SIZE);
			printk("======detect ok !=====\n");
			return 0;
		}
	} else {
		return -ENODEV;
	}
}

void ctp_print_info(struct ctp_config_info info, int debug_level)
{
	if (debug_level == DEBUG_INIT) {
		dprintk(DEBUG_INIT, "info.ctp_used:%d\n", info.ctp_used);
		dprintk(DEBUG_INIT, "info.twi_id:%d\n", info.twi_id);
		dprintk(DEBUG_INIT, "info.screen_max_x:%d\n", info.screen_max_x);
		dprintk(DEBUG_INIT, "info.screen_max_y:%d\n", info.screen_max_y);
		dprintk(DEBUG_INIT, "info.revert_x_flag:%d\n", info.revert_x_flag);
		dprintk(DEBUG_INIT, "info.revert_y_flag:%d\n", info.revert_y_flag);
		dprintk(DEBUG_INIT, "info.exchange_x_y_flag:%d\n", info.exchange_x_y_flag);
		dprintk(DEBUG_INIT, "info.irq_gpio_number:%d\n", info.irq_gpio.gpio);
		dprintk(DEBUG_INIT, "info.wakeup_gpio_number:%d\n", info.wakeup_gpio.gpio);
	}
}

int ctp_wakeup(int status, int ms)
{
	dprintk(DEBUG_INIT, "***CTP*** %s:status:%d,ms = %d\n", __func__, status, ms);

	if (status == 0) {
		if (ms == 0) {
			__gpio_set_value(config_info.wakeup_gpio.gpio, 0);
		} else {
			__gpio_set_value(config_info.wakeup_gpio.gpio, 0);
			msleep(ms);
			__gpio_set_value(config_info.wakeup_gpio.gpio, 1);
		}
	}
	if (status == 1) {
		if (ms == 0) {
			__gpio_set_value(config_info.wakeup_gpio.gpio, 1);
		} else {
			__gpio_set_value(config_info.wakeup_gpio.gpio, 1);
			msleep(ms);
			__gpio_set_value(config_info.wakeup_gpio.gpio, 0);
		}
	}
	msleep(5);

	return 0;
}

void gtp_set_int_value(int status)
{
	long unsigned int	config;

	config = SUNXI_PINCFG_PACK(SUNXI_PINCFG_TYPE_FUNC, 0xFFFF);

	if (1 != SUNXI_PINCFG_UNPACK_VALUE(config)) {
		config = SUNXI_PINCFG_PACK(SUNXI_PINCFG_TYPE_FUNC, 1);
	}

	__gpio_set_value(CTP_IRQ_NUMBER, status);
}

void gtp_set_io_int(void)
{
	long unsigned int	config;
	config = SUNXI_PINCFG_PACK(SUNXI_PINCFG_TYPE_FUNC, 0xFFFF);

	if (6 != SUNXI_PINCFG_UNPACK_VALUE(config)) {
		config = SUNXI_PINCFG_PACK(SUNXI_PINCFG_TYPE_FUNC, 6);
	}
}

void gtp_io_init(int ms)
{
	ctp_wakeup(0, 0);
	msleep(ms);
	gtp_set_int_value(0);
	msleep(2);

	ctp_wakeup(1, 0);
	msleep(6);
	gpio_direction_output(config_info.wakeup_gpio.gpio, 1);
	gtp_int_sync(50);
}

static ssize_t gtp_gesture_enable_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
	unsigned long data;
	data = simple_strtoul(buf, NULL, 10);
	dprintk(DEBUG_INIT, "%s g_suspend_flag=%d,gtp_gesture_wakeup=%d,enable=%ld\n", __func__, g_suspend_flag, gtp_gesture_wakeup, data);
	if (!g_suspend_flag) {
		if (data) {
			gtp_gesture_wakeup = 1;
			gtp_power_ctrl_sleep = 0;
			dprintk(DEBUG_INIT, "%s gtp_gesture_wakeup=%d,enable=%ld\n", __func__, gtp_gesture_wakeup, data);
		} else {
			gtp_gesture_wakeup = 0;
			gtp_power_ctrl_sleep = 1;
			dprintk(DEBUG_INIT, "%s gtp_gesture_wakeup=%d,enable=%ld\n", __func__, gtp_gesture_wakeup, data);
		}
	} else
		dprintk(DEBUG_INIT, "%s gtp is suspend!!!! gtp_gesture_wakeup cann't be set!! gtp_gesture_wakeup=%d,enable=%ld\n", __func__, gtp_gesture_wakeup, data);
	return count;
}
static ssize_t gtp_gesture_enable_show(struct device *dev,
				       struct device_attribute *attr, char *buf)
{
	int enable;
	if (gtp_gesture_wakeup)
		enable = 1;
	else
		enable = 0;
	return sprintf(buf, "%d\n", enable);
}
static DEVICE_ATTR(enable, S_IRUGO | S_IWUSR | S_IWGRP,
		   gtp_gesture_enable_show, gtp_gesture_enable_store);
static struct attribute *gtp_attributes[] = {
	&dev_attr_enable.attr,
	NULL
};
static struct attribute_group gtp_attribute_group = {
	.attrs = gtp_attributes
};

s32 gtp_i2c_read(struct i2c_client *client, u8 *buf, s32 len)
{
	struct i2c_msg msgs[2];
	s32 ret = -1;
	s32 retries = 0;

	GTP_DEBUG_FUNC();

	msgs[0].flags = !I2C_M_RD;
	msgs[0].addr  = client->addr;
	msgs[0].len   = GTP_ADDR_LENGTH;
	msgs[0].buf   = &buf[0];

	msgs[1].flags = I2C_M_RD;
	msgs[1].addr  = client->addr;
	msgs[1].len   = len - GTP_ADDR_LENGTH;
	msgs[1].buf   = &buf[GTP_ADDR_LENGTH];

	while (retries < 3) {
		ret = i2c_transfer(client->adapter, msgs, 2);
		if (ret == 2)
			break;
		retries++;
	}
	if ((retries >= 3)) {
		if (gtp_gesture_wakeup) {
			/* reset chip would quit doze mode*/
			if (DOZE_ENABLED == doze_status) {
				return ret;
			}
		}
		GTP_ERROR("I2C Read: 0x%04X, %d bytes failed, errcode: %d! Process reset.", (((u16)(buf[0] << 8)) | buf[1]), len - 2, ret);
		{
			gtp_reset_guitar(client, 10);
		}
	}
	return ret;
}

s32 gtp_i2c_write(struct i2c_client *client, u8 *buf, s32 len)
{
	struct i2c_msg msg;
	s32 ret = -1;
	s32 retries = 0;

	GTP_DEBUG_FUNC();

	msg.flags = !I2C_M_RD;
	msg.addr  = client->addr;
	msg.len   = len;
	msg.buf   = buf;

	while (retries < 5) {
		ret = i2c_transfer(client->adapter, &msg, 1);
		if (ret == 1)
			break;
		retries++;
	}
	if ((retries >= 5)) {
		if (gtp_gesture_wakeup) {
			if (DOZE_ENABLED == doze_status) {
				return ret;
			}
		}
		GTP_ERROR("I2C Write: 0x%04X, %d bytes failed, errcode: %d! Process reset.", (((u16)(buf[0] << 8)) | buf[1]), len - 2, ret);
		{
			gtp_reset_guitar(client, 10);
		}
	}
	return ret;
}

s32 gtp_i2c_read_dbl_check(struct i2c_client *client, u16 addr, u8 *rxbuf, int len)
{
	u8 buf[16] = {0};
	u8 confirm_buf[16] = {0};
	u8 retry = 0;

	while (retry++ < 3) {
		memset(buf, 0xAA, 16);
		buf[0] = (u8)(addr >> 8);
		buf[1] = (u8)(addr & 0xFF);
		gtp_i2c_read(client, buf, len + 2);

		memset(confirm_buf, 0xAB, 16);
		confirm_buf[0] = (u8)(addr >> 8);
		confirm_buf[1] = (u8)(addr & 0xFF);
		gtp_i2c_read(client, confirm_buf, len + 2);

		if (!memcmp(buf, confirm_buf, len + 2)) {
			memcpy(rxbuf, confirm_buf + 2, len);
			return SUCCESS;
		}
	}
	GTP_ERROR("I2C read 0x%04X, %d bytes, double check failed!", addr, len);
	return FAIL;
}

s32 gtp_send_cfg(struct i2c_client *client)
{
	s32 ret = 2;

	s32 retry = 0;
	struct goodix_ts_data *ts = i2c_get_clientdata(client);

	if (ts->fixed_cfg) {
		GTP_INFO("Ic fixed config, no config sent!");
		return 0;
	} else if (ts->pnl_init_error) {
		GTP_INFO("Error occured in init_panel, no config sent");
		return 0;
	}

	GTP_INFO("Driver send config.");
	for (retry = 0; retry < 5; retry++) {
		ret = gtp_i2c_write(client, config, GTP_CONFIG_MAX_LENGTH + GTP_ADDR_LENGTH);
		if (ret > 0) {
			break;
		}
	}
	return ret;
}
void gtp_irq_disable(struct goodix_ts_data *ts)
{
	unsigned long irqflags;
	int ret;

	GTP_DEBUG_FUNC();

	dprintk(DEBUG_INT_INFO, "%s ---start!---\n", __func__);
	spin_lock_irqsave(&ts->irq_lock, irqflags);
	if (!ts->irq_is_disable) {
		ts->irq_is_disable = 1;
		ret = input_set_int_enable(&(config_info.input_type), 0);
		if (ret < 0)
			dprintk(DEBUG_OTHERS_INFO, "%s irq disable failed\n", goodix_ts_name);
	}
	spin_unlock_irqrestore(&ts->irq_lock, irqflags);
}

void gtp_irq_enable(struct goodix_ts_data *ts)
{
	unsigned long irqflags = 0;
	int ret;

	GTP_DEBUG_FUNC();

	spin_lock_irqsave(&ts->irq_lock, irqflags);
	if (ts->irq_is_disable) {
		ts->irq_is_disable = 0;
		ret = input_set_int_enable(&(config_info.input_type), 1);
		if (ret < 0)
			dprintk(DEBUG_OTHERS_INFO, "%s irq enable failed\n", goodix_ts_name);
	}
	spin_unlock_irqrestore(&ts->irq_lock, irqflags);
}

static void gtp_touch_down(struct goodix_ts_data *ts, s32 id, s32 x, s32 y, s32 w)
{
	dprintk(DEBUG_X_Y_INFO, "source data:ID:%d, X:%d, Y:%d, W:%d\n", id, x, y, w);
	if (1 == exchange_x_y_flag) {
		swap(x, y);
	}
	if (1 == revert_x_flag) {
		x = SCREEN_MAX_X - x;
	}
	if (1 == revert_y_flag) {
		y = SCREEN_MAX_Y - y;
	}
	dprintk(DEBUG_X_Y_INFO, "report data:ID:%d, X:%d, Y:%d, W:%d\n", id, x, y, w);

	input_report_key(ts->input_dev, BTN_TOUCH, 1);
	input_report_abs(ts->input_dev, ABS_MT_POSITION_X, x);
	input_report_abs(ts->input_dev, ABS_MT_POSITION_Y, y);
	input_report_abs(ts->input_dev, ABS_MT_TOUCH_MAJOR, w);
	input_report_abs(ts->input_dev, ABS_MT_WIDTH_MAJOR, w);
	input_report_abs(ts->input_dev, ABS_MT_TRACKING_ID, id);
	input_mt_sync(ts->input_dev);

	GTP_DEBUG("ID:%d, X:%d, Y:%d, W:%d", id, x, y, w);
}

static void gtp_touch_up(struct goodix_ts_data *ts, s32 id)
{
	input_report_key(ts->input_dev, BTN_TOUCH, 0);
}

static void goodix_ts_work_func(struct work_struct *work)
{
	u8  end_cmd[3] = {GTP_READ_COOR_ADDR >> 8, GTP_READ_COOR_ADDR & 0xFF, 0};
	u8  point_data[2 + 1 + 8 * GTP_MAX_TOUCH + 1] = {GTP_READ_COOR_ADDR >> 8, GTP_READ_COOR_ADDR & 0xFF};
	u8  touch_num = 0;
	u8  finger = 0;
	static u16 pre_touch;
	static u8 pre_key;
	u8  key_value = 0;
	u8 *coor_data = NULL;
	s32 input_x = 0;
	s32 input_y = 0;
	s32 input_w = 0;
	s32 id = 0;
	s32 i  = 0;
	s32 ret = -1;
	struct goodix_ts_data *ts = NULL;

	u8 doze_buf[3] = {0x81, 0x4B};

	GTP_DEBUG_FUNC();
	dprintk(DEBUG_X_Y_INFO, "===enter %s===\n", __func__);
	ts = container_of(work, struct goodix_ts_data, work);
	if (ts->enter_update) {
		return;
	}
	if (gtp_gesture_wakeup) {
		if (DOZE_ENABLED == doze_status) {
			ret = gtp_i2c_read(i2c_connect_client, doze_buf, 3);
			GTP_DEBUG("0x814B = 0x%02X", doze_buf[2]);
			if (ret > 0) {
				if ((doze_buf[2] == 'a') || (doze_buf[2] == 'b') || (doze_buf[2] == 'c') ||
				    (doze_buf[2] == 'd') || (doze_buf[2] == 'e') || (doze_buf[2] == 'g') ||
				    (doze_buf[2] == 'h') || (doze_buf[2] == 'm') || (doze_buf[2] == 'o') ||
				    (doze_buf[2] == 'q') || (doze_buf[2] == 's') || (doze_buf[2] == 'v') ||
				    (doze_buf[2] == 'w') || (doze_buf[2] == 'y') || (doze_buf[2] == 'z') ||
				    (doze_buf[2] == 0x5E) /* ^ */
				   ) {
					if (doze_buf[2] != 0x5E) {
						GTP_INFO("Wakeup by gesture(%c), light up the screen!", doze_buf[2]);
					} else {
						GTP_INFO("Wakeup by gesture(^), light up the screen!");
					}
					doze_status = DOZE_WAKEUP;
					input_report_key(ts->input_dev, KEY_POWER, 1);
					input_sync(ts->input_dev);
					input_report_key(ts->input_dev, KEY_POWER, 0);
					input_sync(ts->input_dev);
					switch (doze_buf[2]) {
					case 'e':
						input_report_key(ts->input_dev, ctp_key_list[0], 1);
						input_sync(ts->input_dev);
						input_report_key(ts->input_dev, ctp_key_list[0], 0);
						input_sync(ts->input_dev);
						break;
					case 'o':
						input_report_key(ts->input_dev, ctp_key_list[1], 1);
						input_sync(ts->input_dev);
						input_report_key(ts->input_dev, ctp_key_list[1], 0);
						input_sync(ts->input_dev);
						break;
					case 'w':
						input_report_key(ts->input_dev, ctp_key_list[3], 1);
						input_sync(ts->input_dev);
						input_report_key(ts->input_dev, ctp_key_list[3], 0);
						input_sync(ts->input_dev);
						break;
					case 'c':
						input_report_key(ts->input_dev, ctp_key_list[2], 1);
						input_sync(ts->input_dev);
						input_report_key(ts->input_dev, ctp_key_list[2], 0);
						input_sync(ts->input_dev);
						break;
					default:
						break;
					}
					// clear 0x814B
					doze_buf[2] = 0x00;
					gtp_i2c_write(i2c_connect_client, doze_buf, 3);
				} else if ((doze_buf[2] == 0xAA) || (doze_buf[2] == 0xBB) ||
					   (doze_buf[2] == 0xAB) || (doze_buf[2] == 0xBA)) {
					char *direction[4] = {"Right", "Down", "Up", "Left"};
					u8 type = ((doze_buf[2] & 0x0F) - 0x0A) + (((doze_buf[2] >> 4) & 0x0F) - 0x0A) * 2;

					GTP_INFO("%s slide to light up the screen!", direction[type]);
					doze_status = DOZE_WAKEUP;
					input_report_key(ts->input_dev, KEY_POWER, 1);
					input_sync(ts->input_dev);
					input_report_key(ts->input_dev, KEY_POWER, 0);
					input_sync(ts->input_dev);
					switch (type) {
					case 0:
						input_report_key(ts->input_dev, ctp_key_list[7], 1);
						input_sync(ts->input_dev);
						input_report_key(ts->input_dev, ctp_key_list[7], 0);
						input_sync(ts->input_dev);
						break;
					case 1:
						input_report_key(ts->input_dev, ctp_key_list[5], 1);
						input_sync(ts->input_dev);
						input_report_key(ts->input_dev, ctp_key_list[5], 0);
						input_sync(ts->input_dev);
						break;
					case 2:
						input_report_key(ts->input_dev, ctp_key_list[4], 1);
						input_sync(ts->input_dev);
						input_report_key(ts->input_dev, ctp_key_list[4], 0);
						input_sync(ts->input_dev);
						break;
					case 3:
						input_report_key(ts->input_dev, ctp_key_list[6], 1);
						input_sync(ts->input_dev);
						input_report_key(ts->input_dev, ctp_key_list[6], 0);
						input_sync(ts->input_dev);
						break;
					default:
						break;
					}
					// clear 0x814B
					doze_buf[2] = 0x00;
					gtp_i2c_write(i2c_connect_client, doze_buf, 3);
				} else if (0xCC == doze_buf[2]) {
					GTP_INFO("Double click to light up the screen!");
					doze_status = DOZE_WAKEUP;
					input_report_key(ts->input_dev, KEY_POWER, 1);
					input_sync(ts->input_dev);
					input_report_key(ts->input_dev, KEY_POWER, 0);
					input_sync(ts->input_dev);
					// clear 0x814B
					doze_buf[2] = 0x00;
					gtp_i2c_write(i2c_connect_client, doze_buf, 3);
				} else {
					// clear 0x814B
					doze_buf[2] = 0x00;
					gtp_i2c_write(i2c_connect_client, doze_buf, 3);
					gtp_enter_doze(ts);
				}
			}
			if (ts->use_irq) {
				gtp_irq_enable(ts);
			}
			return;
		}
	}

	ret = gtp_i2c_read(ts->client, point_data, 12);
	if (ret < 0) {
		GTP_ERROR("I2C transfer error. errno:%d\n ", ret);
		if (ts->use_irq) {
			gtp_irq_enable(ts);
		}
		return;
	}

	finger = point_data[GTP_ADDR_LENGTH];

	if (finger == 0x00) {
		if (ts->use_irq) {
			gtp_irq_enable(ts);
		}
		return;
	}

	if ((finger & 0x80) == 0) {
		goto exit_work_func;
	}

	touch_num = finger & 0x0f;
	if (touch_num > GTP_MAX_TOUCH) {
		goto exit_work_func;
	}

	if (touch_num > 1) {
		u8 buf[8 * GTP_MAX_TOUCH] = {(GTP_READ_COOR_ADDR + 10) >> 8, (GTP_READ_COOR_ADDR + 10) & 0xff};

		ret = gtp_i2c_read(ts->client, buf, 2 + 8 * (touch_num - 1));
		memcpy(&point_data[12], &buf[2], 8 * (touch_num - 1));
	}

	pre_key = key_value;

	GTP_DEBUG("pre_touch:%02x, finger:%02x.", pre_touch, finger);

	if (touch_num) {
		for (i = 0; i < touch_num; i++) {
			coor_data = &point_data[i * 8 + 3];

			id = coor_data[0] & 0x0F;
			input_x  = coor_data[1] | (coor_data[2] << 8);
			input_y  = coor_data[3] | (coor_data[4] << 8);
			input_w  = coor_data[5] | (coor_data[6] << 8);

			{
				gtp_touch_down(ts, id, input_x, input_y, input_w);
			}
		}
	} else if (pre_touch) {
		{
			GTP_DEBUG("Touch Release!");
			gtp_touch_up(ts, 0);
		}
	}

	if (!idle_data) {
		if ((tp_wakeup_status == TP_WAKEUP_TRIGGER) && (pre_touch > 0)) {
			tp_wakeup_status = TP_WAKEUP_CHECK;
			tp_wakeup_timecheck = jiffies
					      + msecs_to_jiffies(GT_LONGPRESS_TIME_MS);
		} else if (tp_wakeup_status == TP_WAKEUP_CHECK) {
			if (!time_after(jiffies, tp_wakeup_timecheck) && (pre_touch == 0)) {
				GTP_DEBUG("touch KEY_POWER");
				input_report_key(ts->input_dev, KEY_POWER, 1);
				input_sync(ts->input_dev);
				msleep(10);
				input_report_key(ts->input_dev, KEY_POWER, 0);
				input_sync(ts->input_dev);
				tp_wakeup_status = TP_WAKEUP_DEBOUNCE;
				tp_wakeup_timecheck = jiffies
						      + msecs_to_jiffies(GT_DEBOUNCE_TIME_MS);
			} else if (time_after(jiffies, tp_wakeup_timecheck)
				   && (pre_touch == 0)) {
				tp_wakeup_status = TP_WAKEUP_TRIGGER;
			} else {
				GTP_DEBUG("tp_wakeup_status %d", tp_wakeup_status);
			}
		} else if (tp_wakeup_status == TP_WAKEUP_DEBOUNCE) {
			if (time_after(jiffies, tp_wakeup_timecheck)) {
				tp_wakeup_status = TP_WAKEUP_INIT;
			}
		}
	}

	pre_touch = touch_num;

	{
		input_sync(ts->input_dev);
	}

exit_work_func:
	if (!ts->gtp_rawdiff_mode) {
		ret = gtp_i2c_write(ts->client, end_cmd, 3);
		if (ret < 0) {
			GTP_INFO("I2C write end_cmd error!");
		}
	}
	if (ts->use_irq) {
		gtp_irq_enable(ts);
	}
}

static enum hrtimer_restart goodix_ts_timer_handler(struct hrtimer *timer)
{
	struct goodix_ts_data *ts = container_of(timer, struct goodix_ts_data, timer);

	GTP_DEBUG_FUNC();

	queue_work(goodix_wq, &ts->work);
	hrtimer_start(&ts->timer, ktime_set(0, (GTP_POLL_TIME + 6) * 1000000), HRTIMER_MODE_REL);
	return HRTIMER_NORESTART;
}

static irqreturn_t goodix_ts_irq_handler(int irq, void *dev_id)
{
	struct goodix_ts_data *ts = dev_id;

	GTP_DEBUG_FUNC();

	gtp_irq_disable(ts);

	queue_work(goodix_wq, &ts->work);

	return IRQ_HANDLED;
}
void gtp_int_sync(s32 ms)
{
	gtp_set_int_value(0);
	msleep(ms);
	gtp_set_io_int();
}

void gtp_reset_guitar(struct i2c_client *client, s32 ms)
{
	GTP_DEBUG_FUNC();
	GTP_INFO("Guitar reset");
	__gpio_set_value(config_info.wakeup_gpio.gpio, 0); // begin select I2C slave addr
	msleep(ms);                         // T2: > 10ms
	// HIGH: 0x28/0x29, LOW: 0xBA/0xBB
	if (client->addr == 0x14)
		gtp_set_int_value(1);
	else
		gtp_set_int_value(0);

	msleep(2);                          // T3: > 100us
	__gpio_set_value(config_info.wakeup_gpio.gpio, 1);

	msleep(6);                          // T4: > 5ms

	gtp_int_sync(50);
}

static s8 gtp_enter_doze(struct goodix_ts_data *ts)
{
	s8 ret = -1;
	s8 retry = 0;
	u8 i2c_control_buf[3] = {(u8)(GTP_REG_SLEEP >> 8), (u8)GTP_REG_SLEEP, 8};

	GTP_DEBUG_FUNC();

	GTP_DEBUG("Entering gesture mode.");
	while (retry++ < 5) {
		i2c_control_buf[0] = 0x80;
		i2c_control_buf[1] = 0x46;
		ret = gtp_i2c_write(ts->client, i2c_control_buf, 3);
		if (ret < 0) {
			GTP_DEBUG("failed to set doze flag into 0x8046, %d", retry);
			continue;
		}
		i2c_control_buf[0] = 0x80;
		i2c_control_buf[1] = 0x40;
		ret = gtp_i2c_write(ts->client, i2c_control_buf, 3);
		if (ret > 0) {
			doze_status = DOZE_ENABLED;
			GTP_INFO("Gesture mode enabled.");
			return ret;
		}
		msleep(10);
	}
	GTP_ERROR("GTP send gesture cmd failed.");
	return ret;
}
static s8 gtp_enter_sleep(struct goodix_ts_data *ts)
{
	s8 ret = -1;
	s8 retry = 0;
	u8 i2c_control_buf[3] = {(u8)(GTP_REG_SLEEP >> 8), (u8)GTP_REG_SLEEP, 5};

	GTP_DEBUG_FUNC();

	gtp_set_int_value(0);
	msleep(5);

	while (retry++ < 5) {
		ret = gtp_i2c_write(ts->client, i2c_control_buf, 3);
		if (ret > 0) {
			GTP_INFO("GTP enter sleep!");

			return ret;
		}
		msleep(10);
	}
	GTP_ERROR("GTP send sleep cmd failed.");
	return ret;
}
static s8 gtp_wakeup_sleep(struct goodix_ts_data *ts)
{
	u8 retry = 0;
	s8 ret = -1;

	GTP_DEBUG_FUNC();

	if (gtp_power_ctrl_sleep)
		while (retry++ < 5) {
			gtp_reset_guitar(ts->client, 20);

			GTP_INFO("GTP wakeup sleep.");
			return 1;
		}
	else {
		while (retry++ < 10) {
			if (gtp_gesture_wakeup) {
				if (DOZE_WAKEUP != doze_status) {
					GTP_INFO("Powerkey wakeup.");
				} else {
					GTP_INFO("Gesture wakeup.");
				}
				doze_status = DOZE_DISABLED;
				gtp_irq_disable(ts);
				gtp_reset_guitar(ts->client, 10);
				gtp_irq_enable(ts);
			} else {
				gtp_set_int_value(1);
				msleep(5);
			}

			ret = gtp_i2c_test(ts->client);
			if (ret > 0) {
				GTP_INFO("GTP wakeup sleep.");

				if (!gtp_gesture_wakeup) {
					{
						gtp_int_sync(25);
					}
				}

				return ret;
			}
			gtp_reset_guitar(ts->client, 20);
		}
	}

	GTP_ERROR("GTP wakeup sleep failed.");
	return ret;
}

static s32 gtp_get_info(struct goodix_ts_data *ts)
{
	u8 opr_buf[6] = {0};
	s32 ret = 0;

	ts->abs_x_max = GTP_MAX_WIDTH;
	ts->abs_y_max = GTP_MAX_HEIGHT;
	ts->int_trigger_type = GTP_INT_TRIGGER;

	opr_buf[0] = (u8)((GTP_REG_CONFIG_DATA + 1) >> 8);
	opr_buf[1] = (u8)((GTP_REG_CONFIG_DATA + 1) & 0xFF);

	ret = gtp_i2c_read(ts->client, opr_buf, 6);
	if (ret < 0) {
		return FAIL;
	}

	ts->abs_x_max = (opr_buf[3] << 8) + opr_buf[2];
	ts->abs_y_max = (opr_buf[5] << 8) + opr_buf[4];

	opr_buf[0] = (u8)((GTP_REG_CONFIG_DATA + 6) >> 8);
	opr_buf[1] = (u8)((GTP_REG_CONFIG_DATA + 6) & 0xFF);

	ret = gtp_i2c_read(ts->client, opr_buf, 3);
	if (ret < 0) {
		return FAIL;
	}
	ts->int_trigger_type = opr_buf[2] & 0x03;

	GTP_INFO("X_MAX = %d, Y_MAX = %d, TRIGGER = 0x%02x",
		 ts->abs_x_max, ts->abs_y_max, ts->int_trigger_type);

	return SUCCESS;
}

static s32 gtp_init_panel(struct goodix_ts_data *ts)
{
	s32 ret = -1;

	s32 i = 0;
	u8 check_sum = 0;
	u8 opr_buf[16] = {0};
	u8 sensor_id = 0;

	u8 cfg_info_group1[] = CTP_CFG_GROUP1;
	u8 cfg_info_group2[] = CTP_CFG_GROUP2;
	u8 cfg_info_group3[] = CTP_CFG_GROUP3;
	u8 cfg_info_group4[] = CTP_CFG_GROUP4;
	u8 cfg_info_group5[] = CTP_CFG_GROUP5;
	u8 cfg_info_group6[] = CTP_CFG_GROUP6;
	u8 cfg_info_group7[] = CTP_CFG_GROUP7;
	u8 cfg_info_group8[] = CTP_CFG_GROUP8;
	u8 cfg_info_group9[] = CTP_CFG_GROUP9;

	u8 *send_cfg_buf[] = {cfg_info_group1, cfg_info_group2, cfg_info_group3,
			      cfg_info_group4, cfg_info_group5, cfg_info_group6,
			      cfg_info_group7, cfg_info_group8,
			      cfg_info_group9
			     };
	u8 cfg_info_len[] = { CFG_GROUP_LEN(cfg_info_group1),
			      CFG_GROUP_LEN(cfg_info_group2),
			      CFG_GROUP_LEN(cfg_info_group3),
			      CFG_GROUP_LEN(cfg_info_group4),
			      CFG_GROUP_LEN(cfg_info_group5),
			      CFG_GROUP_LEN(cfg_info_group6),
			      CFG_GROUP_LEN(cfg_info_group7),
			      CFG_GROUP_LEN(cfg_info_group8),
			      CFG_GROUP_LEN(cfg_info_group9)
			    };

	dprintk(DEBUG_INIT, "Config Groups Lengths: %d, %d, %d, %d, %d, %d, %d, %d\n",
		cfg_info_len[0], cfg_info_len[1], cfg_info_len[2], cfg_info_len[3],
		cfg_info_len[4], cfg_info_len[5], cfg_info_len[6], cfg_info_len[7]);

	{
		ret = gtp_i2c_read_dbl_check(ts->client, 0x41E4, opr_buf, 1);
		if (SUCCESS == ret) {
			if (opr_buf[0] != 0xBE) {
				ts->fw_error = 1;
				printk("Firmware error, no config sent!\n");
				return -1;
			}
		}
	}

	if ((!cfg_info_len[1]) && (!cfg_info_len[2]) &&
	    (!cfg_info_len[3]) && (!cfg_info_len[4]) &&
	    (!cfg_info_len[5]) && (!cfg_info_len[6]) &&
	    (!cfg_info_len[7])) {
		sensor_id = 0;
	} else {
		ret = gtp_i2c_read_dbl_check(ts->client, GTP_REG_SENSOR_ID, &sensor_id, 1);
		ret = SUCCESS;
		if (SUCCESS == ret) {
			if (sensor_id >= 0x08) {
				printk("Invalid sensor_id(0x%02X), No Config Sent!\n", sensor_id);
				ts->pnl_init_error = 1;
				return -1;
			}
		} else {
			printk("Failed to get sensor_id, No config sent!\n");
			ts->pnl_init_error = 1;
			return -1;
		}
		printk("[GT9XX] Sensor_ID: %d", sensor_id);
	}
	ts->gtp_cfg_len = cfg_info_len[sensor_id];
	printk("[GT9XX] CTP_CONFIG_GROUP%d used, config length: %d\n", sensor_id, ts->gtp_cfg_len);

	if (ts->gtp_cfg_len < GTP_CONFIG_MIN_LENGTH) {
		printk("[GT9XX] Config Group%d is INVALID CONFIG GROUP(Len: %d)! NO Config Sent! You need to check you header file CFG_GROUP section!\n", sensor_id, ts->gtp_cfg_len);
		ts->pnl_init_error = 1;
		return -1;
	}

	{
		ret = gtp_i2c_read_dbl_check(ts->client, GTP_REG_CONFIG_DATA, &opr_buf[0], 1);

		if (ret == SUCCESS) {
			printk("[GT9XX] CFG_GROUP%d Config Version: %d, 0x%02X; IC Config Version: %d, 0x%02X\n", sensor_id,
				send_cfg_buf[sensor_id][0], send_cfg_buf[sensor_id][0], opr_buf[0], opr_buf[0]);

			if (opr_buf[0] < 155) {
				grp_cfg_version = send_cfg_buf[sensor_id][0];       // backup group config version
				send_cfg_buf[sensor_id][0] = 0x00;
				ts->fixed_cfg = 0;
			} else {    // treated as fixed config, not send config
				printk("[GT9XX] Ic fixed config with config version(%d, 0x%02X)\n", opr_buf[0], opr_buf[0]);
				ts->fixed_cfg = 1;
				gtp_get_info(ts);
				return 0;
			}
		} else {
			printk("Failed to get ic config version!No config sent!\n");
			return -1;
		}
	}

	memset(&config[GTP_ADDR_LENGTH], 0, GTP_CONFIG_MAX_LENGTH);
	memcpy(&config[GTP_ADDR_LENGTH], send_cfg_buf[sensor_id], ts->gtp_cfg_len);

	config[RESOLUTION_LOC]     = (u8)GTP_MAX_WIDTH;
	config[RESOLUTION_LOC + 1] = (u8)(GTP_MAX_WIDTH >> 8);
	config[RESOLUTION_LOC + 2] = (u8)GTP_MAX_HEIGHT;
	config[RESOLUTION_LOC + 3] = (u8)(GTP_MAX_HEIGHT >> 8);

	if (GTP_INT_TRIGGER == 0) { //RISING
		config[TRIGGER_LOC] &= 0xfe;
	} else if (GTP_INT_TRIGGER == 1) { //FALLING
		config[TRIGGER_LOC] |= 0x01;
	}

	check_sum = 0;
	for (i = GTP_ADDR_LENGTH; i < ts->gtp_cfg_len; i++) {
		check_sum += config[i];
	}
	config[ts->gtp_cfg_len] = (~check_sum) + 1;

	if ((ts->abs_x_max == 0) && (ts->abs_y_max == 0)) {
		ts->abs_x_max = (config[RESOLUTION_LOC + 1] << 8) + config[RESOLUTION_LOC];
		ts->abs_y_max = (config[RESOLUTION_LOC + 3] << 8) + config[RESOLUTION_LOC + 2];
		ts->int_trigger_type = (config[TRIGGER_LOC]) & 0x03;
	}

	{
		ret = gtp_send_cfg(ts->client);
		if (ret < 0) {
			GTP_ERROR("Send config error.");
		}
		// set config version to CTP_CFG_GROUP, for resume to send config
		config[GTP_ADDR_LENGTH] = grp_cfg_version;
		check_sum = 0;
		for (i = GTP_ADDR_LENGTH; i < ts->gtp_cfg_len; i++) {
			check_sum += config[i];
		}
		config[ts->gtp_cfg_len] = (~check_sum) + 1;
		GTP_INFO("X_MAX: %d, Y_MAX: %d, TRIGGER: 0x%02x", ts->abs_x_max, ts->abs_y_max, ts->int_trigger_type);
	}

	msleep(10);
	return 0;
}

static ssize_t gt91xx_config_read_proc(struct file *file, char __user *page, size_t size, loff_t *ppos)
{
	char *ptr = page;
	char temp_data[GTP_CONFIG_MAX_LENGTH + 2] = {0x80, 0x47};
	int i;

	if (*ppos) {
		return 0;
	}
	ptr += sprintf(ptr, "==== GT9XX config init value====\n");

	for (i = 0 ; i < GTP_CONFIG_MAX_LENGTH ; i++) {
		ptr += sprintf(ptr, "0x%02X ", config[i + 2]);

		if (i % 8 == 7)
			ptr += sprintf(ptr, "\n");
	}

	ptr += sprintf(ptr, "\n");

	ptr += sprintf(ptr, "==== GT9XX config real value====\n");
	gtp_i2c_read(i2c_connect_client, temp_data, GTP_CONFIG_MAX_LENGTH + 2);
	for (i = 0 ; i < GTP_CONFIG_MAX_LENGTH ; i++) {
		ptr += sprintf(ptr, "0x%02X ", temp_data[i + 2]);

		if (i % 8 == 7)
			ptr += sprintf(ptr, "\n");
	}
	*ppos += ptr - page;
	return (ptr - page);
}

static ssize_t gt91xx_config_write_proc(struct file *filp, const char __user *buffer, size_t count, loff_t *off)
{
	s32 ret = 0;

	GTP_DEBUG("write count %u\n", count);

	if (count > GTP_CONFIG_MAX_LENGTH) {
		GTP_ERROR("size not match [%d:%u]\n", GTP_CONFIG_MAX_LENGTH, count);
		return -EFAULT;
	}

	if (copy_from_user(&config[2], buffer, count)) {
		GTP_ERROR("copy from user fail\n");
		return -EFAULT;
	}

	ret = gtp_send_cfg(i2c_connect_client);

	if (ret < 0) {
		GTP_ERROR("send config failed.");
	}

	return count;
}
s32 gtp_read_version(struct i2c_client *client, u16 *version)
{
	s32 ret = -1;
	u8 buf[8] = {GTP_REG_VERSION >> 8, GTP_REG_VERSION & 0xff};

	GTP_DEBUG_FUNC();

	ret = gtp_i2c_read(client, buf, sizeof(buf));
	if (ret < 0) {
		GTP_ERROR("GTP read version failed");
		return ret;
	}

	if (version) {
		*version = (buf[7] << 8) | buf[6];
	}
	if (buf[5] == 0x00) {
		GTP_INFO("IC Version: %c%c%c_%02x%02x", buf[2], buf[3], buf[4], buf[7], buf[6]);
	} else {
		GTP_INFO("IC Version: %c%c%c%c_%02x%02x", buf[2], buf[3], buf[4], buf[5], buf[7], buf[6]);
	}
	return ret;
}

static s8 gtp_i2c_test(struct i2c_client *client)
{
	u8 test[3] = {GTP_REG_CONFIG_DATA >> 8, GTP_REG_CONFIG_DATA & 0xff};
	u8 retry = 0;
	s8 ret = -1;

	GTP_DEBUG_FUNC();

	while (retry++ < 3) {
		ret = gtp_i2c_read(client, test, 3);
		if (ret > 0) {
			return ret;
		}
		GTP_ERROR("GTP i2c test failed time %d.", retry);
		msleep(10);
	}
	return ret;
}

static s8 gtp_request_irq(struct goodix_ts_data *ts)
{
	s32 ret = -1;

	gpio_direction_input(config_info.irq_gpio.gpio);	/* set input mode before irq */
	ret = input_request_int(&(config_info.input_type), goodix_ts_irq_handler, CTP_IRQ_MODE, ts);

	if (ret) {
		GTP_ERROR("Request IRQ failed!ERRNO:%d.", ret);
		gtp_set_int_value(0);

		hrtimer_init(&ts->timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
		ts->timer.function = goodix_ts_timer_handler;
		hrtimer_start(&ts->timer, ktime_set(1, 0), HRTIMER_MODE_REL);
		return -1;
	} else {
		gtp_irq_disable(ts);
		ts->use_irq = 1;
		return 0;
	}
}

static s8 gtp_request_input_dev(struct goodix_ts_data *ts)
{
	s8 ret = -1;
	s8 phys[32];
	u8 index = 0;

	GTP_DEBUG_FUNC();

	ts->input_dev = input_allocate_device();
	if (ts->input_dev == NULL) {
		GTP_ERROR("Failed to allocate input device.");
		return -ENOMEM;
	}

	ts->input_dev->evbit[0] = BIT_MASK(EV_SYN) | BIT_MASK(EV_KEY) | BIT_MASK(EV_ABS) ;
	ts->input_dev->keybit[BIT_WORD(BTN_TOUCH)] = BIT_MASK(BTN_TOUCH);
	__set_bit(INPUT_PROP_DIRECT, ts->input_dev->propbit);

	input_set_capability(ts->input_dev, EV_KEY, KEY_POWER);
	for (index = 0; index < KEY_NUM; index++) {
		input_set_capability(ts->input_dev, EV_KEY, ctp_key_list[index]);
	}

	if (1 == exchange_x_y_flag)
		swap(ts->abs_x_max, ts->abs_y_max);

	input_set_abs_params(ts->input_dev, ABS_MT_POSITION_X, 0, ts->abs_x_max, 0, 0);
	input_set_abs_params(ts->input_dev, ABS_MT_POSITION_Y, 0, ts->abs_y_max, 0, 0);
	input_set_abs_params(ts->input_dev, ABS_MT_WIDTH_MAJOR, 0, 255, 0, 0);
	input_set_abs_params(ts->input_dev, ABS_MT_TOUCH_MAJOR, 0, 255, 0, 0);
	input_set_abs_params(ts->input_dev, ABS_MT_TRACKING_ID, 0, 255, 0, 0);

	sprintf(phys, "input/ts");
	ts->input_dev->name = CTP_NAME;
	ts->input_dev->phys = phys;
	ts->input_dev->id.bustype = BUS_I2C;
	ts->input_dev->id.vendor = 0xDEAD;
	ts->input_dev->id.product = 0xBEEF;
	ts->input_dev->id.version = 10427;

	ret = input_register_device(ts->input_dev);
	if (ret) {
		GTP_ERROR("Register %s input device failed", ts->input_dev->name);
		return -ENODEV;
	}
	ret = sysfs_create_group(&ts->input_dev->dev.kobj, &gtp_attribute_group);
	if (ret) {
		GTP_ERROR("create sys failed\n");
	}

	return 0;
}

static int goodix_ts_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
	s32 ret = -1;
	struct goodix_ts_data *ts;
	u16 version_info;

	//do NOT remove these logs
	dprintk(DEBUG_INIT, "GTP Driver Version: %s", GTP_DRIVER_VERSION);
	dprintk(DEBUG_INIT, "GTP I2C Address: 0x%02x", client->addr);
	config_info.probed = 0;

	i2c_connect_client = client;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C)) {
		printk("I2C check functionality failed.\n");
		return -ENODEV;
	}
	if (config_info.dev == NULL)
		config_info.dev = &client->dev;

	if (!gUseDetect && startup()) {
		printk("can not startup device!\n");
		goto fail;
	}
	ts = kzalloc(sizeof(*ts), GFP_KERNEL);
	if (ts == NULL) {
		printk("Alloc GFP_KERNEL memory failed.\n");
		goto fail;
	}

	memset(ts, 0, sizeof(*ts));
	INIT_WORK(&ts->work, goodix_ts_work_func);
	ts->client = client;
	spin_lock_init(&ts->irq_lock);          // 2.6.39 later
	i2c_set_clientdata(client, ts);

	ts->gtp_rawdiff_mode = 0;
	ts->gtp_is_suspend = 0;

	ret = gtp_i2c_test(client);
	if (ret < 0) {
		printk("I2C communication ERROR!");
		goto fail;
	}
	ret = gtp_read_version(client, &version_info);
	if (ret < 0) {
		printk("Read version failed.");
	}

	ret = gtp_init_panel(ts);
	if (ret < 0) {
		printk("GTP init panel failed.");
	}

	// Create proc file system
	gt91xx_config_proc = proc_create(GT91XX_CONFIG_PROC_FILE, 0666, NULL, &config_proc_ops);
	if (gt91xx_config_proc == NULL) {
		GTP_ERROR("create_proc_entry %s failed\n", GT91XX_CONFIG_PROC_FILE);
	} else {
		GTP_INFO("create proc entry %s success", GT91XX_CONFIG_PROC_FILE);
	}

	ret = gtp_request_input_dev(ts);
	if (ret < 0) {
		GTP_ERROR("GTP request input dev failed");
	}

	ret = gtp_request_irq(ts);
	if (ret < 0) {
		GTP_INFO("GTP works in polling mode.");
	} else {
		GTP_INFO("GTP works in interrupt mode.");
	}

	if (ts->use_irq) {
		gtp_irq_enable(ts);
	}

	init_wr_node(client);

	pm_runtime_set_active(&client->dev);
	pm_runtime_get(&client->dev);
	pm_runtime_enable(&client->dev);
	config_info.probed = 1;

	idle_data = 1;
	tp_wakeup_status = TP_WAKEUP_INIT;

	return 0;

fail:
	input_set_power_enable(&(config_info.input_type), 0);
	input_sensor_free(&(config_info.input_type));
	return -1;
}

static int goodix_ts_remove(struct i2c_client *client)
{
	struct goodix_ts_data *ts = i2c_get_clientdata(client);

	GTP_DEBUG_FUNC();

	uninit_wr_node();

	pm_runtime_disable(&client->dev);
	pm_runtime_set_suspended(&client->dev);
	remove_proc_entry(GT91XX_CONFIG_PROC_FILE, NULL);
	sysfs_remove_group(&ts->input_dev->dev.kobj, &gtp_attribute_group);

	if (ts) {
		if (ts->use_irq) {
			gtp_set_int_value(0);
			input_free_int(&(config_info.input_type), ts);
		} else {
			hrtimer_cancel(&ts->timer);
		}
	} else {
		printk("error!!! ts is null!\n");
		return -1;
	}

	GTP_INFO("GTP driver removing...");
	i2c_set_clientdata(client, NULL);
	input_unregister_device(ts->input_dev);
	kfree(ts);

	return 0;
}

static void goodix_ts_suspend(struct goodix_ts_data *ts)
{
	s8 ret = -1;

	GTP_DEBUG_FUNC();
	GTP_INFO("System suspend.");

	ts->gtp_is_suspend = 1;
	g_suspend_flag = 1;
	dprintk(DEBUG_INIT, "%s g_suspend_flag=%d\n", __func__, g_suspend_flag);

	if (gtp_gesture_wakeup)
		ret = gtp_enter_doze(ts);
	else {
		if (ts->use_irq) {
			gtp_irq_disable(ts);
		} else {
			hrtimer_cancel(&ts->timer);
		}
		ret = gtp_enter_sleep(ts);
	}
	if (ret < 0) {
		GTP_ERROR("GTP suspend failed.");
	}
	/* to avoid waking up while not sleeping
		delay 48 + 10ms to ensure reliability */
	msleep(58);

	if (!gtp_gesture_wakeup) {
		printk("ctp power off suspend!!!\n");
		input_set_power_enable(&(config_info.input_type), 0);
		__gpio_set_value(config_info.wakeup_gpio.gpio, 0);
	}
}

static void normal_suspend(struct goodix_ts_data *ts)
{
	ts->gtp_is_suspend = 1;
	g_suspend_flag = 1;

	if (ts->use_irq)
		gtp_irq_disable(ts);
}

static void goodix_ts_resume(struct goodix_ts_data *ts)
{
	s8 ret = -1;
	GTP_DEBUG_FUNC();

	dprintk(DEBUG_SUSPEND, "System resume\n");
	if (!gtp_gesture_wakeup) {
		__gpio_set_value(config_info.wakeup_gpio.gpio, 1);
		dprintk(DEBUG_INIT, "ctp power on in goodix_ts_resume!!!\n");
		input_set_power_enable(&(config_info.input_type), 1);
		msleep(10);
	}

	ret = gtp_wakeup_sleep(ts);
	if (gtp_gesture_wakeup)
		doze_status = DOZE_DISABLED;

	if (ret < 0) {
		dprintk(DEBUG_INIT, "GTP later resume failed.");
	}
	{
		gtp_send_cfg(ts->client);
	}
	printk("ts->use_irq=%d", ts->use_irq);
	if (ts->use_irq) {
		gtp_irq_enable(ts);
	} else {
		hrtimer_start(&ts->timer, ktime_set(1, 0), HRTIMER_MODE_REL);
	}

	ts->gtp_is_suspend = 0;
	g_suspend_flag = 0;
	dprintk(DEBUG_INIT, "%s g_suspend_flag=%d\n", __func__, g_suspend_flag);
}

static void normal_resume(struct goodix_ts_data *ts)
{
	ts->gtp_is_suspend = 0;
	g_suspend_flag = 0;

	if (ts->use_irq)
		gtp_irq_enable(ts);
}

static int gtp_pm_suspend(struct device *dev)
{
	struct goodix_ts_data *ts = dev_get_drvdata(dev);
	dprintk(DEBUG_SUSPEND, "CONFIG_PM:enter gtp_pm_suspend. \n");
	if (pm_runtime_suspended(dev))
		return 0;

	if (ts) {
		if (gtp_normal_wakeup)
			normal_suspend(ts);
		else
			goodix_ts_suspend(ts);
	}

	return 0;
}
static int gtp_pm_resume(struct device *dev)
{
	struct goodix_ts_data *ts = dev_get_drvdata(dev);
	dprintk(DEBUG_SUSPEND, "CONFIG_PM:enter laterresume: goodix_ts_resume. \n");
	if (pm_runtime_suspended(dev))
		return 0;

	if (ts) {
		if (gtp_normal_wakeup)
			normal_resume(ts);
		else
			goodix_ts_resume(ts);
	}

	return 0;
}

static struct dev_pm_ops gtp_pm_ops = {
	.suspend = gtp_pm_suspend,
	.resume  = gtp_pm_resume,
};

static const struct i2c_device_id goodix_ts_id[] = {
	{ CTP_NAME, 0 },
	{ }
};

static const struct of_device_id goodix_of_match[] = {
	{.compatible = "allwinner,goodix"},
	{},
};

static struct i2c_driver goodix_ts_driver = {
	.class		  = I2C_CLASS_HWMON,
	.probe	  = goodix_ts_probe,
	.remove	 = goodix_ts_remove,
	.id_table   = goodix_ts_id,
	.driver = {
		.of_match_table = goodix_of_match,
		.name   = CTP_NAME,
		.owner	= THIS_MODULE,
		.pm		  = &gtp_pm_ops,
	},
	.address_list	= normal_i2c,
};

static int ctp_get_system_config(void)
{
	ctp_print_info(config_info, DEBUG_INIT);
	twi_id = config_info.twi_id;
	screen_max_x = config_info.screen_max_x;
	screen_max_y = config_info.screen_max_y;
	revert_x_flag = config_info.revert_x_flag;
	revert_y_flag = config_info.revert_y_flag;
	exchange_x_y_flag = config_info.exchange_x_y_flag;
	if ((screen_max_x == 0) || (screen_max_y == 0)) {
		printk("%s:read config error!\n", __func__);
		return 0;
	}
	return 1;
}

static int startup(void)
{
	s32 ret = -1;

	dprintk(DEBUG_INIT, "GTP driver init\n");
	if (!input_sensor_startup(&(config_info.input_type))) {
		ret = input_sensor_init(&(config_info.input_type));
		if (ret != 0) {
			pr_err("%s:ctp_ops.input_sensor_init err.\n", __func__);
			return -1;
		}
		input_set_power_enable(&(config_info.input_type), 1);
	} else {
		pr_err("%s: input_ctp_startup err.\n", __func__);
		return -1;
	}
	if (config_info.ctp_used == 0) {
		printk("*** ctp_used set to 0 !\n");
		printk("*** if use ctp,please put the sys_config.fex ctp_used set to 1. \n");
		return -1;
	}

	gtp_normal_wakeup = 1;
	if (config_info.ctp_gesture_wakeup == 1) {
		gtp_gesture_wakeup = 1;
		dprintk(DEBUG_INIT, "GTP driver gesture wakeup is used!\n");
	}

	if (!gtp_gesture_wakeup)
		gtp_power_ctrl_sleep = 1;

	if (!ctp_get_system_config()) {
		printk("%s:read config fail!\n", __func__);
		return -1;
	}
	sunxi_gpio_to_name(CTP_IRQ_NUMBER, irq_pin_name);
	gpio_direction_output(config_info.irq_gpio.gpio, 0);
	gpio_direction_output(config_info.wakeup_gpio.gpio, 0);
	gtp_reset_guitar(i2c_connect_client, 10);
	return 0;
}

static int goodix_ts_init(void)
{
	struct device_node *np = NULL;
	char *p = NULL;

	np = of_find_node_by_name(NULL, "ctp");
	if (np && np->parent) {
		p = (char *) np->parent->name;
		if (strncmp(p, "twi", 3) != 0) {
			gUseDetect = 1;
			if (startup() != 0)
				return 0;
			goodix_ts_driver.detect = ctp_detect;
		}
	}
	goodix_wq = create_singlethread_workqueue("goodix_wq");
	if (!goodix_wq) {
		GTP_ERROR("Creat workqueue failed.");
		return -ENOMEM;
	}

	i2c_add_driver(&goodix_ts_driver);
	if (config_info.probed)
		return 0;
	else {
		i2c_del_driver(&goodix_ts_driver);
		return -1;
	}
}

static void __exit goodix_ts_exit(void)
{
	dprintk(DEBUG_INIT, "GTP driver exited.");
	i2c_del_driver(&goodix_ts_driver);
	if (goodix_wq) {
		destroy_workqueue(goodix_wq);
	}
	input_set_power_enable(&(config_info.input_type), 0);
	input_sensor_free(&(config_info.input_type));
}

late_initcall(goodix_ts_init);
module_exit(goodix_ts_exit);

MODULE_DESCRIPTION("GTP Series Driver");
MODULE_LICENSE("GPL");
MODULE_VERSION("2.2.0");
