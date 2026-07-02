#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/sysfs.h>
#include <linux/kobject.h>
#include <linux/random.h>

#define DRIVER_NAME "bme280_driver"

/*
 * Driver simulé BME280 — pas besoin de capteur physique
 * Génère une température réaliste qui varie légèrement
 * entre 20.00°C et 30.00°C à chaque lecture
 */

static struct kobject *bme280_kobj;

/* Température de base simulée : 25.00°C */
static int base_temp_x100 = 2500;

/*
 * Appelé quand l'utilisateur fait :
 * cat /sys/kernel/bme280/temperature
 */
static ssize_t temperature_show(struct kobject *kobj,
                                 struct kobj_attribute *attr,
                                 char *buf)
{
    int variation;
    int temp;

    /*
     * Génère une variation aléatoire entre -50 et +50
     * (soit -0.50°C et +0.50°C)
     * pour simuler les légères variations d'un vrai capteur
     */
    get_random_bytes(&variation, sizeof(variation));
    variation = (variation % 101) - 50; /* -50 à +50 */

    temp = base_temp_x100 + variation;

    /* Clamp entre 20.00 et 30.00 pour rester réaliste */
    if (temp < 2000) temp = 2000;
    if (temp > 3000) temp = 3000;

    pr_info("%s: lecture température simulée : %d.%02d°C\n",
            DRIVER_NAME, temp / 100, abs(temp % 100));

    /* Format affiché : "25.34" */
    return sprintf(buf, "%d.%02d\n", temp / 100, abs(temp % 100));
}

/*
 * Permet d'écrire une température de base via sysfs :
 * echo 2234 > /sys/kernel/bme280/temperature
 * (fixe la base à 22.34°C)
 */
static ssize_t temperature_store(struct kobject *kobj,
                                  struct kobj_attribute *attr,
                                  const char *buf, size_t count)
{
    int val;
    if (kstrtoint(buf, 10, &val) == 0) {
        base_temp_x100 = val;
        pr_info("%s: température de base fixée à %d.%02d°C\n",
                DRIVER_NAME, val / 100, abs(val % 100));
    }
    return count;
}

/* 0644 = lecture pour tous, écriture pour root */
static struct kobj_attribute temperature_attr =
    __ATTR(temperature, 0644, temperature_show, temperature_store);

static struct attribute *bme280_attrs[] = {
    &temperature_attr.attr,
    NULL,
};

static struct attribute_group bme280_attr_group = {
    .attrs = bme280_attrs,
};

static int __init bme280_init(void)
{
    int ret;

    pr_info("%s: chargement du driver simulé BME280\n", DRIVER_NAME);

    /* Crée /sys/kernel/bme280/ */
    bme280_kobj = kobject_create_and_add("bme280", kernel_kobj);
    if (!bme280_kobj) {
        pr_err("%s: échec création kobject\n", DRIVER_NAME);
        return -ENOMEM;
    }

    /* Crée /sys/kernel/bme280/temperature */
    ret = sysfs_create_group(bme280_kobj, &bme280_attr_group);
    if (ret) {
        pr_err("%s: échec création sysfs group\n", DRIVER_NAME);
        kobject_put(bme280_kobj);
        return ret;
    }

    pr_info("%s: driver initialisé — lire /sys/kernel/bme280/temperature\n",
            DRIVER_NAME);
    pr_info("%s: température simulée autour de %d.%02d°C\n",
            DRIVER_NAME, base_temp_x100 / 100, abs(base_temp_x100 % 100));

    return 0;
}

static void __exit bme280_exit(void)
{
    sysfs_remove_group(bme280_kobj, &bme280_attr_group);
    kobject_put(bme280_kobj);
    pr_info("%s: module retiré\n", DRIVER_NAME);
}

module_init(bme280_init);
module_exit(bme280_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Rayen Yadir");
MODULE_DESCRIPTION("Driver simulé BME280 avec interface sysfs — sans capteur physique");
MODULE_VERSION("1.0");
