#pragma once

#include "esp_err.h"

namespace usb {
esp_err_t start();
// Detaches from the host before a restart. Into the ROM, the S3 gives its PHY
// back to USB Serial/JTAG, where the ROM's download mode listens.
void stop(bool into_rom);
}
