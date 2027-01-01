/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Built-in quad speaker stereo routing by display rotation (CGDisplayRotation degrees).
 * PCM channel order: FL (top-left), FR (top-right), LS (bottom-left), RS (bottom-right).
 * Default 0 deg matches verified TB378FC hardware layout (0/2 = left, 1/3 = right). */
#ifndef ZHIYU_AUDIO_SPEAKER_ROUTE_H
#define ZHIYU_AUDIO_SPEAKER_ROUTE_H

#include <stdint.h>
#include "TouchRotation.h"

/* Stereo source per PCM channel at 0/90/180/270 deg (0 = left, 1 = right). */
static const unsigned zhiyu_speaker_route[16] = {
    0u, 1u, 0u, 1u,  /* 0 deg (landscape) */
    1u, 1u, 0u, 0u,  /* 90 deg */
    1u, 0u, 1u, 0u,  /* 180 deg */
    0u, 0u, 1u, 1u,  /* 270 deg */
};

static inline const unsigned *zhiyu_speaker_route_for(unsigned degrees)
{
    return &zhiyu_speaker_route[(pat_valid(degrees) ? degrees : 0u) / 90u * 4u];
}

static inline void zhiyu_speaker_frame(int16_t *dst, int left, int right, const unsigned *route)
{
    dst[0] = (int16_t)(route[0] ? right : left);
    dst[1] = (int16_t)(route[1] ? right : left);
    dst[2] = (int16_t)(route[2] ? right : left);
    dst[3] = (int16_t)(route[3] ? right : left);
}

#endif
