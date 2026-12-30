#ifndef CPU_ENCODER_H
#define CPU_ENCODER_H
#include <stdint.h>
struct encoder;
struct encoder *encoder_open(const char *path,unsigned w,unsigned h);
int encoder_push(struct encoder *e,const uint8_t *rgba,unsigned stride,uint64_t sequence);
int encoder_finish(struct encoder *e);
#endif
