/*
 * Force-included (-include) when the dongle sources are compiled INTO
 * another app (firmware/hub-dongle's auto-role build) rather than as
 * their own firmware/dongle app.
 *
 * The dongle and the hub (kvm_hublink) export functions with the same
 * names (link_init, store_init, lcd_init, ...). Both now live in one
 * image, so every global the dongle sources define or call is renamed
 * here with a dng_ prefix. The dongle .c files themselves stay untouched
 * and still build standalone exactly as before.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#define ESPKVM_DONGLE_EMBEDDED 1

/* link.c */
#define link_init            dng_link_init
#define link_state           dng_link_state
#define link_start_pairing   dng_link_start_pairing
#define link_factory_reset   dng_link_factory_reset
#define link_ms_since_rx     dng_link_ms_since_rx
#define link_slot            dng_link_slot
#define link_is_active       dng_link_is_active

/* store.c */
#define store_init           dng_store_init
#define store_get_pairing    dng_store_get_pairing
#define store_save_pairing   dng_store_save_pairing
#define store_get_epoch      dng_store_get_epoch
#define store_set_epoch      dng_store_set_epoch
#define store_get_channel    dng_store_get_channel
#define store_set_channel    dng_store_set_channel
#define store_get_noauto     dng_store_get_noauto
#define store_set_noauto     dng_store_set_noauto
#define store_clear          dng_store_clear

/* lcd.c */
#define lcd_init             dng_lcd_init

/* Kconfig shims: the host app (hub-dongle) has no dongle menu, so map the
 * dongle's options onto the hub's. Expanded lazily, i.e. after sdkconfig.h
 * has been pulled in by the real headers. */
#define CONFIG_ESPKVM_HUB_AUTOPAIR  1
#define CONFIG_ESPKVM_HUB_SSID      CONFIG_ESPKVM_AP_SSID
#define CONFIG_ESPKVM_HUB_PASSWORD  CONFIG_ESPKVM_AP_PASSWORD
#define CONFIG_ESPKVM_LED_GPIO      (-1)   /* T-Dongle-S3: LCD, no plain LED */
