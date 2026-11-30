#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "device.h"
#include "earth/height.hpp"

namespace adsbee {
bool valid_csbee(const char* text, size_t length);
bool acceptable_command(const char* command, size_t capacity);

struct Reply {
	char text[2048]{};
	uint16_t length = 0;
	bool append(const char* line, size_t size);
};

enum class FixQuality : int8_t { unreported = -1, none, gps, differential };
enum class AntennaStatus : int8_t {
	unreported = -1,
	initializing,
	unknown,
	ok,
	shorted,
	open
};
enum class AntennaPower : int8_t { unreported = -1, off, on, unknown };
enum class JammingStatus : int8_t {
	unreported = -1,
	unknown,
	none,
	warning,
	critical
};

enum class Fix : uint8_t { none, fix_2d, fix_3d };

enum class GnssSignalQuality : uint8_t { none, weak, fair, good };

enum class GnssAntenna : uint8_t {
	unknown,
	active,
	passive,
	shorted,
	disconnected
};

// Where the own ship is and how it moves, as the GNSS receiver reports it.
struct GnssPosition {
	Fix fix = Fix::none;
	float latitude = 0, longitude = 0;  // degrees, north and east positive
	int32_t altitude_ft = 0;            // above mean sea level
	std::optional<int32_t> geoid_separation_ft;
	float speed_kt = 0, track_deg = 0;

	// The datum of the GNSS altitude that ADS-B and FLARM Targets report.
	constexpr std::optional<int64_t> ellipsoid_height_ft() const {
		if (fix == Fix::none || !geoid_separation_ft) {
			return std::nullopt;
		}
		return earth::ellipsoid_height_ft(altitude_ft, *geoid_separation_ft);
	}
};

struct Gnss {
	GnssPosition position;
	FixQuality quality = FixQuality::unreported;
	int8_t satellites_used = -1;
	float hdop = -1;
	bool utc_known = false;
	uint8_t utc_hour = 0, utc_minute = 0, utc_second = 0;
	uint64_t epoch_ms = 0;
	AntennaStatus antenna = AntennaStatus::unreported;
	AntennaPower antenna_power = AntennaPower::unreported;
	JammingStatus jamming = JammingStatus::unreported;
	int16_t max_cno_dbhz = -1;
	int16_t seen = -1, no_signal = -1, searching = -1, acquired = -1,
			unusable = -1, locked = -1, ephemeris = -1, used = -1, healthy = -1,
			unhealthy = -1;
	char sbas_mode[10]{}, sbas_system[10]{};
	int16_t sbas_satellites = -1;
	bool sbas_corrections = false;
	int32_t prc_cm = 0, ic_cm = 0;
	char module[16]{}, software[32]{}, hardware[16]{};
	bool bbr = false;

	// The antenna as the receiver reports its status and its supply. An
	// antenna without supply is passive, and the receiver reports it as ok.
	constexpr GnssAntenna reported_antenna() const {
		switch (antenna) {
			case AntennaStatus::ok:
				return antenna_power == AntennaPower::off ? GnssAntenna::passive
														  : GnssAntenna::active;
			case AntennaStatus::shorted:
				return GnssAntenna::shorted;
			case AntennaStatus::open:
				return GnssAntenna::disconnected;
			default:
				return GnssAntenna::unknown;
		}
	}

	static constexpr struct CnoDbhzQuality {
		int16_t fair, good;
	} cno_dbhz_quality{.fair = 30, .good = 40};

	// Of the strongest satellite signal.
	constexpr GnssSignalQuality signal_quality() const {
		using enum GnssSignalQuality;
		return max_cno_dbhz >= cno_dbhz_quality.good   ? good
			   : max_cno_dbhz >= cno_dbhz_quality.fair ? fair
			   : max_cno_dbhz > 0                      ? weak
													   : none;
	}
};

// Parses a CRC-checked #GNSS frame. Use the report only on success.
bool decode_gnss(const char* text, size_t length, Gnss& out);

enum class Ingestion : uint8_t { read = 0, ignore = 1 };
constexpr size_t ingestion_count = static_cast<size_t>(Ingestion::ignore) + 1;

struct StateData {
	bool known = false, tx_attached = false, initialized = false;
	int64_t updated_us = 0, reply_us = 0, error_us = 0;
	EspErrorCode last_error = 0;
	uint32_t telemetry_lines = 0, crc_failures = 0, parity_errors = 0,
			 framing_errors = 0, overruns = 0;
	Gnss last_gnss_report;
	int64_t last_gnss_report_us = 0;
	Ingestion traffic_ingestion = Ingestion::read;
	Ingestion gnss_ingestion = Ingestion::read;

	const Gnss& gnss_at(int64_t now_us) const {
		static constexpr Gnss unavailable{};
		return state_usable(last_gnss_report_us, now_us) ? last_gnss_report
														 : unavailable;
	}
};

namespace timesync {
struct StateData {
	bool clock_set_from_gnss = false;
	bool burst_running = false;
	int64_t last_sync_us = 0;
	int64_t last_correction_us = 0;
	int64_t rtt_us = 0;
	uint32_t pps = 0;
	uint8_t burst_replies = 0;
	EspErrorCode last_error = 0;
	int64_t error_us = 0;
};
}

// The TX gate. The ADSBee is powered in mode ON only, and TX may drive it only
// while it sends: a frame received since power-up, at most 3 s ago.
class Link {
   public:
	static constexpr int64_t kRxTimeoutUs = 3000000;
	void set_powered(bool powered, int64_t now_us);
	void received(int64_t received_us);
	bool permits_tx(int64_t now_us) const;
	int64_t powered_since() const { return powered_since_us_; }
	int64_t first_received() const { return first_received_us_; }
	int64_t last_received() const { return received_us_; }

   private:
	int64_t powered_since_us_ = 0, first_received_us_ = 0, received_us_ = 0;
};
}
