---
status: accepted
---
# Respect sensor and charger state when polling

Leave BMP580 deep standby before checking NVM readiness. Allow 3 ms for the 2.5 ms standby transition before writing standby-only configuration. Read measurement data alone while it converts. Read each MAX17048 register separately. On the bench a four-byte VCELL read returned the first word twice.

With VBUS present the charger can drive BAT even without a pack. Use the charging and disabled VBAT readings to detect a drop greater than 1500 mV. A live gauge can independently detect a pack because it sits on the pack side. With no VBUS a valid battery voltage establishes that the pack powers the system.

A failed charger status read can hide a watchdog expiry. Skip the kick until status is known. Keep IBAT enabled to measure discharge on battery power. Bound the charging input by the hardware limit before lowering IINDPM, and raise IINDPM before releasing the hardware limit.

Keep the buzzer pin driven during light sleep so the input of U9 cannot float. Hold the clock while a scheme plays to preserve the tone, and gate individual tones while muted so unmuting resumes the scheme in time.

An open pack protector can look like a removed pack. Count a VBAT overvoltage transition out of the healthy state once and keep a repeated-failure lockout until restart. A nonstandard USB adapter does not report its divider through VBUS_STAT. Use the lowest supported divider limit. On the FUSB303B, wait 100 ms after a soft reset before accessing I²C. The board ties EN_N low, so the power-up delay has already elapsed during boot.

The gauge uses its power-up defaults, so clear RI without reloading registers. Charge control starts in AUTO after every boot. Reconcile after complete charger and USB-C polls and on a two-second safety timer. In OFF mode without a battery the charger can lack supply, so require a reply before counting it as a health fault.
