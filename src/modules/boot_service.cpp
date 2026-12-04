// SPDX-FileCopyrightText: 2026 Oleg Kozhevnikov
// SPDX-License-Identifier: MIT
#include "boot_service.hpp"
#include <atomic>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>

namespace application
{
	namespace
	{
		std::atomic<int64_t> requested_at{};
		bool boot_checked{};
		std::string boot_error;

		const esp_partition_t *service_partition()
		{
			return esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, "service");
		}
	}

	bool request_boot_service()
	{
		if(!service_partition()) return false;

		int64_t expected{};
		return requested_at.compare_exchange_strong(expected, esp_timer_get_time() + 1000000);
	}

	void boot_service_poll(const State &state)
	{
		const int64_t deadline = requested_at.load();
		if(deadline && esp_timer_get_time() >= deadline)
		{
			const auto *service = service_partition();
			const auto result = service ? esp_ota_set_boot_partition(service) : ESP_ERR_NOT_FOUND;
			if(result == ESP_OK) esp_restart();

			requested_at.store(0);
			boot_error = esp_err_to_name(result);
			ESP_LOGE("APP_BOOT", "Service selection failed: %s", boot_error.c_str());
		}
		if(boot_checked || state.scan != "scanning") return;

		const auto storage = storage_status();
		const auto *writable = std::get_if<bool>(&member(storage, "writable").value);
		if(!writable || !*writable) return;

		const auto *running = esp_ota_get_running_partition();
		esp_ota_img_states_t image_state{};
		const auto read = running ? esp_ota_get_state_partition(running, &image_state) : ESP_ERR_NOT_FOUND;
		if(read == ESP_OK && image_state == ESP_OTA_IMG_PENDING_VERIFY)
		{
			const auto result = esp_ota_mark_app_valid_cancel_rollback();
			if(result != ESP_OK)
			{
				boot_error = esp_err_to_name(result);
				ESP_LOGE("APP_BOOT", "OTA confirmation failed: %s", boot_error.c_str());
			}
			else
			{
				ESP_LOGI("APP_BOOT", "OTA confirmed after BLE scanning and writable storage");
				journal(lvgl_cbor::data_value_json(Value::Object{{"event", "ota-confirmed"},
					{"ms", uint64_t(esp_timer_get_time() / 1000)}, {"partition", running->label}}));
			}
		}
		boot_checked = true;
	}

	Value boot_service_status()
	{
		const auto *service = service_partition();
		const auto *running = esp_ota_get_running_partition();
		esp_ota_img_states_t state{};
		const auto result = running ? esp_ota_get_state_partition(running, &state) : ESP_ERR_NOT_FOUND;
		return Value::Object{{"available", service != nullptr}, {"pending", requested_at.load() != 0},
			{"running", running ? running->label : ""}, {"checked", boot_checked}, {"error", boot_error},
			{"imageState", result == ESP_OK ? Value(int(state)) : Value{}}};
	}
}
