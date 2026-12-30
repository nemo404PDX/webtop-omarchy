#define _POSIX_C_SOURCE 200809L
#include "wayland_sink.h"
#include "xdg-shell-client.h"
#include <wayland-client.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <poll.h>
#include <time.h>
#include <errno.h>
#include <limits.h>
#include <string.h>

struct presented_buffer { struct wl_buffer *buffer; bool released; };
struct wayland_sink {
    struct wl_display *display;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct xdg_wm_base *wm;
    struct wl_surface *surface;
    struct xdg_surface *xdg;
    struct xdg_toplevel *top;
    bool format,configured,closed,frame_done;
    struct presented_buffer *previous;
};
static void shm_format(void *data,struct wl_shm *shm,uint32_t format){
    (void)shm;struct wayland_sink *s=data;if(format==WL_SHM_FORMAT_ARGB8888)s->format=true;
}
static const struct wl_shm_listener shm_listener={.format=shm_format};
static void ping(void *data,struct xdg_wm_base *wm,uint32_t serial){(void)data;xdg_wm_base_pong(wm,serial);}
static const struct xdg_wm_base_listener wm_listener={.ping=ping};
static void global(void *data,struct wl_registry *registry,uint32_t name,const char *iface,uint32_t version){
    struct wayland_sink *s=data;(void)version;
    if(!strcmp(iface,"wl_compositor"))s->compositor=wl_registry_bind(registry,name,&wl_compositor_interface,1);
    else if(!strcmp(iface,"wl_shm")){s->shm=wl_registry_bind(registry,name,&wl_shm_interface,1);wl_shm_add_listener(s->shm,&shm_listener,s);}
    else if(!strcmp(iface,"xdg_wm_base")){s->wm=wl_registry_bind(registry,name,&xdg_wm_base_interface,1);xdg_wm_base_add_listener(s->wm,&wm_listener,s);}
}
static void global_remove(void *data,struct wl_registry *r,uint32_t name){(void)data;(void)r;(void)name;}
static const struct wl_registry_listener reg_listener={.global=global,.global_remove=global_remove};
static void configure(void *data,struct xdg_surface *surface,uint32_t serial){struct wayland_sink *s=data;xdg_surface_ack_configure(surface,serial);s->configured=true;}
static const struct xdg_surface_listener surface_listener={.configure=configure};
static void top_configure(void *data,struct xdg_toplevel *top,int32_t width,int32_t height,struct wl_array *state){(void)data;(void)top;(void)width;(void)height;(void)state;}
static void top_close(void *data,struct xdg_toplevel *top){(void)top;((struct wayland_sink*)data)->closed=true;}
static const struct xdg_toplevel_listener top_listener={.configure=top_configure,.close=top_close};
static void done(void *data,struct wl_callback *cb,uint32_t time){(void)time;((struct wayland_sink*)data)->frame_done=true;wl_callback_destroy(cb);}
static const struct wl_callback_listener frame_listener={.done=done};
static void release(void *data,struct wl_buffer *buffer){(void)buffer;((struct presented_buffer*)data)->released=true;}
static const struct wl_buffer_listener buf_listener={.release=release};
static double seconds(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static int until(struct wayland_sink *s,const bool *condition){
    double end=seconds()+5;
    while(!*condition&&!s->closed){
        if(wl_display_dispatch_pending(s->display)<0)return -1;
        if(*condition)break;
        if(wl_display_flush(s->display)<0&&errno!=EAGAIN)return -1;
        int timeout=(int)((end-seconds())*1000);
        if(timeout<=0)return -1;
        struct pollfd p={.fd=wl_display_get_fd(s->display),.events=POLLIN};
        if(poll(&p,1,timeout)<=0||!(p.revents&POLLIN))return -1;
        if(wl_display_dispatch(s->display)<0)return -1;
    }
    return *condition&&!s->closed?0:-1;
}
struct wayland_sink *wayland_sink_open(void){
    struct wayland_sink *s=calloc(1,sizeof(*s));if(!s)return NULL;
    s->display=wl_display_connect(NULL);if(!s->display)goto error;
    struct wl_registry *registry=wl_display_get_registry(s->display);wl_registry_add_listener(registry,&reg_listener,s);
    if(wl_display_roundtrip(s->display)<0||wl_display_roundtrip(s->display)<0){wl_registry_destroy(registry);goto error;}
    wl_registry_destroy(registry);
    if(!s->compositor||!s->shm||!s->wm||!s->format){fprintf(stderr,"Wayland compositor does not advertise BGRA-compatible wl_shm ARGB8888 and xdg-shell\n");goto error;}
    s->surface=wl_compositor_create_surface(s->compositor);s->xdg=xdg_wm_base_get_xdg_surface(s->wm,s->surface);xdg_surface_add_listener(s->xdg,&surface_listener,s);
    s->top=xdg_surface_get_toplevel(s->xdg);xdg_toplevel_add_listener(s->top,&top_listener,s);xdg_toplevel_set_title(s->top,"Independent CPU shared buffer");
    wl_surface_commit(s->surface);if(until(s,&s->configured)<0)goto error;
    return s;
error:
    wayland_sink_close(s);return NULL;
}
int wayland_sink_push(struct wayland_sink *s,int fd,const struct frame_info *i,int final){
    if(i->format!=FORMAT_BGRA8||i->offset>INT32_MAX||i->bytes>INT32_MAX||i->stride>INT32_MAX)return -1;
    struct presented_buffer *current=calloc(1,sizeof(*current));if(!current)return -1;
    struct wl_shm_pool *pool=wl_shm_create_pool(s->shm,fd,(int32_t)i->bytes);
    current->buffer=wl_shm_pool_create_buffer(pool,(int32_t)i->offset,i->width,i->height,i->stride,WL_SHM_FORMAT_ARGB8888);
    wl_shm_pool_destroy(pool);
    s->frame_done=false;wl_buffer_add_listener(current->buffer,&buf_listener,current);
    struct wl_callback *cb=wl_surface_frame(s->surface);wl_callback_add_listener(cb,&frame_listener,s);
    wl_surface_attach(s->surface,current->buffer,0,0);wl_surface_damage(s->surface,0,0,i->width,i->height);wl_surface_commit(s->surface);
    if(until(s,&s->frame_done)<0){fprintf(stderr,"frame callback timeout at sequence %llu\n",(unsigned long long)i->sequence);goto error;}
    // A two-buffer producer may reuse the preceding slot only after the actual
    // release event. A frame callback alone is not an ownership transfer.
    if(s->previous){
        if(until(s,&s->previous->released)<0){fprintf(stderr,"previous buffer release timeout\n");goto error;}
        wl_buffer_destroy(s->previous->buffer);free(s->previous);
    }
    s->previous=current;
    if(final){
        wl_surface_attach(s->surface,NULL,0,0);wl_surface_commit(s->surface);
        if(until(s,&current->released)<0){fprintf(stderr,"final buffer release timeout\n");return -1;}
        wl_buffer_destroy(current->buffer);free(current);s->previous=NULL;
    }
    return 0;
error:
    wl_buffer_destroy(current->buffer);free(current);return -1;
}
void wayland_sink_close(struct wayland_sink *s){
    if(!s)return;
    if(s->previous){wl_buffer_destroy(s->previous->buffer);free(s->previous);}
    if(s->top)xdg_toplevel_destroy(s->top);
    if(s->xdg)xdg_surface_destroy(s->xdg);
    if(s->surface)wl_surface_destroy(s->surface);
    if(s->wm)xdg_wm_base_destroy(s->wm);
    if(s->compositor)wl_compositor_destroy(s->compositor);
    if(s->shm)wl_shm_destroy(s->shm);
    if(s->display)wl_display_disconnect(s->display);
    free(s);
}
