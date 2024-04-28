# ESP_LCD MicroPython driver for Linux SDL2 (mostly) compatible with my S3LCD displays driver.

****Warning:**** This work in progress may contain bugs or incorrect documentation.

## Overview

This is a driver for the Linux MicroPython port that uses SDL2 to emulate my S3LCD display drivers.
The driver is (mostly) compatible with the S3LCD driver for ESP32 and ESP32-S3 devices with the
exception that the vscrdef and vscsad harware scrolliing methods are not implemented and act as NOPs.



-- Russ
