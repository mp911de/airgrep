#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "conflicts/conflicts.hpp"

namespace conflicts {
size_t filter_traffic(const Flight& own, std::span<const Flight> traffic,
					  std::span<uint16_t> alert_targets);
}
