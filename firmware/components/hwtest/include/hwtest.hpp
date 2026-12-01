#pragma once

#include <cstdio>
#include <optional>
#include <span>

namespace hwtest {
class Output {
   public:
	explicit Output(std::FILE* stream) : stream_(stream) {}
	void print(const char* format, ...) __attribute__((format(printf, 2, 3)));
	void report(const char* name, bool pass, const char* detail);

   private:
	std::FILE* stream_;
};

struct Entry {
	const char* name{};
	const char* what{};
	bool benchmark{};
	void (*run)(Output& output){};
	void (*run_with_mask)(Output&, unsigned){};
};

std::span<const Entry> entries();

enum class RunResult { done, busy, no_memory };
RunResult run(const Entry& entry, std::FILE* stream,
			  std::optional<unsigned> mask = {});

void run_boot_checks();
}
