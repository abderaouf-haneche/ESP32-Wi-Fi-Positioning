/*
 * WiFi RSSI locator for ESP32-S3 (ESP-IDF)
 *
 * Continuously scans for nearby access points and prints for each one:
 *   - SSID
 *   - BSSID (the router's MAC address)
 *   - RSSI in dBm (smoothed with an exponential moving average)
 *   - Estimated distance in meters (log-distance path loss model)
 *
 * If all anchor APs defined in ANCHORS[] are visible, it also computes a
 * rough 2D position by least-squares trilateration.
 *
 * No connection to any router is needed — passive/active scanning is enough.
 */

#include <math.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char *TAG = "wifi_locator";

/* ---------------- RSSI -> distance model ----------------
 * d = 10 ^ ((RSSI_AT_1M - rssi) / (10 * PATH_LOSS_EXPONENT))
 *
 * RSSI_AT_1M: measured power at 1 m from the AP. Calibrate this per router:
 * hold the ESP32 exactly 1 m away and note the smoothed RSSI it prints.
 * PATH_LOSS_EXPONENT: 2.0 free space, ~2.7-3.5 indoors with walls.
 */
#define RSSI_AT_1M          (-40.0f)
#define PATH_LOSS_EXPONENT  (2.7f)

/* EMA smoothing factor for RSSI (0..1, lower = smoother) */
#define RSSI_EMA_ALPHA      (0.3f)

#define SCAN_INTERVAL_MS    (3000)
#define MAX_APS             (20)
#define MAX_TRACKED         (32)

static float rssi_to_distance(float rssi)
{
    return powf(10.0f, (RSSI_AT_1M - rssi) / (10.0f * PATH_LOSS_EXPONENT));
}

/* ---------------- Anchor APs for trilateration ----------------
 * Fill in the BSSIDs (MAC addresses) of your routers and their known
 * positions in meters in your own coordinate system. Find the BSSIDs by
 * running this program once and reading the scan table.
 */
typedef struct {
    uint8_t bssid[6];
    float x, y;
} anchor_t;

static const anchor_t ANCHORS[] = {
    /* { {0xAA, 0xBB, 0xCC, 0x11, 0x22, 0x33}, 0.0f, 0.0f }, */
    /* { {0xAA, 0xBB, 0xCC, 0x44, 0x55, 0x66}, 5.0f, 0.0f }, */
    /* { {0xAA, 0xBB, 0xCC, 0x77, 0x88, 0x99}, 0.0f, 4.0f }, */
};
#define MAX_ANCHORS (16)
#define NUM_ANCHORS ((int)(sizeof(ANCHORS) / sizeof(anchor_t)))

/* ---------------- Smoothed RSSI tracking per BSSID ---------------- */
typedef struct {
    uint8_t bssid[6];
    char ssid[33];
    float rssi_ema;
    uint8_t channel;
    bool seen_this_scan;
    bool in_use;
} tracked_ap_t;

static tracked_ap_t s_tracked[MAX_TRACKED];

static tracked_ap_t *track_ap(const wifi_ap_record_t *rec)
{
    tracked_ap_t *free_slot = NULL;
    for (int i = 0; i < MAX_TRACKED; i++) {
        if (s_tracked[i].in_use &&
            memcmp(s_tracked[i].bssid, rec->bssid, 6) == 0) {
            s_tracked[i].rssi_ema += RSSI_EMA_ALPHA * (rec->rssi - s_tracked[i].rssi_ema);
            s_tracked[i].channel = rec->primary;
            s_tracked[i].seen_this_scan = true;
            return &s_tracked[i];
        }
        if (!s_tracked[i].in_use && free_slot == NULL) {
            free_slot = &s_tracked[i];
        }
    }
    if (free_slot != NULL) {
        memcpy(free_slot->bssid, rec->bssid, 6);
        strlcpy(free_slot->ssid, (const char *)rec->ssid, sizeof(free_slot->ssid));
        free_slot->rssi_ema = rec->rssi;
        free_slot->channel = rec->primary;
        free_slot->seen_this_scan = true;
        free_slot->in_use = true;
    }
    return free_slot;
}

/* ---------------- 2D least-squares trilateration ----------------
 * Linearizes the circle equations against the last anchor and solves the
 * resulting 2x2 normal equations. Needs >= 3 anchors.
 */
static bool trilaterate(const float ax[], const float ay[], const float d[],
                        int n, float *out_x, float *out_y)
{
    if (n < 3) {
        return false;
    }
    float a11 = 0, a12 = 0, a22 = 0, b1 = 0, b2 = 0;
    int last = n - 1;
    for (int i = 0; i < last; i++) {
        float Ai = 2.0f * (ax[i] - ax[last]);
        float Bi = 2.0f * (ay[i] - ay[last]);
        float Ci = d[last] * d[last] - d[i] * d[i]
                 + ax[i] * ax[i] - ax[last] * ax[last]
                 + ay[i] * ay[i] - ay[last] * ay[last];
        a11 += Ai * Ai;
        a12 += Ai * Bi;
        a22 += Bi * Bi;
        b1 += Ai * Ci;
        b2 += Bi * Ci;
    }
    float det = a11 * a22 - a12 * a12;
    if (fabsf(det) < 1e-6f) {
        return false; /* anchors are collinear */
    }
    *out_x = (b1 * a22 - b2 * a12) / det;
    *out_y = (a11 * b2 - a12 * b1) / det;
    return true;
}

static void report_position(void)
{
    if (NUM_ANCHORS < 3) {
        return;
    }
    float ax[MAX_ANCHORS], ay[MAX_ANCHORS], dist[MAX_ANCHORS];
    int found = 0;
    for (int a = 0; a < NUM_ANCHORS; a++) {
        for (int i = 0; i < MAX_TRACKED; i++) {
            if (s_tracked[i].in_use && s_tracked[i].seen_this_scan &&
                memcmp(s_tracked[i].bssid, ANCHORS[a].bssid, 6) == 0) {
                ax[found] = ANCHORS[a].x;
                ay[found] = ANCHORS[a].y;
                dist[found] = rssi_to_distance(s_tracked[i].rssi_ema);
                found++;
                break;
            }
        }
    }
    if (found < 3) {
        ESP_LOGW(TAG, "Position: only %d/%d anchors visible, need 3", found, (int)NUM_ANCHORS);
        return;
    }
    float x, y;
    if (trilaterate(ax, ay, dist, found, &x, &y)) {
        ESP_LOGI(TAG, "Estimated position: x=%.2f m  y=%.2f m  (from %d anchors)", x, y, found);
    }
}

static void scan_and_report(void)
{
    wifi_scan_config_t scan_config = {
        .show_hidden = true,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time.active = { .min = 100, .max = 300 },
    };
    esp_err_t err = esp_wifi_scan_start(&scan_config, true /* block */);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Scan failed: %s", esp_err_to_name(err));
        return;
    }

    wifi_ap_record_t records[MAX_APS];
    uint16_t num = MAX_APS;
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&num, records));

    for (int i = 0; i < MAX_TRACKED; i++) {
        s_tracked[i].seen_this_scan = false;
    }

    printf("\n%-24s %-18s %5s %3s %9s\n", "SSID", "BSSID (MAC)", "dBm", "ch", "dist (m)");
    printf("--------------------------------------------------------------------\n");
    for (int i = 0; i < num; i++) {
        tracked_ap_t *t = track_ap(&records[i]);
        float rssi = (t != NULL) ? t->rssi_ema : (float)records[i].rssi;
        printf("%-24.24s %02X:%02X:%02X:%02X:%02X:%02X %5.1f %3d %9.1f\n",
               records[i].ssid[0] ? (const char *)records[i].ssid : "<hidden>",
               records[i].bssid[0], records[i].bssid[1], records[i].bssid[2],
               records[i].bssid[3], records[i].bssid[4], records[i].bssid[5],
               rssi, records[i].primary, rssi_to_distance(rssi));
    }

    report_position();
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    } else {
        ESP_ERROR_CHECK(err);
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi locator started, scanning every %d ms", SCAN_INTERVAL_MS);

    while (true) {
        scan_and_report();
        vTaskDelay(pdMS_TO_TICKS(SCAN_INTERVAL_MS));
    }
}
