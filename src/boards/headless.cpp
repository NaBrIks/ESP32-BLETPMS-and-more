// SPDX-FileCopyrightText: 2026 Oleg Kozhevnikov
// SPDX-License-Identifier: MIT
#include "modules/lcd/dashboard.hpp"
#include "modules/signal.hpp"
#include "modules/tpms.hpp"
#ifdef APP_RGB_GPIO
#include <driver/rmt_tx.h>
#include <esp_log.h>
#include <esp_timer.h>
namespace
{
	rmt_channel_handle_t channel{};
	rmt_encoder_handle_t encoder{};
	uint32_t previous = 0xffffffff;
	uint32_t seen_reports{};
	int64_t flash_until{};
	uint8_t status_red{}, status_green{}, status_blue{64};

	void color(uint8_t red, uint8_t green, uint8_t blue)
	{
		const uint32_t grb = (uint32_t(green) << 16) | (uint32_t(red) << 8) | blue;
		if(!channel || !encoder || previous == grb) return;

		rmt_symbol_word_t symbols[25]{};
		for(int bit = 0; bit < 24; ++bit)
		{
			symbols[bit].level0 = 1;
			symbols[bit].duration0 = (grb & (1u << (23 - bit))) ? 8 : 3;
			symbols[bit].duration1 = (grb & (1u << (23 - bit))) ? 4 : 9;
		}
		symbols[24].duration0 = 500;
		symbols[24].duration1 = 500;
		rmt_transmit_config_t config{};
		const auto sent = rmt_transmit(channel, encoder, symbols, sizeof(symbols), &config);
		if(sent == ESP_OK && rmt_tx_wait_all_done(channel, -1) == ESP_OK) previous = grb;
	}
}
#endif

// Network/Bluetooth operation does not require a physical display or GPIO map.
void lcd_main()
{
#ifdef APP_RGB_GPIO
	rmt_tx_channel_config_t config{};
	config.gpio_num = gpio_num_t(APP_RGB_GPIO);
	config.clk_src = RMT_CLK_SRC_DEFAULT;
	config.resolution_hz = 10000000;
	config.mem_block_symbols = 64;
	config.trans_queue_depth = 1;
	rmt_copy_encoder_config_t copy{};
	if(rmt_new_tx_channel(&config, &channel) != ESP_OK ||
		rmt_new_copy_encoder(&copy, &encoder) != ESP_OK || rmt_enable(channel) != ESP_OK)
		ESP_LOGE("RGB", "Status LED initialization failed");
	color(0, 0, 64);
#endif
}

void dashboard_init()
{
}

void dashboard_update(const application::State &state)
{
#ifdef APP_RGB_GPIO
	const auto storage = application::storage_status();
	if(!std::get<bool>(application::member(storage, "mounted").value) ||
		!std::get<bool>(application::member(storage, "writable").value) ||
		!application::string_value(application::member(storage, "signalError")).empty())
	{
		status_red = 64;
		status_green = 0;
		status_blue = 0;
	}
	else if(state.ip == "offline" || state.ip == "0.0.0.0")
	{
		status_red = 0;
		status_green = 0;
		status_blue = 64;
	}
	else if(!application::signal_utc_ms())
	{
		status_red = 64;
		status_green = 26;
		status_blue = 0;
	}
	else
	{
		status_red = 0;
		status_green = 64;
		status_blue = 0;
	}
#else
	(void)state;
#endif
}

void dashboard_poll()
{
#ifdef APP_RGB_GPIO
	const auto reports = application::tpms_known_reports();
	const auto now = esp_timer_get_time();
	if(reports != seen_reports)
	{
		seen_reports = reports;
		flash_until = now + 100000;
	}
	if(now < flash_until) color(255, 255, 255);
	else color(status_red, status_green, status_blue);
#endif
}

void dashboard_request(int, bool)
{
}

bool dashboard_control(const std::string &)
{
	return false;
}

application::Value dashboard_status()
{
	return application::Value::Object{{"headless", true}};
}

application::Value dashboard_frame(size_t)
{
	return {};
}
