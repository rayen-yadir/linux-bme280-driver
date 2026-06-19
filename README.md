# Linux Kernel Driver — BME280 I2C Sensor (Raspberry Pi)

> Driver kernel Linux pour capteur de température/humidité BME280 via I2C,
> avec interface sysfs, Device Tree Overlay, intégration Yocto et déploiement systemd.

---

## Table des matières

- [Architecture](#architecture)
- [Technologies](#technologies)
- [Prérequis](#prérequis)
- [Installation et exécution](#installation-et-exécution)
- [Intégration Yocto](#intégration-yocto)
- [Résultat attendu](#résultat-attendu)
- [Auteur](#auteur)

---

## Architecture

```
linux-bme280-driver/
├── driver/
│   ├── bme280_driver.c            # Module kernel Linux (I2C + sysfs)
│   ├── Makefile                   # Compilation du module
│   └── dts/
│       └── bme280-overlay.dts     # Device Tree Overlay
├── userspace/
│   ├── bme280_reader.c            # Application C userspace
│   ├── bme280-monitor.service     # Service systemd monitoring
│   └── bme280-driver-load.service # Service systemd chargement driver
└── yocto/
    └── recipes-kernel/
        └── bme280-module/
            └── bme280-module_1.0.bb  # Recette Yocto (inherit module)
```

---

## Technologies

| Domaine | Outils / Concepts |
|---|---|
| **Linux Kernel** | Module I2C, sysfs/kobject, Device Tree Overlay |
| **Yocto Project** | Layer custom, recette BitBake, `inherit module`, autoload |
| **systemd** | Services avec dépendances inter-services (`Requires=`, `Before=`) |
| **Hardware** | Raspberry Pi 3/4 (BCM2711), capteur Bosch BME280 |
| **Langage** | C (kernel space + userspace) |

---

## Prérequis

### Hardware
- Raspberry Pi 3 ou 4
- Capteur BME280 connecté sur le bus **I2C1** à l'adresse **0x76**
- Câblage : VCC → 3.3V, GND → GND, SDA → GPIO2, SCL → GPIO3

### Software
```bash
sudo apt update
sudo apt install raspberrypi-kernel-headers build-essential \
                 i2c-tools device-tree-compiler
```

---

## Installation et exécution

### Étape 1 — Activer I2C sur le Raspberry Pi
```bash
sudo raspi-config
# Interface Options -> I2C -> Enable
sudo reboot
```

### Étape 2 — Vérifier la détection du capteur
```bash
sudo i2cdetect -y 1
```
Le capteur doit apparaître à l'adresse **76** dans la grille.

### Étape 3 — Compiler le module kernel
```bash
cd driver/
make
```

### Étape 4 — Installer le Device Tree Overlay
```bash
dtc -@ -I dts -O dtb -o bme280-overlay.dtbo dts/bme280-overlay.dts
sudo cp bme280-overlay.dtbo /boot/overlays/
echo "dtoverlay=bme280-overlay" | sudo tee -a /boot/config.txt
sudo reboot
```

### Étape 5 — Charger et tester le module
```bash
sudo insmod bme280_driver.ko
dmesg | tail -10
cat /sys/kernel/bme280/temperature
```

### Étape 6 — Compiler et installer l'application userspace
```bash
gcc -o bme280_reader userspace/bme280_reader.c
sudo cp bme280_reader /usr/local/bin/
```

### Étape 7 — Installer et activer les services systemd
```bash
sudo cp userspace/bme280-driver-load.service /etc/systemd/system/
sudo cp userspace/bme280-monitor.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable bme280-driver-load.service bme280-monitor.service
sudo systemctl start bme280-driver-load.service bme280-monitor.service
```

### Étape 8 — Vérifier le fonctionnement
```bash
sudo systemctl status bme280-monitor.service
journalctl -u bme280-monitor.service -f
```

---

## Résultat attendu

```
# Lecture directe via sysfs
$ cat /sys/kernel/bme280/temperature
25.34

# Logs systemd en temps réel
$ journalctl -u bme280-monitor.service -f
Jan 12 14:23:01 raspberrypi bme280-monitor[1234]: Température : 25.34°C
Jan 12 14:23:11 raspberrypi bme280-monitor[1234]: Température : 25.36°C

# Vérification du module chargé
$ lsmod | grep bme280
bme280_driver    16384  0
```

---

## Intégration Yocto

La recette `bme280-module_1.0.bb` intègre le driver dans une image Yocto custom :

```bash
# Ajouter dans build/conf/local.conf
IMAGE_INSTALL:append = " bme280-module"

# Builder l'image
bitbake myproject-image
```

Le module est automatiquement chargé au boot grâce à `KERNEL_MODULE_AUTOLOAD`.

---

## Auteur

**Rayen yadir** — Ingénieur Linux Embarqué / BSP
