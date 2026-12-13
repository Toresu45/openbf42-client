// SPDX-License-Identifier: LGPL-2.1-or-later
#include "front_movie_codec.h"
#include <libavcodec/avcodec.h>
#include <libavutil/mem.h>
#include <stdlib.h>
#include <string.h>

struct BFMovieDecoder {
    AVCodecContext* codec;
    AVPacket* packet;
    AVFrame* frame;
};

void bfmovie_destroy(struct BFMovieDecoder* d) {
    if (!d) return;
    av_frame_free(&d->frame);
    av_packet_free(&d->packet);
    avcodec_free_context(&d->codec);
    free(d);
}
struct BFMovieDecoder* bfmovie_create(unsigned width,unsigned height,uint32_t tag,const uint8_t flags[4]) {
    const AVCodec* decoder=avcodec_find_decoder(AV_CODEC_ID_BINKVIDEO);
    struct BFMovieDecoder* d=calloc(1,sizeof(*d));
    if (!d) return NULL;
    d->codec=avcodec_alloc_context3(decoder);
    d->frame=av_frame_alloc();
    d->packet=av_packet_alloc();
    if (!decoder || !d->codec || !d->frame || !d->packet) goto fail;
    d->codec->width=width;
    d->codec->height=height;
    d->codec->codec_tag=tag;
    d->codec->extradata=av_mallocz(4+AV_INPUT_BUFFER_PADDING_SIZE);
    if (!d->codec->extradata) goto fail;
    memcpy(d->codec->extradata,flags,4);
    d->codec->extradata_size=4;
    if (avcodec_open2(d->codec,decoder,NULL)<0) goto fail;
    return d;
fail:
    bfmovie_destroy(d);
    return NULL;
}
static uint8_t byte(int value) {
    value=(value+128)>>8;
    return value<0 ? 0 : value>255 ? 255 : (uint8_t)value;
}
int bfmovie_frame(struct BFMovieDecoder* d,const uint8_t* packet,int size,int keyframe,uint8_t* rgba) {
    if (!d || size<=0) return 0;
    av_packet_unref(d->packet);
    if (av_new_packet(d->packet,size)<0) return 0;
    memcpy(d->packet->data,packet,size);
    d->packet->flags=keyframe ? AV_PKT_FLAG_KEY : 0;
    av_frame_unref(d->frame);
    if (avcodec_send_packet(d->codec,d->packet)<0 || avcodec_receive_frame(d->codec,d->frame)<0) return 0;
    const AVFrame* f=d->frame;
    if (f->width!=d->codec->width || f->height!=d->codec->height ||
        (f->format!=AV_PIX_FMT_YUV420P && f->format!=AV_PIX_FMT_YUVA420P)) return 0;
    if (!rgba) return 1;
    // BT.601. Bink 1 revision k uses full-range YCbCr; earlier revisions use video range.
    const int full=d->codec->color_range==AVCOL_RANGE_JPEG;
    for (int y=0;y<f->height;++y) {
        const uint8_t* luma=f->data[0]+y*f->linesize[0];
        const uint8_t* cb=f->data[1]+(y/2)*f->linesize[1];
        const uint8_t* cr=f->data[2]+(y/2)*f->linesize[2];
        const uint8_t* alpha=f->format==AV_PIX_FMT_YUVA420P ? f->data[3]+y*f->linesize[3] : NULL;
        for (int x=0;x<f->width;++x) {
            int yy=full ? 256*luma[x] : 298*(luma[x]-16);
            int u=cb[x/2]-128,v=cr[x/2]-128;
            *rgba++=byte(yy+(full?359:409)*v);
            *rgba++=byte(yy-(full?88:100)*u-(full?183:208)*v);
            *rgba++=byte(yy+(full?454:516)*u);
            *rgba++=alpha?alpha[x]:255;
        }
    }
    return 1;
}
