// SPDX-FileCopyrightText: 2026 Oleg Kozhevnikov
// SPDX-License-Identifier: MIT
#include "../src/modules/boot_service.hpp"
#include <esp_ota_ops.h>
#include <cassert>
#include <iostream>
#include <cstring>

using namespace application;
namespace
{
	int64_t now_us = 1000000;
	bool service_available{}, writable{};
	int confirmed{}, restarts{}, selected{}, journal_count{}, select_result{};
	esp_ota_img_states_t image_state = ESP_OTA_IMG_PENDING_VERIFY;
	esp_partition_t service{"service"}, firmware{"firmware"};
	struct Reboot {};
}
int64_t esp_timer_get_time() { return now_us; }
const char *esp_err_to_name(int error) { return error ? "failure" : "ESP_OK"; }
const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *label)
{
	assert(type == ESP_PARTITION_TYPE_APP && subtype == ESP_PARTITION_SUBTYPE_APP_FACTORY);
	assert(std::strcmp(label, "service") == 0);
	return service_available ? &service : nullptr;
}
const esp_partition_t *esp_ota_get_running_partition() { return &firmware; }
esp_err_t esp_ota_get_state_partition(const esp_partition_t *p, esp_ota_img_states_t *out)
{
	assert(p == &firmware);
	*out = image_state;
	return ESP_OK;
}
esp_err_t esp_ota_mark_app_valid_cancel_rollback()
{
	++confirmed;
	image_state = ESP_OTA_IMG_VALID;
	return ESP_OK;
}
esp_err_t esp_ota_set_boot_partition(const esp_partition_t *p)
{
	assert(p == &service);
	++selected;
	return select_result;
}
void esp_restart() { ++restarts; throw Reboot{}; }
namespace lvgl_cbor
{
	std::string data_value_json(const DataValue &) { return "event"; }
}
namespace application
{
	Value storage_status() { return Value::Object{{"writable", writable}}; }
	void journal(std::string) { ++journal_count; }
	const Value &member(const Value &value, const std::string &key)
	{
		static const Value empty;
		auto object = std::get_if<Value::Object>(&value.value);
		if(!object) return empty;

		auto found = object->find(key);
		return found == object->end() ? empty : found->second;
	}
}
int main(int argc, char **)
{
	State state;
	state.scan = "scanning";
	boot_service_poll(state);
	assert(confirmed == 0);
	writable = true;
	state.scan = "starting";
	boot_service_poll(state);
	assert(confirmed == 0);
	state.scan = "scanning";
	boot_service_poll(state);
	boot_service_poll(state);
	assert(confirmed == 1 && journal_count == 1);
	assert(std::get<bool>(member(boot_service_status(), "checked").value));
	assert(!request_boot_service());
	service_available = true;
	assert(request_boot_service());
	assert(!request_boot_service());
	now_us += 500000;
	boot_service_poll(state);
	assert(selected == 0 && restarts == 0);
	now_us += 600000;
	if(argc > 1)
	{
		select_result = 2;
		boot_service_poll(state);
		assert(selected == 1 && restarts == 0);
		assert(!std::get<bool>(member(boot_service_status(), "pending").value));
		assert(std::get<std::string>(member(boot_service_status(), "error").value) == "failure");
	}
	else
	{
		try { boot_service_poll(state); assert(false); }
		catch(const Reboot &) {}
		assert(selected == 1 && restarts == 1);
	}
	std::cout << "OTA startup health gating, single confirmation and deferred service selection passed\n";
}
