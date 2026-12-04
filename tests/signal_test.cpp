// SPDX-FileCopyrightText: 2026 Oleg Kozhevnikov
// SPDX-License-Identifier: MIT
#include "../src/modules/signal.hpp"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <sys/time.h>

using namespace application;
int64_t monotonic_us = 1000000, wall_milliseconds{};
std::vector<Value> records;
int64_t esp_timer_get_time() { return monotonic_us; }
int gettimeofday(timeval *tv, void *)
{
	tv->tv_sec = wall_milliseconds / 1000;
	tv->tv_usec = wall_milliseconds % 1000 * 1000;
	return 0;
}
namespace lvgl_cbor
{
	std::string data_value_json(const DataValue &value)
	{
		records.push_back(value);
		return "captured";
	}
}
namespace application
{
	void signal_journal(std::string) {}
	std::vector<Sensor> active_wheels(const State &state) { return state.sensors; }
	const Value &member(const Value &value, const std::string &key)
	{
		static const Value empty;
		auto object = std::get_if<Value::Object>(&value.value);
		if(!object) return empty;
		auto found = object->find(key);
		return found == object->end() ? empty : found->second;
	}
}
int64_t number(const Value &value) { return std::get<int64_t>(value.value); }
Value row(const State &state)
{
	return std::get<Value::Array>(member(signal_status(state), "rows").value).front();
}
int main()
{
	State state;
	state.settings.signal_label = "baseline";
	Sensor sensor;
	sensor.code = 0x123456;
	sensor.position = "FL";
	state.sensors.push_back(sensor);
	signal_poll(state);
	signal_observe(state, sensor.code, -70, 900, 220000, 2000, "test");
	assert(std::holds_alternative<std::monostate>(member(records.back(), "unixMs").value));
	monotonic_us = 1100000;
	signal_observe(state, sensor.code, -50, 1000, 220000, 2000, "test");
	monotonic_us = 5000000;
	wall_milliseconds = 1800000000000;
	assert(!std::get<bool>(member(signal_status(state), "ntpReady").value));
	signal_clock_synced();
	signal_observe(state, sensor.code, -60, 4900, 220000, 2000, "test");
	auto result = row(state);
	assert(number(member(result, "packets")) == 3);
	assert(number(member(result, "bursts")) == 2);
	assert(number(member(result, "min")) == -70);
	assert(number(member(result, "max")) == -50);
	assert(std::get<double>(member(result, "mean").value) == -60);
	assert(number(member(result, "maxGapMs")) == 3900);
	assert(number(member(records.back(), "unixMs")) == wall_milliseconds - 100);
	assert(std::count_if(records.begin(), records.end(), [](auto &r) {
		return std::get<std::string>(member(r, "event").value) == "clock-anchor";
	}) == 1);
	state.settings.signal_label = "antenna-1";
	signal_poll(state);
	assert(std::holds_alternative<std::monostate>(member(row(state), "packets").value));
	signal_clock_synced();
	signal_poll(state);
	assert(std::get<int64_t>(member(signal_status(state), "syncCount").value) == 2);
	signal_observe(state, sensor.code, -40, 5000, 220000, 2000, "test");
	assert(number(member(row(state), "packets")) == 1);
	assert(number(member(signal_status(state), "session")) == 2);
	++state.settings.signal_run;
	signal_poll(state);
	assert(number(member(signal_status(state), "session")) == 3);
	assert(std::holds_alternative<std::monostate>(member(row(state), "packets").value));
	std::cout << "RSSI statistics, bursts, NTP anchor, packet timestamp and session reset passed\n";
}
