// SPDX-FileCopyrightText: 2026 Oleg Kozhevnikov
// SPDX-License-Identifier: MIT
#pragma once
#include "application.hpp"

namespace application
{
	void boot_service_poll(const State &state);
	bool request_boot_service();
	Value boot_service_status();
}
