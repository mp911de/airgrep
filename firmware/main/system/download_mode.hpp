#pragma once

// Hands the display over and restarts into the ROM's download mode over USB.
// The console UART stays silent in it.
[[noreturn]] void restart_into_download_mode();
