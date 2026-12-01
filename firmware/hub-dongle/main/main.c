/*
 * espkvm hub-dongle — entry point (LILYGO T-Dongle-S3 or any ESP32-S2/S3
 * stick with native USB).
 *
 * The dongle that doubles as the hub, so a 3-computer setup needs exactly
 * 3 sticks and no extra board:
 *   - USB HID device to the computer it's plugged into (the "local slot",
 *    served straight into TinyUSB — no radio hop, see link_set_local),
 *   - Wi-Fi AP + phone web UI (shared kvm_webui: join CONFIG_ESPKVM_AP_SSID,
 *     browse http://192.168.4.1/),
 *   - ESP-NOW hub to the other computers' plain dongles.
 *
 * Trade-off vs a dedicated hub-air stick: the whole system lives on this
 * stick's USB power — plug it into the machine that's always on.
 *
 * BOOT button: short press = open the pairing window, hold 5 s = factory
 * reset (wipe pairings + keys + role, reboot).
 *
 * Auto-role (one image for every stick): on first boot the stick scans
 * ~5 s for an OctoKey hub's Wi-Fi (CONFIG_ESPKVM_AP_SSID).
 *   - Found     -> it becomes a plain dongle and pairs itself with that hub
 *                  (joins the Wi-Fi with the preset password, POST
 *                  /api/pair, ECDH handshake — see firmware/dongle).
 *   - Not found -> it becomes the hub and starts the hotspot.
 * The decision is saved in NVS ("okrole"/"role"), so reboots don't
 * re-decide; a factory reset (hold BOOT 5 s) does. A small random extra
 * scan time keeps two fresh sticks powered at once from both becoming hub.
 *

 * SPDX-License-Identifier: MIT
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_timer.h"
#include "esp_random.h"

#include "store.h"
#include "link.h"
#include "webui.h"
#include "usb_dev.h"
#include "../../dongle/main/dongle_app.h"
#if CONFIG_ESPKVM_LCD
#include "lcd.h"
#endif

static const char *TAG = "main";

#define ROLE_NS          "okrole"
#define ROLE_KEY         "role"
#define ROLE_UNSET       0
#define ROLE_HUB         1
#define ROLE_DONGLE      2
#define ROLE_SCAN_MS     5000
#define ROLE_JITTER_MS   2000

#define BTN_GPIO           CONFIG_ESPKVM_BTN_GPIO
#define BTN_POLL_MS        10
#define BTN_DEBOUNCE_MS    30
#define BTN_FACTORY_MS     5000

static void button_task(void *arg)
{
    (void)arg;
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << BTN_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,   /* BOOT is active-low */
    };
    gpio_config(&io);

    int held_ms = 0;
    bool was_down = false;
    bool reset_fired = false;

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(BTN_POLL_MS));
        bool down = gpio_get_level(BTN_GPIO) == 0;

        if (down) {
            held_ms += BTN_POLL_MS;
            if (held_ms >= BTN_FACTORY_MS && !reset_fired) {
                reset_fired = true;
                ESP_LOGW(TAG, "factory reset — wiping NVS");
                nvs_flash_erase();
                esp_restart();
            }
        } else {
            if (was_down && held_ms >= BTN_DEBOUNCE_MS &&
                held_ms < BTN_FACTORY_MS) {
                ESP_LOGI(TAG, "BOOT pressed — opening pairing window");
                link_start_pairing();
            }
            held_ms = 0;
            reset_fired = false;
        }
        was_down = down;
    }
}

/* ------------------------------------------------------------------ */
/* Auto-role                                                          */
/* ------------------------------------------------------------------ */

#if CONFIG_ESPKVM_AUTO_ROLE

static uint8_t role_get(void)
{
    uint8_t r = ROLE_UNSET;
    nvs_handle_t h;
    if (nvs_open(ROLE_NS, NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, ROLE_KEY, &r);
        nvs_close(h);
    }
    return (r == ROLE_HUB || r == ROLE_DONGLE) ? r : ROLE_UNSET;
}

static void role_set(uint8_t r)
{
    nvs_handle_t h;
    if (nvs_open(ROLE_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, ROLE_KEY, r);
        nvs_commit(h);
        nvs_close(h);
    }
}

/* Scan for an existing hub's Wi-Fi for `window_ms`. Brings the Wi-Fi
 * driver (and default event loop) up only for the scan and tears both
 * down again, so the hub or dongle stack can init them from scratch. */
static bool hub_nearby(uint32_t window_ms)
{
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    wifi_scan_config_t sc = { .ssid = (uint8_t *)CONFIG_ESPKVM_AP_SSID };
    int64_t end = esp_timer_get_time() + (int64_t)window_ms * 1000;
    bool found = false;
    while (!found && esp_timer_get_time() < end) {
        if (esp_wifi_scan_start(&sc, true) == ESP_OK) {
            wifi_ap_record_t rec[2];
            uint16_t n = sizeof(rec) / sizeof(rec[0]);
            /* also frees the driver's scan list */
            found = esp_wifi_scan_get_ap_records(&n, rec) == ESP_OK && n > 0;
        } else {
            vTaskDelay(pdMS_TO_TICKS(200));
        }
    }

    esp_wifi_stop();
    esp_wifi_deinit();
    esp_event_loop_delete_default();
    return found;
}

static uint8_t decide_role(void)
{
    uint8_t role = role_get();
    if (role != ROLE_UNSET) {
        ESP_LOGI(TAG, "role: %s (saved)", role == ROLE_HUB ? "hub" : "dongle");
        return role;
    }
    uint32_t window = ROLE_SCAN_MS + esp_random() % ROLE_JITTER_MS;
    ESP_LOGI(TAG, "first boot: looking for an OctoKey hub (\"%s\") for %lu ms",
             CONFIG_ESPKVM_AP_SSID, (unsigned long)window);
    role = hub_nearby(window) ? ROLE_DONGLE : ROLE_HUB;
    ESP_LOGI(TAG, "role: %s", role == ROLE_HUB
             ? "hub (no hub found — starting the hotspot)"
             : "dongle (hub found — pairing with it)");
    role_set(role);
    return role;
}
#endif /* CONFIG_ESPKVM_AUTO_ROLE */

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    /* USB before Wi-Fi: enumerate as a keyboard ASAP (BIOS menus!). */
    ESP_ERROR_CHECK(usb_dev_init());

#if CONFIG_ESPKVM_AUTO_ROLE
    if (decide_role() == ROLE_DONGLE) {
        dongle_app_start();   /* plain dongle: auto-pairs, then forwards */
        return;
    }
#endif

    ESP_ERROR_CHECK(store_init());

    static const link_local_ops_t local_ops = {
        .kbd         = usb_dev_kbd,
        .mouse       = usb_dev_mouse,
        .consumer    = usb_dev_consumer,
        .release_all = usb_dev_release_all,
        .online      = usb_dev_mounted,
    };
    ESP_ERROR_CHECK(link_set_local(CONFIG_ESPKVM_LOCAL_NAME, &local_ops));

    ESP_ERROR_CHECK(link_init_ap(CONFIG_ESPKVM_AP_SSID,
                                 CONFIG_ESPKVM_AP_PASSWORD,
                                 CONFIG_ESPKVM_CHANNEL,
                                 CONFIG_ESPKVM_AP_MAX_CLIENTS,
                                 webui_link_event));
    ESP_ERROR_CHECK(webui_init());

    xTaskCreate(button_task, "btn", 3072, NULL, 5, NULL);
#if CONFIG_ESPKVM_LCD
    if (lcd_init() != ESP_OK) {
        ESP_LOGW(TAG, "LCD init failed — continuing without display");
    }
#endif

    ESP_LOGI(TAG, "espkvm hub-dongle ready — Wi-Fi \"%s\", local slot %u, "
             "active slot %u", CONFIG_ESPKVM_AP_SSID, link_local_slot(),
             link_active_slot());
}
