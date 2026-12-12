#pragma once
#include <stddef.h>
#include <stdint.h>
/* Returns response bytes, or zero when this is not a SETTINGS command. */
size_t ew_settings_command(uint32_t id, unsigned count, char **words, char *out, size_t capacity);
