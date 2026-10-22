#pragma once
#include <string.h>
/* Single-threaded host model: ew_app_task injects the interrupt response. */
#define UTIL_SEQ_INIT_CRITICAL_SECTION()
#define UTIL_SEQ_ENTER_CRITICAL_SECTION()
#define UTIL_SEQ_EXIT_CRITICAL_SECTION()
#define UTIL_SEQ_MEMSET8(dest,value,size) memset(dest,value,size)
#define __WEAK
#define __CORTEX_M 0
