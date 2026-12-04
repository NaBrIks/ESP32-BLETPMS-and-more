// SPDX-License-Identifier: MIT
#pragma once
#include "esp_err.h"
constexpr int ESP_PARTITION_TYPE_APP = 0, ESP_PARTITION_SUBTYPE_APP_FACTORY = 0;
struct esp_partition_t { const char *label; };
enum esp_ota_img_states_t { ESP_OTA_IMG_NEW, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_VALID };
const esp_partition_t *esp_partition_find_first(int, int, const char *);
const esp_partition_t *esp_ota_get_running_partition();
esp_err_t esp_ota_get_state_partition(const esp_partition_t *, esp_ota_img_states_t *);
esp_err_t esp_ota_mark_app_valid_cancel_rollback();
esp_err_t esp_ota_set_boot_partition(const esp_partition_t *);
