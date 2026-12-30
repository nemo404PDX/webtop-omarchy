#include "encoder.h"
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
#include <stdio.h>
#include <stdlib.h>

struct encoder {
    AVCodecContext *ctx;
    AVFrame *frame;
    AVPacket *packet;
    struct SwsContext *scale;
    FILE *out;
};
static void release(struct encoder *e){
    if(!e)return;
    if(e->out)fclose(e->out);
    sws_freeContext(e->scale);av_packet_free(&e->packet);av_frame_free(&e->frame);avcodec_free_context(&e->ctx);free(e);
}
struct encoder *encoder_open(const char *path,unsigned w,unsigned h){
    if((w&1)||(h&1))return NULL;
    struct encoder *e=calloc(1,sizeof(*e));if(!e)return NULL;
    const AVCodec *codec=avcodec_find_encoder_by_name("libx264");if(!codec)goto error;
    e->ctx=avcodec_alloc_context3(codec);e->frame=av_frame_alloc();e->packet=av_packet_alloc();
    if(!e->ctx||!e->frame||!e->packet)goto error;
    e->ctx->width=w;e->ctx->height=h;e->ctx->pix_fmt=AV_PIX_FMT_YUV420P;
    e->ctx->time_base=(AVRational){1,30};e->ctx->framerate=(AVRational){30,1};e->ctx->gop_size=30;e->ctx->max_b_frames=0;
    if(av_opt_set(e->ctx->priv_data,"preset","ultrafast",0)<0||av_opt_set(e->ctx->priv_data,"tune","zerolatency",0)<0||
       av_opt_set(e->ctx->priv_data,"crf","20",0)<0||avcodec_open2(e->ctx,codec,NULL)<0)goto error;
    e->frame->format=AV_PIX_FMT_YUV420P;e->frame->width=w;e->frame->height=h;
    if(av_frame_get_buffer(e->frame,32)<0)goto error;
    e->scale=sws_getContext(w,h,AV_PIX_FMT_RGBA,w,h,AV_PIX_FMT_YUV420P,SWS_FAST_BILINEAR,NULL,NULL,NULL);
    if(!e->scale)goto error;
    e->out=fopen(path,"wb");if(!e->out)goto error;
    return e;
error:
    release(e);return NULL;
}
static int drain(struct encoder *e){
    int ret;
    while((ret=avcodec_receive_packet(e->ctx,e->packet))>=0){
        size_t bytes=e->packet->size;
        if(fwrite(e->packet->data,1,bytes,e->out)!=bytes){av_packet_unref(e->packet);return -1;}
        av_packet_unref(e->packet);
    }
    return ret==AVERROR(EAGAIN)||ret==AVERROR_EOF?0:-1;
}
int encoder_push(struct encoder *e,const uint8_t *rgba,unsigned stride,uint64_t sequence){
    const uint8_t *inputs[]={rgba};int lines[]={(int)stride};
    if(av_frame_make_writable(e->frame)<0)return -1;
    if(sws_scale(e->scale,inputs,lines,0,e->ctx->height,e->frame->data,e->frame->linesize)!=e->ctx->height)return -1;
    e->frame->pts=sequence;
    if(avcodec_send_frame(e->ctx,e->frame)<0)return -1;
    return drain(e);
}
int encoder_finish(struct encoder *e){
    int status=avcodec_send_frame(e->ctx,NULL)<0?-1:drain(e);
    if(fflush(e->out)!=0)status=-1;
    release(e);return status;
}
