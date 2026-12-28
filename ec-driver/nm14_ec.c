// SPDX-License-Identifier: GPL-2.0-only
/* Embedded Controller s2idle standby notification driver for mainboard NM14QX4. */
#include <linux/delay.h>
#include <linux/dmi.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/pm_runtime.h>
#include <linux/suspend.h>
#include "nm14_pm.h"

#define NM14_BUS "/soc@0/geniqup@bc0000/i2c@b94000"
#define NM14_NAME "nm14-ec-trial"
static struct i2c_client *registered;
static bool trial = true;
module_param(trial, bool, 0444);
MODULE_PARM_DESC(trial, "Enable s2idle EC notifications (default: true; pass 0 for read-only probe)");
static bool persistent = true;
module_param(persistent, bool, 0644);
MODULE_PARM_DESC(persistent, "Keep EC standby armed across all s2idle cycles (default: true)");

static int nm14_probe(struct i2c_client *c)
{
	struct nm14_state *s;
	int ret;
	struct device_node *node = of_find_node_by_path(NM14_BUS);
	bool matched = node && node == c->adapter->dev.of_node;

	of_node_put(node);
	if (!matched || c->addr != 0x76 || c->flags)
		return -ENODEV;
	if (!i2c_check_functionality(c->adapter, I2C_FUNC_SMBUS_READ_I2C_BLOCK |
						 I2C_FUNC_SMBUS_WRITE_BYTE_DATA))
		return -EOPNOTSUPP;
	ret = nm14_identify(c);
	if (ret)
		return dev_err_probe(&c->dev, ret, "EC identity check failed\n");
	s = devm_kzalloc(&c->dev, sizeof(*s), GFP_KERNEL);
	if (!s)
		return -ENOMEM;
	s->armed = trial;
	s->persistent = trial && persistent;
	i2c_set_clientdata(c, s);
	dev_info(&c->dev, "NM14 EC 1.1.0, s2idle %s (persistent=%d)\n",
		 trial ? "armed" : "disabled", s->persistent);
	return 0;
}

static int nm14_suspend(struct device *dev)
{
	struct i2c_client *c = to_i2c_client(dev);
	struct nm14_state *s = i2c_get_clientdata(c);
	int ret;

	ret = nm14_enter(c, s, pm_suspend_target_state == PM_SUSPEND_TO_IDLE);
	if (ret || s->pending)
		dev_info(dev, "EC standby entry status %d, exit needed %d\n",
			 ret, s->pending);
	return ret;
}

static int nm14_resume(struct device *dev)
{
	struct i2c_client *c = to_i2c_client(dev);
	struct nm14_state *s = i2c_get_clientdata(c);
	int ret;

	if (!s->pending)
		return 0;
	ret = nm14_leave(c, s);
	dev_info(dev, "EC standby exit status %d\n", ret);
	return ret;
}

static void nm14_remove(struct i2c_client *c)
{
	if (nm14_resume(&c->dev))
		dev_err(&c->dev, "EC exit unsuccessful\n");
}

static const struct dev_pm_ops nm14_ops = {
	.suspend = nm14_suspend,
	.resume = nm14_resume,
};
static const struct i2c_device_id nm14_ids[] = {
	{ NM14_NAME, 0 }, {}
};
static struct i2c_driver nm14_driver = {
	.driver = {
		.name = NM14_NAME,
		.pm = &nm14_ops,
		.suppress_bind_attrs = true,
	},
	.id_table = nm14_ids,
	.probe = nm14_probe,
	.remove = nm14_remove,
	.shutdown = nm14_remove,
};

static int __init nm14_init(void)
{
	struct i2c_board_info info = { I2C_BOARD_INFO(NM14_NAME, 0x76) };
	struct device_node *node;
	struct i2c_adapter *adap;
	int ret;

	if (!dmi_match(DMI_BOARD_VENDOR, "MEDION") ||
	    !dmi_match(DMI_BOARD_NAME, "NM14QX4") ||
	    !dmi_match(DMI_BIOS_VERSION, "1.03") ||
	    !of_device_is_compatible(of_root, "medion,sprchrgd14s1"))
		return -ENODEV;
	node = of_find_node_by_path(NM14_BUS);
	if (!node)
		return -ENODEV;
	adap = of_get_i2c_adapter_by_node(node);
	of_node_put(node);
	if (!adap)
		return -ENODEV;
	ret = i2c_add_driver(&nm14_driver);
	if (ret)
		goto put;
	registered = i2c_new_client_device(adap, &info);
	if (IS_ERR(registered)) {
		ret = PTR_ERR(registered);
	} else {
		device_lock(&registered->dev);
		if (!device_is_bound(&registered->dev) ||
		    registered->dev.driver != &nm14_driver.driver)
			ret = -ENODEV;
		device_unlock(&registered->dev);
		if (ret)
			i2c_unregister_device(registered);
	}
	if (ret)
		i2c_del_driver(&nm14_driver);
put:
	i2c_put_adapter(adap);
	return ret;
}
module_init(nm14_init);

static void __exit nm14_exit(void)
{
	i2c_unregister_device(registered);
	i2c_del_driver(&nm14_driver);
}
module_exit(nm14_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("NM14QX4 Embedded Controller s2idle standby driver");
