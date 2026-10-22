#pragma once

/* PAW3205 is fitted. Set to 0 for boards without the optical sensor,
 * then rebuild and flash. */
#ifndef EW_ENABLE_PAW3205
#define EW_ENABLE_PAW3205 1
#endif

#if EW_ENABLE_PAW3205 != 0 && EW_ENABLE_PAW3205 != 1
#error "EW_ENABLE_PAW3205 must be 0 or 1"
#endif
