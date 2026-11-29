#include "tz_rule.hpp"

#include <cctype>
#include <chrono>

namespace tz {
namespace {
constexpr int32_t kDay = 86400;

// One of the two changes of a POSIX rule: Mm.w.d, Jn or n, and the local
// time of day.
struct Change {
	enum class Form { weekday_of_month, day_without_leap_day, day } form{};
	unsigned month = 0, week = 0, weekday = 0;
	int day = 0;
	int32_t at_s = 7200;
};

struct Rule {
	LocalTime standard{0, "UTC"}, daylight{0, {}};
	Change begins, ends;
};

struct Reader {
	std::string_view left;

	bool take(char wanted) {
		if (left.empty() || left.front() != wanted) {
			return false;
		}
		left.remove_prefix(1);
		return true;
	}
	int number() {
		int value = 0;
		while (!left.empty() && left.front() >= '0' && left.front() <= '9') {
			value = value * 10 + (left.front() - '0');
			left.remove_prefix(1);
		}
		return value;
	}
	std::string_view name() {
		const bool quoted = take('<');
		size_t length = 0;
		while (length < left.size() &&
			   (quoted ? left[length] != '>'
					   : std::isalpha(
							 static_cast<unsigned char>(left[length])) != 0)) {
			length++;
		}
		const std::string_view text = left.substr(0, length);
		left.remove_prefix(length);
		(void)take('>');
		return text;
	}
	int32_t offset_s() {
		const bool negative = take('-');
		if (!negative) {
			(void)take('+');
		}
		int32_t seconds = number() * 3600;
		if (take(':')) {
			seconds += number() * 60;
			if (take(':')) {
				seconds += number();
			}
		}
		return negative ? -seconds : seconds;
	}
	Change change() {
		Change read;
		if (take('M')) {
			read.form = Change::Form::weekday_of_month;
			read.month = static_cast<unsigned>(number());
			(void)take('.');
			read.week = static_cast<unsigned>(number());
			(void)take('.');
			read.weekday = static_cast<unsigned>(number());
		} else {
			read.form = take('J') ? Change::Form::day_without_leap_day
								  : Change::Form::day;
			read.day = number();
		}
		if (take('/')) {
			read.at_s = offset_s();
		}
		return read;
	}
};

// POSIX counts an offset west of Greenwich, and daylight time is an hour
// ahead unless the rule says otherwise.
Rule parse(std::string_view text) {
	Rule rule;
	if (text.empty()) {
		return rule;
	}
	Reader reader{text};
	rule.standard.abbreviation = reader.name();
	rule.standard.east_s = -reader.offset_s();
	if (reader.left.empty()) {
		return rule;
	}
	rule.daylight.abbreviation = reader.name();
	rule.daylight.east_s = reader.left.empty() || reader.left.front() == ','
							   ? rule.standard.east_s + 3600
							   : -reader.offset_s();
	(void)reader.take(',');
	rule.begins = reader.change();
	(void)reader.take(',');
	rule.ends = reader.change();
	return rule;
}

int64_t day_of(const Change& change, std::chrono::year year) {
	using namespace std::chrono;
	const sys_days first_of_year = year / January / 1;
	switch (change.form) {
		case Change::Form::weekday_of_month: {
			const year_month month = year / std::chrono::month{change.month};
			const weekday wanted{change.weekday};
			const sys_days day = change.week == 5
									 ? sys_days{month / wanted[last]}
									 : sys_days{month / wanted[change.week]};
			return day.time_since_epoch().count();
		}
		case Change::Form::day_without_leap_day:
			return (first_of_year +
					days{change.day - 1 +
						 (year.is_leap() && change.day >= 60 ? 1 : 0)})
				.time_since_epoch()
				.count();
		case Change::Form::day:
			return (first_of_year + days{change.day})
				.time_since_epoch()
				.count();
	}
	return 0;
}

bool daylight(const Rule& rule, int64_t utc_s) {
	if (rule.daylight.abbreviation.empty()) {
		return false;
	}
	using namespace std::chrono;
	const year year =
		year_month_day{
			floor<days>(sys_seconds{seconds{utc_s + rule.standard.east_s}})}
			.year();
	const int64_t begins = day_of(rule.begins, year) * kDay + rule.begins.at_s -
						   rule.standard.east_s;
	const int64_t ends =
		day_of(rule.ends, year) * kDay + rule.ends.at_s - rule.daylight.east_s;
	return begins < ends ? utc_s >= begins && utc_s < ends
						 : utc_s >= begins || utc_s < ends;
}
}

LocalTime local_time(std::string_view rule, int64_t utc_s) {
	const Rule parsed = parse(rule);
	return daylight(parsed, utc_s) ? parsed.daylight : parsed.standard;
}
}
