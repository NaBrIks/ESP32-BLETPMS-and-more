# SPDX-FileCopyrightText: 2026 Oleg Kozhevnikov
# SPDX-License-Identifier: MIT
"""The service owns firmware installation and OTA selection on this profile."""
Import("env")
from SCons.Script import COMMAND_LINE_TARGETS
from SCons.Errors import UserError

if any(target.startswith("upload") for target in COMMAND_LINE_TARGETS):
    raise UserError(
        "s3-antenna uses NaBootloader: install firmware.bin through /bootloader. "
        "A standard PlatformIO upload would overwrite the factory service."
    )
