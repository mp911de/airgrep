#include <IOKit/serial/ioss.h>
#include <sys/ioctl.h>
#include <termios.h>

#include "../../components/airgrep/buzzer/buzzer_pattern.h"
#include "../../components/display/ui/widgets/logo/logo_ripple.h"
#include "airgrep.h"
#include "display.h"

static inline int airgrep_set_modem_lines(int descriptor, int lines) {
	return ioctl(descriptor, TIOCMSET, &lines);
}

static inline int airgrep_set_speed(int descriptor, speed_t speed) {
	return ioctl(descriptor, IOSSIOSPEED, &speed);
}
