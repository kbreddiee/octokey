/* espkvm dongle — start the dongle stack (NVS, ESP-NOW link, button, LED,
 * LCD). USB must already be up. Used by the standalone dongle app and by
 * the hub-dongle auto-role firmware. */
/* SPDX-License-Identifier: MIT */
#pragma once

void dongle_app_start(void);
