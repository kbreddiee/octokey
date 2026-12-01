/* espkvm dongle — NVS persistence (pairing + anti-replay epoch). */
/* SPDX-License-Identifier: MIT */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "kvm_proto.h"

typedef struct {
    uint8_t hub_mac[6];
    uint8_t pmk[KVM_KEY_LEN];
    uint8_t lmk[KVM_KEY_LEN];
    uint8_t slot;
} dongle_pairing_t;

esp_err_t store_init(void);

/* Returns true and fills `p` if a pairing is persisted. */
bool store_get_pairing(dongle_pairing_t *p);
esp_err_t store_save_pairing(const dongle_pairing_t *p);

/* Highest hub epoch ever accepted (replay floor across dongle reboots). */
uint32_t store_get_epoch(void);
void store_set_epoch(uint32_t epoch);

/* Wi-Fi channel the paired hub runs on (0 = unknown, use Kconfig default). */
uint8_t store_get_channel(void);
void store_set_channel(uint8_t ch);

/* "Don't auto-pair at boot" — set when the hub explicitly forgot us, so a
 * forgotten dongle doesn't immediately pair itself back. BOOT clears it. */
bool store_get_noauto(void);
void store_set_noauto(bool on);

/* Factory reset: erase pairing + epoch + channel. */
esp_err_t store_clear(void);
