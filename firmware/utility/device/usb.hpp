#pragma once

#include <memory>
#include <string>

#include "transport.hpp"

namespace device::usb_bus {

struct Found {
	std::string serial;
	bool has_data_interface = false;
};

std::vector<Found> list();
std::unique_ptr<Transport> open(const std::string& serial);
}
