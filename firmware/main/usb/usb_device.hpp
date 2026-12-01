#pragma once

#include "esp_err.h"

namespace usb {
esp_err_t start();
void stop(bool into_rom);
}
