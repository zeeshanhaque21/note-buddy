# Firmware workspace facts

This is a nested repository inside `personal-assistant`, with independent git history and existing uncommitted work.
Its code graph project is `personal-assistant-note-buddy`; the parent project's graph does not cover this firmware.

The power sweep is opt-in and must not weaken the normal USB, stay-awake or pending-phone-note sleep guards.
The power-lifecycle branch replaces the five-minute pending-note awake hold with bounded discovery, RTC backoff and a five-failure ceiling.
Pending notes must survive sleep and failed transfer; only a durable acknowledgement resets the successful-sync budget.
BLE is the final awake measurement, with audio off, followed directly by deep sleep.
An earlier version panicked in its second NimBLE teardown at 60 seconds per step despite passing a complete 10-second smoke run.
Full-duration regression is therefore required for this sweep, not only the short smoke check.
USB-input meter readings include the whole board and must not be presented as isolated ESP32 current or battery-life estimates.
Raw reports and user readings live in the parent project's `firmware-logs/` directory.
