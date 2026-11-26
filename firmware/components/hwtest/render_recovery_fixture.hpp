#pragma once

namespace hwtest::render {
struct RecoveryArc {
	unsigned start, sweep;
};

// Each rotating cell retains a gap while its two endpoints move independently.
constexpr RecoveryArc mixed_recovery_sector(unsigned index, unsigned frame) {
	const unsigned sweep = 1 + (index * 7 + frame * (1 + 2 * (index % 4))) % 8;
	const unsigned offset =
		(index * 3 + frame * (1 + index % 3)) % (11 - sweep);
	return {(index * 360 / 32 + frame * 3 + offset) % 360, sweep};
}
}
