/* ============================================================
 *  net.c - WiFi (STA) + MQTT bridge for the ESP32 metronome.
 *  See net.h for the public API.
 * ============================================================ */

#include "net.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "nvs_flash.h"

#include "mqtt_client.h"
#include "cJSON.h"

/* -------- Configuration (edit to taste) -------- */
#define WIFI_SSID       "Wokwi-GUEST"
#define WIFI_PASS       ""             /* open network in Wokwi */
#define WIFI_MAX_RETRY  10

#define MQTT_BROKER_URI "mqtt://broker.hivemq.com:1883"
/* MUST match server/.env MQTT_PREFIX. */
#define MQTT_PREFIX     "metronome/oleg-kiv-dev/dev01"

#define TOPIC_STATE     MQTT_PREFIX "/state"
#define TOPIC_TICK      MQTT_PREFIX "/tick"
#define TOPIC_ONLINE    MQTT_PREFIX "/online"
#define TOPIC_CMD       MQTT_PREFIX "/cmd"

static const char *TAG = "NET";

static EventGroupHandle_t wifi_events;
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAILED_BIT    BIT1

static int wifi_retry = 0;
static esp_mqtt_client_handle_t mqtt = NULL;
static bool mqtt_connected = false;

static net_cmd_callbacks_t cmd_cb = {0};

/* ===========================================================
 *  WiFi
 * =========================================================== */

static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (wifi_retry < WIFI_MAX_RETRY) {
            esp_wifi_connect();
            wifi_retry++;
            ESP_LOGW(TAG, "wifi retry %d/%d", wifi_retry, WIFI_MAX_RETRY);
        } else {
            xEventGroupSetBits(wifi_events, WIFI_FAILED_BIT);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "got IP: " IPSTR, IP2STR(&e->ip_info.ip));
        wifi_retry = 0;
        xEventGroupSetBits(wifi_events, WIFI_CONNECTED_BIT);
    }
}

static void wifi_start(void)
{
    /* NVS for WiFi calibration */
    esp_err_t r = nvs_flash_init();
    if (r == ESP_ERR_NVS_NO_FREE_PAGES || r == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    wifi_events = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    wifi_config_t wcfg = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
            .threshold.authmode = WIFI_AUTH_OPEN,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wcfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi connecting to '%s'...", WIFI_SSID);
    EventBits_t bits = xEventGroupWaitBits(wifi_events,
        WIFI_CONNECTED_BIT | WIFI_FAILED_BIT, pdFALSE, pdFALSE,
        pdMS_TO_TICKS(30000));
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "wifi up");
    } else {
        ESP_LOGE(TAG, "wifi failed - bridge will be offline");
    }
}

/* ===========================================================
 *  MQTT
 * =========================================================== */

static void handle_cmd(const char *payload, int len)
{
    cJSON *root = cJSON_ParseWithLength(payload, len);
    if (!root) {
        ESP_LOGW(TAG, "cmd: bad json");
        return;
    }
    const cJSON *action = cJSON_GetObjectItemCaseSensitive(root, "action");
    const cJSON *value  = cJSON_GetObjectItemCaseSensitive(root, "value");
    if (!cJSON_IsString(action) || action->valuestring == NULL) {
        cJSON_Delete(root);
        return;
    }
    const char *a = action->valuestring;

    if (strcmp(a, "set_bpm") == 0 && cJSON_IsNumber(value)) {
        if (cmd_cb.on_set_bpm) cmd_cb.on_set_bpm((int)value->valuedouble);
    } else if (strcmp(a, "set_volume") == 0 && cJSON_IsNumber(value)) {
        if (cmd_cb.on_set_volume) cmd_cb.on_set_volume((int)value->valuedouble);
    } else if (strcmp(a, "set_mode") == 0 && cJSON_IsString(value)) {
        if (cmd_cb.on_set_mode) cmd_cb.on_set_mode(value->valuestring);
    } else if (strcmp(a, "set_running") == 0 && cJSON_IsBool(value)) {
        if (cmd_cb.on_set_running) cmd_cb.on_set_running(cJSON_IsTrue(value));
    } else if (strcmp(a, "nudge_bpm") == 0 && cJSON_IsNumber(value)) {
        if (cmd_cb.on_nudge_bpm) cmd_cb.on_nudge_bpm((int)value->valuedouble);
    } else {
        ESP_LOGW(TAG, "cmd: unknown action '%s'", a);
    }
    cJSON_Delete(root);
}

static void mqtt_event_handler(void *arg, esp_event_base_t base,
                               int32_t id, void *data)
{
    esp_mqtt_event_handle_t ev = (esp_mqtt_event_handle_t)data;
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        mqtt_connected = true;
        ESP_LOGI(TAG, "mqtt connected");
        esp_mqtt_client_subscribe(mqtt, TOPIC_CMD, 0);
        /* retained online flag */
        esp_mqtt_client_publish(mqtt, TOPIC_ONLINE, "1", 1, 0, 1);
        /* Now that the client is up, let the user code push a fresh
         * retained state. This is the right moment - calling
         * net_publish_state() from app_main() before MQTT is connected
         * is a silent no-op. */
        if (cmd_cb.on_mqtt_connected) cmd_cb.on_mqtt_connected();
        break;
    case MQTT_EVENT_DISCONNECTED:
        mqtt_connected = false;
        ESP_LOGW(TAG, "mqtt disconnected");
        break;
    case MQTT_EVENT_DATA:
        if (ev->topic_len > 0 && strncmp(ev->topic, TOPIC_CMD, ev->topic_len) == 0) {
            handle_cmd(ev->data, ev->data_len);
        }
        break;
    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "mqtt error");
        break;
    default:
        break;
    }
}

static void mqtt_start(void)
{
    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .session.last_will = {
            .topic = TOPIC_ONLINE,
            .msg = "0",
            .msg_len = 1,
            .qos = 0,
            .retain = 1,
        },
        .session.keepalive = 30,
    };
    mqtt = esp_mqtt_client_init(&cfg);
    esp_mqtt_client_register_event(mqtt, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(mqtt);
}

/* ===========================================================
 *  Public API
 * =========================================================== */

void net_init(const net_cmd_callbacks_t *cb)
{
    if (cb) cmd_cb = *cb;
    wifi_start();
    mqtt_start();
}

void net_publish_state(int bpm, int volume, const char *mode,
                       int beats_per_bar, bool running)
{
    if (!mqtt_connected) return;
    char buf[160];
    int n = snprintf(buf, sizeof buf,
        "{\"bpm\":%d,\"volume\":%d,\"mode\":\"%s\","
         "\"beats_per_bar\":%d,\"running\":%s}",
        bpm, volume, mode ? mode : "BPM", beats_per_bar,
        running ? "true" : "false");
    if (n > 0 && n < (int)sizeof buf) {
        esp_mqtt_client_publish(mqtt, TOPIC_STATE, buf, n, 0, 1);
    }
}

void net_publish_tick(int beat, bool accent)
{
    if (!mqtt_connected) return;
    char buf[80];
    int64_t ts = esp_timer_get_time() / 1000;  /* ms since boot */
    int n = snprintf(buf, sizeof buf,
        "{\"beat\":%d,\"accent\":%s,\"ts_ms\":%lld}",
        beat, accent ? "true" : "false", (long long)ts);
    if (n > 0 && n < (int)sizeof buf) {
        esp_mqtt_client_publish(mqtt, TOPIC_TICK, buf, n, 0, 0);
    }
}
