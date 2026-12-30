#ifndef CPU_WAYLAND_SINK_H
#define CPU_WAYLAND_SINK_H
#include "frame.h"
struct wayland_sink;
struct wayland_sink *wayland_sink_open(void);
int wayland_sink_push(struct wayland_sink *s,int fd,const struct frame_info *i,int final);
void wayland_sink_close(struct wayland_sink *s);
#endif
