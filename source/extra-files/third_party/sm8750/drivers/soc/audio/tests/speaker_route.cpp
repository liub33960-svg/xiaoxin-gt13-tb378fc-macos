/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "SpeakerRoute.h"

int main()
{
    int16_t out[4] = {};

    /* 0 deg (landscape): L, R, L, R */
    zhiyu_speaker_frame(out, 111, 222, zhiyu_speaker_route_for(0));
    assert(out[0] == 111 && out[1] == 222 && out[2] == 111 && out[3] == 222);

    /* 90 deg: R, R, L, L */
    zhiyu_speaker_frame(out, 111, 222, zhiyu_speaker_route_for(90));
    assert(out[0] == 222 && out[1] == 222 && out[2] == 111 && out[3] == 111);

    /* 180 deg: R, L, R, L */
    zhiyu_speaker_frame(out, 111, 222, zhiyu_speaker_route_for(180));
    assert(out[0] == 222 && out[1] == 111 && out[2] == 222 && out[3] == 111);

    /* 270 deg: L, L, R, R */
    zhiyu_speaker_frame(out, 111, 222, zhiyu_speaker_route_for(270));
    assert(out[0] == 111 && out[1] == 111 && out[2] == 222 && out[3] == 222);

    /* Invalid angles fall back to 0 deg */
    zhiyu_speaker_frame(out, 111, 222, zhiyu_speaker_route_for(45));
    assert(out[0] == 111 && out[1] == 222 && out[2] == 111 && out[3] == 222);

    std::printf("speaker route host: 5 checks PASS (0/90/180/270 + invalid fallback)\n");
    return 0;
}
