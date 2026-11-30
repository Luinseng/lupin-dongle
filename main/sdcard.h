#pragma once
#include <stdbool.h>

/* Mount the TF card on SDCARD_ROOT (4-bit bus, 1-bit fallback).
 * Returns false when no readable card is present. */
#define SDCARD_ROOT "/sdcard"
bool sdcard_mount(void);
void sdcard_unmount(void);
