#pragma once

/* Temporary first-PCB configuration: PAW3205 is not soldered on yet.
 * Set to 1 after fitting the sensor, then rebuild and flash. */
#ifndef EW_ENABLE_PAW3205
#define EW_ENABLE_PAW3205 0
#endif

#if EW_ENABLE_PAW3205 != 0 && EW_ENABLE_PAW3205 != 1
#error "EW_ENABLE_PAW3205 must be 0 or 1"
#endif
