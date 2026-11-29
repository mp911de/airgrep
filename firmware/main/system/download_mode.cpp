#include "download_mode.hpp"

#include "display/display_panel.hpp"
#include "esp_system.h"
#include "sdkconfig.h"
#include "soc/soc.h"
#include "usb/usb_device.hpp"
#if CONFIG_IDF_TARGET_ESP32P4
#include "soc/lp_system_reg.h"
#else
#include "soc/rtc_cntl_reg.h"
#endif

void restart_into_download_mode() {
	display::hand_over();
	usb::stop(true);
#if CONFIG_IDF_TARGET_ESP32P4
	REG_SET_BIT(LP_SYSTEM_REG_SYS_CTRL_REG, LP_SYSTEM_REG_FORCE_DOWNLOAD_BOOT);
#else
	REG_SET_BIT(RTC_CNTL_OPTION1_REG, RTC_CNTL_FORCE_DOWNLOAD_BOOT);
#endif
	esp_restart();
}
