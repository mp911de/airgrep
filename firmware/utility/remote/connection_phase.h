#pragma once

// How far the conversation of a Connection with its device is.
typedef enum __attribute__((enum_extensibility(closed))) airgrep_phase {
	AIRGREP_CONNECTING __attribute__((swift_name("connecting"))),
	AIRGREP_CONNECTED __attribute__((swift_name("connected"))),
	AIRGREP_ENDED __attribute__((swift_name("ended")))
} airgrep_phase;
