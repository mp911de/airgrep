#pragma once

namespace earth {
// The ICAO standard atmosphere, troposphere. NaN for a pressure that is not
// positive.
float pressure_altitude_m(float pressure_hpa);

float pressure_hpa(float pressure_altitude_m);
}
