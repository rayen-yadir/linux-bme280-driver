#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/i2c.h>
#include <linux/of_device.h>
#include <linux/sysfs.h>
#include <linux/kobject.h>
#include <linux/delay.h>

#define DRIVER_NAME "bme280_driver"

#define BME280_REG_ID          0xD0
#define BME280_REG_RESET       0xE0
#define BME280_REG_CTRL_HUM    0xF2
#define BME280_REG_CTRL_MEAS   0xF4
#define BME280_REG_CONFIG      0xF5
#define BME280_REG_TEMP_MSB    0xFA
#define BME280_REG_PRESS_MSB   0xF7
#define BME280_REG_HUM_MSB     0xFD
#define BME280_REG_CALIB_START 0x88

struct bme280_data {
    struct i2c_client *client;
    struct kobject *kobj;
    s32 dig_T1, dig_T2, dig_T3;
    s32 t_fine;
};

static struct bme280_data *bme_data;

static int bme280_read_reg(struct i2c_client *client, u8 reg, u8 *val)
{
    int ret;
    ret = i2c_smbus_read_byte_data(client, reg);
    if (ret < 0)
        return ret;
    *val = (u8)ret;
    return 0;
}

static int bme280_write_reg(struct i2c_client *client, u8 reg, u8 val)
{
    return i2c_smbus_write_byte_data(client, reg, val);
}

static int bme280_read_calibration(struct i2c_client *client)
{
    u8 buf[6];
    int i;

    for (i = 0; i < 6; i++) {
        int ret = i2c_smbus_read_byte_data(client, BME280_REG_CALIB_START + i);
        if (ret < 0)
            return ret;
        buf[i] = (u8)ret;
    }

    bme_data->dig_T1 = (buf[1] << 8) | buf[0];
    bme_data->dig_T2 = (s16)((buf[3] << 8) | buf[2]);
    bme_data->dig_T3 = (s16)((buf[5] << 8) | buf[4]);

    return 0;
}

static int bme280_read_temperature(int *temp_celsius_x100)
{
    struct i2c_client *client = bme_data->client;
    u8 buf[3];
    s32 adc_T, var1, var2, T;
    int i;

    for (i = 0; i < 3; i++) {
        int ret = i2c_smbus_read_byte_data(client, BME280_REG_TEMP_MSB + i);
        if (ret < 0)
            return ret;
        buf[i] = (u8)ret;
    }

    adc_T = (buf[0] << 12) | (buf[1] << 4) | (buf[2] >> 4);

    var1 = ((((adc_T >> 3) - (bme_data->dig_T1 << 1))) *
            (bme_data->dig_T2)) >> 11;

    var2 = (((((adc_T >> 4) - (bme_data->dig_T1)) *
              ((adc_T >> 4) - (bme_data->dig_T1))) >> 12) *
            (bme_data->dig_T3)) >> 14;

    bme_data->t_fine = var1 + var2;
    T = (bme_data->t_fine * 5 + 128) >> 8;

    *temp_celsius_x100 = T;
    return 0;
}

static ssize_t temperature_show(struct kobject *kobj,
                                 struct kobj_attribute *attr,
                                 char *buf)
{
    int temp;
    int ret = bme280_read_temperature(&temp);
    if (ret < 0)
        return ret;
    return sprintf(buf, "%d.%02d\n", temp / 100, abs(temp % 100));
}

static struct kobj_attribute temperature_attr =
    __ATTR(temperature, 0444, temperature_show, NULL);

static struct attribute *bme280_attrs[] = {
    &temperature_attr.attr,
    NULL,
};

static struct attribute_group bme280_attr_group = {
    .attrs = bme280_attrs,
};

static int bme280_probe(struct i2c_client *client)
{
    int ret;
    u8 chip_id;

    pr_info("%s: probe démarré, adresse I2C 0x%02x\n",
            DRIVER_NAME, client->addr);

    ret = bme280_read_reg(client, BME280_REG_ID, &chip_id);
    if (ret < 0) {
        pr_err("%s: échec lecture chip ID\n", DRIVER_NAME);
        return ret;
    }

    if (chip_id != 0x60) {
        pr_err("%s: chip ID inattendu 0x%02x (attendu 0x60)\n",
               DRIVER_NAME, chip_id);
        return -ENODEV;
    }

    bme_data = devm_kzalloc(&client->dev, sizeof(*bme_data), GFP_KERNEL);
    if (!bme_data)
        return -ENOMEM;

    bme_data->client = client;

    ret = bme280_read_calibration(client);
    if (ret < 0)
        return ret;

    bme280_write_reg(client, BME280_REG_CTRL_MEAS, 0x27);
    bme280_write_reg(client, BME280_REG_CONFIG, 0x00);

    bme_data->kobj = kobject_create_and_add("bme280", kernel_kobj);
    if (!bme_data->kobj)
        return -ENOMEM;

    ret = sysfs_create_group(bme_data->kobj, &bme280_attr_group);
    if (ret) {
        kobject_put(bme_data->kobj);
        return ret;
    }

    pr_info("%s: capteur BME280 initialisé avec succès\n", DRIVER_NAME);
    return 0;
}

static void bme280_remove(struct i2c_client *client)
{
    if (bme_data && bme_data->kobj) {
        sysfs_remove_group(bme_data->kobj, &bme280_attr_group);
        kobject_put(bme_data->kobj);
    }
    pr_info("%s: module retiré\n", DRIVER_NAME);
}

static const struct of_device_id bme280_of_match[] = {
    { .compatible = "bosch,bme280" },
    { }
};
MODULE_DEVICE_TABLE(of, bme280_of_match);

static const struct i2c_device_id bme280_id[] = {
    { "bme280", 0 },
    { }
};
MODULE_DEVICE_TABLE(i2c, bme280_id);

static struct i2c_driver bme280_driver = {
    .driver = {
        .name = DRIVER_NAME,
        .of_match_table = bme280_of_match,
    },
    .probe = bme280_probe,
    .remove = bme280_remove,
    .id_table = bme280_id,
};

module_i2c_driver(bme280_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Rayen");
MODULE_DESCRIPTION("Driver kernel pour capteur BME280 via I2C avec interface sysfs");
MODULE_VERSION("1.0");