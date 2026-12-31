/* Synthetic ext-image-copy-capture fixture: two disjoint surface changes,
 * rotating older capture buffers and padded SHM stride. No user pixels retained.
 * Run only in a disposable Webtop session with no other capture client. */
#define _GNU_SOURCE
#include <wayland-client.h>
#include "ext-image-capture-source-v1.h"
#include "ext-image-copy-capture-v1.h"
#include "wlr-layer-shell-unstable-v1.h"
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <poll.h>
#include <time.h>
#include <errno.h>

#define W 140
#define H 90
#define NRECT 128
struct rect { int32_t x,y,w,h; };
struct buf { struct wl_buffer *buffer; uint8_t *data; size_t len; int stride; };
struct slot { struct buf b; bool used; struct rect pending[NRECT]; size_t count; };
struct tile {struct wl_surface *surface; struct zwlr_layer_surface_v1 *layer; bool configured; struct buf paints[4]; unsigned index;};
static struct wl_display *display;
static struct wl_compositor *compositor;
static struct wl_shm *shm;
static struct wl_output *output;
static struct zwlr_layer_shell_v1 *layer_shell;
static struct ext_output_image_capture_source_manager_v1 *source_manager;
static struct ext_image_copy_capture_manager_v1 *capture_manager;
static struct ext_image_copy_capture_session_v1 *session;
static uint32_t width,height,format=UINT32_MAX;
static bool constraints,ready,failed;
static struct rect changes[NRECT]; static size_t change_count;
static void die(const char *s){fprintf(stderr,"FAIL: %s\n",s);exit(1);}
static void pump(bool *done){
    struct timespec start, now; clock_gettime(CLOCK_MONOTONIC,&start);
    while(!*done && !failed){
        while(wl_display_prepare_read(display)!=0) if(wl_display_dispatch_pending(display)<0)die("dispatch pending");
        if(*done||failed){wl_display_cancel_read(display);break;}
        if(wl_display_flush(display)<0 && errno!=EAGAIN){wl_display_cancel_read(display);die("flush");}
        struct pollfd p={.fd=wl_display_get_fd(display),.events=POLLIN}; int r=poll(&p,1,100);
        if(r>0 && (p.revents&POLLIN)){if(wl_display_read_events(display)<0)die("read events");if(wl_display_dispatch_pending(display)<0)die("dispatch");}else wl_display_cancel_read(display);
        clock_gettime(CLOCK_MONOTONIC,&now);if(now.tv_sec-start.tv_sec>10)die("Wayland event timeout");
    }
    if(failed)die("capture or layer failed");
}
static void global(void *data,struct wl_registry *r,uint32_t n,const char *i,uint32_t v){
    (void)data;
    if(!strcmp(i,wl_compositor_interface.name)) compositor=wl_registry_bind(r,n,&wl_compositor_interface,v<4?v:4);
    else if(!strcmp(i,wl_shm_interface.name)) shm=wl_registry_bind(r,n,&wl_shm_interface,1);
    else if(!strcmp(i,wl_output_interface.name)&&!output)output=wl_registry_bind(r,n,&wl_output_interface,1);
    else if(!strcmp(i,zwlr_layer_shell_v1_interface.name))layer_shell=wl_registry_bind(r,n,&zwlr_layer_shell_v1_interface,1);
    else if(!strcmp(i,ext_output_image_capture_source_manager_v1_interface.name))source_manager=wl_registry_bind(r,n,&ext_output_image_capture_source_manager_v1_interface,1);
    else if(!strcmp(i,ext_image_copy_capture_manager_v1_interface.name))capture_manager=wl_registry_bind(r,n,&ext_image_copy_capture_manager_v1_interface,1);
}
static void removed(void *d,struct wl_registry *r,uint32_t n){(void)d;(void)r;(void)n;}
static const struct wl_registry_listener reg_listener={global,removed};
static struct buf buffer(int w,int h,int stride,uint32_t fmt){
    struct buf b={0}; b.stride=stride;b.len=(size_t)stride*h;
    int fd=memfd_create("webtop-slot-fixture",MFD_CLOEXEC);if(fd<0||ftruncate(fd,b.len)<0)die("memfd");
    b.data=mmap(NULL,b.len,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);if(b.data==MAP_FAILED)die("mmap");
    memset(b.data,0xA5,b.len);
    struct wl_shm_pool *p=wl_shm_create_pool(shm,fd,b.len);b.buffer=wl_shm_pool_create_buffer(p,0,w,h,stride,fmt);wl_shm_pool_destroy(p);close(fd);return b;
}
static void configure(void *d,struct zwlr_layer_surface_v1 *s,uint32_t serial,uint32_t w,uint32_t h){
    struct tile *t=d;if(w!=W||h!=H)die("unexpected tile size");zwlr_layer_surface_v1_ack_configure(s,serial);t->configured=true;
}
static void closed(void *d,struct zwlr_layer_surface_v1 *s){(void)d;(void)s;failed=true;}
static const struct zwlr_layer_surface_v1_listener layer_listener={configure,closed};
static void tile_init(struct tile *t,bool right){
    t->surface=wl_compositor_create_surface(compositor);
    t->layer=zwlr_layer_shell_v1_get_layer_surface(layer_shell,t->surface,output,ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY,"webtop-readback-test");
    zwlr_layer_surface_v1_add_listener(t->layer,&layer_listener,t);
    zwlr_layer_surface_v1_set_size(t->layer,W,H);
    zwlr_layer_surface_v1_set_anchor(t->layer,ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP|(right?ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT:ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT));
    zwlr_layer_surface_v1_set_margin(t->layer,72,40,0,40);zwlr_layer_surface_v1_set_exclusive_zone(t->layer,-1);
    wl_surface_commit(t->surface);pump(&t->configured);
}
static void paint(struct tile *t,uint32_t color){
    if(t->index>=4)die("too many fixture paints");
    struct buf *b=&t->paints[t->index++];*b=buffer(W,H,W*4,WL_SHM_FORMAT_XRGB8888);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++)((uint32_t*)(b->data+y*b->stride))[x]=color;
    wl_surface_attach(t->surface,b->buffer,0,0);wl_surface_damage_buffer(t->surface,0,0,W,H);wl_surface_commit(t->surface);
}
static void sz(void *d,struct ext_image_copy_capture_session_v1 *s,uint32_t w,uint32_t h){(void)d;(void)s;width=w;height=h;}
static void fmt(void *d,struct ext_image_copy_capture_session_v1 *s,uint32_t f){(void)d;(void)s;if(f==WL_SHM_FORMAT_XRGB8888)format=f;else if(f==WL_SHM_FORMAT_ARGB8888&&format==UINT32_MAX)format=f;}
static void device(void *d,struct ext_image_copy_capture_session_v1 *s,struct wl_array *a){(void)d;(void)s;(void)a;}
static void dmafmt(void *d,struct ext_image_copy_capture_session_v1 *s,uint32_t f,struct wl_array *a){(void)d;(void)s;(void)f;(void)a;}
static void done(void *d,struct ext_image_copy_capture_session_v1 *s){(void)d;(void)s;constraints=true;}
static void stopped(void *d,struct ext_image_copy_capture_session_v1 *s){(void)d;(void)s;failed=true;}
static const struct ext_image_copy_capture_session_v1_listener session_listener={sz,fmt,device,dmafmt,done,stopped};
static void transform(void *d,struct ext_image_copy_capture_frame_v1 *f,uint32_t t){(void)d;(void)f;if(t!=WL_OUTPUT_TRANSFORM_NORMAL)die("non-normal transform");}
static void damage(void *d,struct ext_image_copy_capture_frame_v1 *f,int32_t x,int32_t y,int32_t w,int32_t h){(void)d;(void)f;if(change_count>=NRECT)die("too many damage rectangles");changes[change_count++]=(struct rect){x,y,w,h};}
static void present(void *d,struct ext_image_copy_capture_frame_v1 *f,uint32_t hi,uint32_t lo,uint32_t ns){(void)d;(void)f;(void)hi;(void)lo;(void)ns;}
static void frame_ready(void *d,struct ext_image_copy_capture_frame_v1 *f){(void)d;(void)f;ready=true;}
static void frame_failed(void *d,struct ext_image_copy_capture_frame_v1 *f,uint32_t reason){(void)d;(void)f;fprintf(stderr,"frame failed %u\n",reason);failed=true;}
static const struct ext_image_copy_capture_frame_v1_listener frame_listener={transform,damage,present,frame_ready,frame_failed};
static size_t count_color(struct buf *b,uint32_t color){size_t result=0;for(uint32_t y=0;y<height;y++){const uint32_t *p=(const uint32_t*)(b->data+y*b->stride);for(uint32_t x=0;x<width;x++)if((p[x]&0xffffff)==(color&0xffffff))result++;}return result;}
static void verify(struct slot *s,uint32_t left,uint32_t right){
    size_t a=count_color(&s->b,left),b=count_color(&s->b,right);
    /* Exact flat colors should cover both 140x90 tiles. */
    if(a<W*H/2||b<W*H/2){fprintf(stderr,"tile counts %zu %zu\n",a,b);die("expected two current colors");}
    for(uint32_t y=0;y<height;y++)for(int x=width*4;x<s->b.stride;x++)if(s->b.data[y*s->b.stride+x]!=0xA5)die("padding overwritten");
    printf(" colors=%zu,%zu padding=unchanged\n",a,b);
}
static void capture(struct slot *slots,int idx,struct tile *change,uint32_t color,uint32_t left,uint32_t right,const char *label){
    struct slot *s=&slots[idx];ready=false;change_count=0;
    struct ext_image_copy_capture_frame_v1 *f=ext_image_copy_capture_session_v1_create_frame(session);
    ext_image_copy_capture_frame_v1_add_listener(f,&frame_listener,NULL);ext_image_copy_capture_frame_v1_attach_buffer(f,s->b.buffer);
    if(!s->used)ext_image_copy_capture_frame_v1_damage_buffer(f,0,0,width,height);
    else for(size_t r=0;r<s->count;r++){struct rect p=s->pending[r];ext_image_copy_capture_frame_v1_damage_buffer(f,p.x,p.y,p.w,p.h);}
    ext_image_copy_capture_frame_v1_capture(f);if(change)paint(change,color);pump(&ready);
    printf("%s slot=%d reused=%d client_rects=%zu output_rects=%zu",label,idx,s->used,s->count,change_count);verify(s,left,right);
    s->count=0;s->used=true;
    for(int i=0;i<3;i++)if(i!=idx&&slots[i].used){if(slots[i].count+change_count>NRECT)die("client damage accumulation overflow");memcpy(slots[i].pending+slots[i].count,changes,change_count*sizeof(struct rect));slots[i].count+=change_count;}
    ext_image_copy_capture_frame_v1_destroy(f);
}
int main(void){
    display=wl_display_connect(NULL);if(!display)die("connect");struct wl_registry *r=wl_display_get_registry(display);wl_registry_add_listener(r,&reg_listener,NULL);if(wl_display_roundtrip(display)<0)die("registry");
    if(!compositor||!shm||!output||!layer_shell||!source_manager||!capture_manager)die("required Wayland protocols missing");
    struct tile left={0},right={0};tile_init(&left,false);tile_init(&right,true);
    const uint32_t L0=0xFF3457B2,R0=0xFFE58D2C,A=0xFFE81A71,B=0xFF08DC91,C=0xFF27BDE9,D=0xFF8C21D4,E=0xFFEE5A13,F=0xFF16A2AD;
    paint(&left,L0);paint(&right,R0);if(wl_display_roundtrip(display)<0)die("paint setup");
    struct ext_image_capture_source_v1 *source=ext_output_image_capture_source_manager_v1_create_source(source_manager,output);
    session=ext_image_copy_capture_manager_v1_create_session(capture_manager,source,0);ext_image_copy_capture_session_v1_add_listener(session,&session_listener,NULL);pump(&constraints);
    if(format==UINT32_MAX||width<400||height<200)die("invalid SHM constraints");
    printf("surface=%ux%u stride=%u\n",width,height,width*4+64);
    struct slot slots[3]={0};for(int i=0;i<3;i++)slots[i].b=buffer(width,height,width*4+64,format);
    capture(slots,0,NULL,0,L0,R0,"initial-full");
    capture(slots,1,&left,A,A,R0,"paint-A-fresh-slot");
    capture(slots,0,&right,B,A,B,"paint-B-older-slot");
    capture(slots,1,&left,C,C,B,"paint-C-older-slot");
    capture(slots,2,&right,D,C,D,"paint-D-new-slot");
    capture(slots,1,&left,E,E,D,"paint-E-warm-older-slot");
    capture(slots,2,&right,F,E,F,"paint-F-warm-older-slot");
    puts("PASS: disjoint changes, rotating reused slots, new slots and padded stride");
    ext_image_copy_capture_session_v1_destroy(session);ext_image_capture_source_v1_destroy(source);wl_display_disconnect(display);return 0;
}
