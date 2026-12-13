// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct BFMovieDecoder;
struct BFMovieDecoder* bfmovie_create(unsigned width,unsigned height,uint32_t tag,const uint8_t flags[4]);
void bfmovie_destroy(struct BFMovieDecoder*);
int bfmovie_frame(struct BFMovieDecoder*,const uint8_t* packet,int size,int keyframe,uint8_t* rgba);
#ifdef __cplusplus
}
#endif
