// SPDX-FileCopyrightText: 2026 Oleg Kozhevnikov
// SPDX-License-Identifier: MIT
#pragma once
#include "application.hpp"

namespace application
{
	void signal_poll(const State &state);
	void signal_clock_synced();
	int64_t signal_utc_ms();
	void signal_observe(const State &state, uint32_t code, int rssi, uint64_t packet_ms,
		uint32_t pressure_pa, int32_t temperature_centi_c, const std::string &address);
	Value signal_status(const State &state);
}
