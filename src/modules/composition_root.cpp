// SPDX-FileCopyrightText: 2026 Oleg Kozhevnikov
// SPDX-License-Identifier: MIT
#include "composition_root.hpp"
#include "application.hpp"
#include "signal.hpp"
#include "boot_service.hpp"
#include "ble/ble.hpp"
#include "lcd/dashboard.hpp"
#include "wifi/wifi.hpp"
#include "web/web.hpp"
#include <esp_event.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_netif_sntp.h>
#include <cstdlib>
#include <ctime>
#include <nvs_flash.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

void init_main()
{
	static application::State state;
	// Preserve existing NVS: schema migration and persistent product settings
	// are intentionally outside this library-integration stage.
	ESP_ERROR_CHECK(nvs_flash_init());
	ESP_ERROR_CHECK(esp_event_loop_create_default());
	application::storage_start();
	application::sync_settings(state);
	lcd_main();
	dashboard_init();
	ESP_ERROR_CHECK(wifi_init(state.settings.wifi_enabled, state.settings.wifi_window_seconds));
	setenv("TZ", "YEKT-5", 1);
	tzset();
	esp_sntp_config_t clock_config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
	clock_config.start = false;
	clock_config.wait_for_sync = false;
	clock_config.sync_cb = [](struct timeval *) { application::signal_clock_synced(); };
	const auto clock_init = esp_netif_sntp_init(&clock_config);
	if(clock_init != ESP_OK) ESP_LOGE("APP_CLOCK", "SNTP init: %s", esp_err_to_name(clock_init));
	std::string clock_address;
	uint64_t next_clock_start{};
	application::start_bluetooth(state);
	ESP_ERROR_CHECK(web_init());
	uint64_t next_web = 0, next_main = 0, next_ui = 0;
	for(;;)
	{
		application::poll_bluetooth(state);
		application::sync_settings(state);
		application::boot_service_poll(state);
		application::signal_poll(state);
		wifi_poll(state.settings.wifi_enabled, state.settings.wifi_window_seconds);
		char address[16];
		wifi_address(address);
		state.ip = address;
		const uint64_t now = esp_timer_get_time() / 1000;
		if(state.ip.empty() || state.ip == "offline" || state.ip == "0.0.0.0")
			clock_address.clear();
		else if(clock_init == ESP_OK && state.ip != clock_address && now >= next_clock_start)
		{
			next_clock_start = now + 5000;
			const auto result = esp_netif_sntp_start();
			if(result == ESP_OK) clock_address = state.ip;
			else ESP_LOGE("APP_CLOCK", "SNTP start: %s", esp_err_to_name(result));
		}
		if(now >= next_main) { ++state.main_tick; next_main = now + 5000; }

		if(now >= next_ui) { dashboard_update(state); next_ui = now + 250; }

		if(now >= next_web) { state.wifi = wifi_status(); ++state.web_tick; publish_web(state); next_web = now + 1000; }

		// BT, DataRegistry and LVGL run in one serialized owner context.
		dashboard_poll();
		vTaskDelay(pdMS_TO_TICKS(10));
	}
}
