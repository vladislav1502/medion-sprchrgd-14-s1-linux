/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef NM14_PM_H
#define NM14_PM_H

/* Register offsets aligned with Qualcomm Hamoa EC I2C protocol. */
#define NM14_FW 0x0e
#define NM14_THERMAL 0x42
#define NM14_STANDBY 0x23

struct nm14_state {
	bool armed;
	bool persistent;
	bool pending;
};

static int nm14_identify(struct i2c_client *c)
{
	static const u8 fw[] = { 3, 0, 0, 1 };
	static const u8 legacy[] = { 0, 0, 0 };
	u8 data[4];
	int n;

	n = i2c_smbus_read_i2c_block_data(c, NM14_FW, sizeof(fw), data);
	if (n < 0)
		return n;
	if (n != sizeof(fw) || memcmp(data, fw, sizeof(fw)))
		return -ENODEV;

	/* Verify expected thermal register signature without altering fan or IRQ state. */
	n = i2c_smbus_read_i2c_block_data(c, NM14_THERMAL, sizeof(legacy), data);
	if (n < 0)
		return n;
	if (n != sizeof(legacy) || memcmp(data, legacy, sizeof(legacy)))
		return -ENODEV;
	return 0;
}

/* NM14QX4 BIOS 1.03, PEP0._DSM functions 7/8 -> I2C6._DSM FF02.
 * The ACPI AML uses up to five tries, waiting 50 ms on a failed transfer.
 * SMBus byte-data sends the field offset + payload while the parent I2C
 * adapter is still awake during normal system suspend/resume callbacks.
 */
static int nm14_send(struct i2c_client *c, u8 value)
{
	int ret, attempt;

	for (attempt = 0; attempt < 5; attempt++) {
		ret = i2c_smbus_write_byte_data(c, NM14_STANDBY, value);
		if (!ret)
			return 0;
		msleep(50);
	}
	return ret;
}

static int nm14_leave(struct i2c_client *c, struct nm14_state *s)
{
	int ret;

	if (!s->pending)
		return 0;
	ret = nm14_send(c, 0);
	if (!ret)
		s->pending = false;
	return ret;
}

static int nm14_enter(struct i2c_client *c, struct nm14_state *s, bool s2idle)
{
	int ret;

	if (s->pending)
		return -EBUSY;
	if (!s->armed || !s2idle)
		return 0;
	if (!s->persistent)
		s->armed = false;
	s->pending = true;
	ret = nm14_send(c, 1);
	/* A failed suspend callback need not receive a matching resume. */
	if (ret && nm14_leave(c, s))
		return -EIO;
	return ret;
}
#endif
