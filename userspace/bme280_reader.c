#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <syslog.h>

#define SYSFS_PATH "/sys/kernel/bme280/temperature"
#define READ_INTERVAL_SEC 10

int main(int argc, char *argv[])
{
    FILE *fp;
    char buffer[32];

    openlog("bme280-monitor", LOG_PID | LOG_CONS, LOG_DAEMON);
    syslog(LOG_INFO, "Démarrage du monitoring BME280");

    while (1) {
        fp = fopen(SYSFS_PATH, "r");
        if (fp == NULL) {
            syslog(LOG_ERR, "Impossible d'ouvrir %s", SYSFS_PATH);
            sleep(READ_INTERVAL_SEC);
            continue;
        }

        if (fgets(buffer, sizeof(buffer), fp) != NULL) {
            buffer[strcspn(buffer, "\n")] = 0;
            syslog(LOG_INFO, "Température : %s°C", buffer);
        } else {
            syslog(LOG_WARNING, "Lecture vide depuis sysfs");
        }

        fclose(fp);
        sleep(READ_INTERVAL_SEC);
    }

    closelog();
    return 0;
}