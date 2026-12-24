// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <stdint.h>

// Optional trackball diagnostics, built only with -e TRACKBALL_DIAG=yes (see
// rules.mk and the handwired readme). Otherwise these hooks compile to nothing.
#ifdef TRACKBALL_DIAG
void trackball_diag_poll(void);
void trackball_diag_error(void);
void trackball_diag_packet(uint8_t status, int16_t x, int16_t y);
#else
static inline void trackball_diag_poll(void) {}
static inline void trackball_diag_error(void) {}
static inline void trackball_diag_packet(uint8_t status, int16_t x, int16_t y) {}
#endif
