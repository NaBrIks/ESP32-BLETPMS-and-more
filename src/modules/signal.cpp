// SPDX-FileCopyrightText: 2026 Oleg Kozhevnikov
// SPDX-License-Identifier: MIT
#include "signal.hpp"
#include <algorithm>
#include <atomic>
#include <esp_timer.h>
#include <sys/time.h>

namespace application
{
	namespace
	{
		struct Sample
		{
			uint32_t code{};
			uint64_t packets{}, bursts{}, last_ms{}, max_gap_ms{};
			int last{}, minimum{}, maximum{};
			int64_t sum{};
		};
		std::vector<Sample> samples;
		std::string label;
		uint64_t heartbeat{}, session{};
		uint32_t saved_run{};
		std::atomic<uint32_t> sync_revision{};
		uint32_t applied_sync{};
		bool clock_valid{};

		int64_t wall_ms()
		{
			if(!sync_revision.load(std::memory_order_relaxed)) return 0;

			timeval tv{};
			gettimeofday(&tv, nullptr);
			return tv.tv_sec >= 1704067200 ? int64_t(tv.tv_sec) * 1000 + tv.tv_usec / 1000 : 0;
		}

		Value::Object record(const char *event, uint64_t ms)
		{
			const int64_t now = esp_timer_get_time() / 1000;
			const int64_t wall = wall_ms();
			return {{"event", event}, {"ms", ms}, {"unixMs", wall ? Value(wall - (now - int64_t(ms))) : Value{}},
				{"label", label}, {"session", session}};
		}

		void write(Value::Object value)
		{
			signal_journal(lvgl_cbor::data_value_json(value));
		}
	}

	void signal_clock_synced()
	{
		sync_revision.fetch_add(1, std::memory_order_relaxed);
	}

	int64_t signal_utc_ms()
	{
		return wall_ms();
	}

	void signal_poll(const State &state)
	{
		const uint64_t now = esp_timer_get_time() / 1000;
		if(label != state.settings.signal_label || saved_run != state.settings.signal_run)
		{
			saved_run = state.settings.signal_run;
			label = state.settings.signal_label;
			++session;
			samples.clear();
			heartbeat = 0;
			write(record("session", now));
		}
		const bool valid = wall_ms() != 0;
		const uint32_t revision = sync_revision.load(std::memory_order_relaxed);
		if(valid != clock_valid || (valid && revision != applied_sync))
		{
			applied_sync = revision;
			clock_valid = valid;
			write(record("clock-anchor", now));
		}
		if(now >= heartbeat)
		{
			heartbeat = now + 30000;
			auto value = record("receiver", now);
			value["reports"] = state.reports;
			value["dropped"] = state.dropped;
			value["scan"] = state.scan;
			value["wifi"] = state.wifi;
			value["intervalMs"] = state.settings.ble_interval_ms;
			value["windowMs"] = state.settings.ble_window_ms;
			write(std::move(value));
		}
	}

	void signal_observe(const State &state, uint32_t code, int rssi, uint64_t packet_ms,
		uint32_t pressure_pa, int32_t temperature_centi_c, const std::string &address)
	{
		signal_poll(state);
		auto found = std::find_if(samples.begin(), samples.end(), [code](auto &s) { return s.code == code; });
		if(found == samples.end() && samples.size() < 64)
		{
			samples.push_back({});
			found = samples.end() - 1;
			found->code = code;
		}
		if(found != samples.end())
		{
			auto &s = *found;
			const uint64_t gap = s.packets && packet_ms >= s.last_ms ? packet_ms - s.last_ms : 0;
			if(!s.packets || gap > 2000) ++s.bursts;
			s.max_gap_ms = std::max(s.max_gap_ms, gap);
			s.minimum = s.packets ? std::min(s.minimum, rssi) : rssi;
			s.maximum = s.packets ? std::max(s.maximum, rssi) : rssi;
			s.last = rssi;
			s.sum += rssi;
			++s.packets;
			s.last_ms = packet_ms;
		}
		auto value = record("tpms-rssi", packet_ms);
		value["code"] = code;
		value["address"] = address;
		value["rssi"] = rssi;
		value["pressurePa"] = pressure_pa;
		value["temperatureCentiC"] = temperature_centi_c;
		value["wifiEnabled"] = member(state.wifi, "enabled");
		value["wifiConnected"] = member(state.wifi, "connected");
		value["wifiRssi"] = member(state.wifi, "rssi");
		value["intervalMs"] = state.settings.ble_interval_ms;
		value["windowMs"] = state.settings.ble_window_ms;
		write(std::move(value));
	}

	Value signal_status(const State &state)
	{
		Value::Array rows;
		for(auto &sensor : active_wheels(state))
		{
			Value::Object row{{"code", sensor.code}, {"position", sensor.position}};
			auto found = std::find_if(samples.begin(), samples.end(), [&](auto &s) { return s.code == sensor.code; });
			if(found != samples.end())
			{
				const auto &s = *found;
				row["last"] = s.last; row["min"] = s.minimum; row["max"] = s.maximum;
				row["mean"] = double(s.sum) / s.packets;
				row["packets"] = s.packets; row["bursts"] = s.bursts;
				row["lastMs"] = s.last_ms; row["maxGapMs"] = s.max_gap_ms;
			}
			rows.push_back(std::move(row));
		}
		return Value::Object{{"label", label}, {"session", session}, {"ntpReady", wall_ms() != 0},
			{"unixMs", wall_ms()}, {"syncCount", sync_revision.load(std::memory_order_relaxed)}, {"rows", rows}};
	}
}
