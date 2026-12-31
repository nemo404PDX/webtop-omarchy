/* Deterministic overlapping layers, opaque region, transparent hole and
 * translucent stripe. Compare only the synthetic rectangle, not desktop pixels.
 * Uses the existing ext-image-copy-capture fixture's protocol helpers. */
#define main readback_slots_main
#include "readback-slots.c"
#undef main

#define LX 300
#define LY 250
#define UX 340
#define UY 270
#define STRIPE 20
static const uint32_t L0=0xff3159b2,L1=0xffbd4e23,TOP=0xff19df75;
static void init_at(struct tile *t, uint32_t role, int x, int y) {
    t->surface=wl_compositor_create_surface(compositor);
    t->layer=zwlr_layer_shell_v1_get_layer_surface(layer_shell,t->surface,output,role,"webtop-occlusion-test");
    zwlr_layer_surface_v1_add_listener(t->layer,&layer_listener,t);
    zwlr_layer_surface_v1_set_size(t->layer,W,H);
    zwlr_layer_surface_v1_set_anchor(t->layer,ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP|ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT);
    zwlr_layer_surface_v1_set_margin(t->layer,y,0,0,x);
    zwlr_layer_surface_v1_set_exclusive_zone(t->layer,-1);
    wl_surface_commit(t->surface);pump(&t->configured);
}
static void opaque(struct tile* t,int w) {
    struct wl_region* r=wl_compositor_create_region(compositor);
    wl_region_add(r,0,0,w,H);
    wl_surface_set_opaque_region(t->surface,r);wl_region_destroy(r);
}
static void paint_top(struct tile* t) {
    struct buf* b=&t->paints[t->index++];*b=buffer(W,H,W*4,WL_SHM_FORMAT_ARGB8888);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++)
        ((uint32_t*)(b->data+y*b->stride))[x]=x<W/2?TOP:x<W/2+STRIPE?0x80304060:0;
    opaque(t,W/2);
    wl_surface_attach(t->surface,b->buffer,0,0);wl_surface_damage_buffer(t->surface,0,0,W,H);wl_surface_commit(t->surface);
}
static void settle(void) {
    if(wl_display_roundtrip(display)<0)die("commit");
    usleep(900000);
    if(wl_display_roundtrip(display)<0)die("settle");
}
static void check_scene(struct ext_image_capture_source_v1* source,const char* label,uint32_t lower,int ux,bool top) {
    constraints=false;format=UINT32_MAX;ready=false;change_count=0;
    session=ext_image_copy_capture_manager_v1_create_session(capture_manager,source,0);
    ext_image_copy_capture_session_v1_add_listener(session,&session_listener,NULL);pump(&constraints);
    if(width<LX+W||height<LY+H||format==UINT32_MAX)die("capture dimensions");
    struct buf b=buffer(width,height,width*4+64,format);
    struct ext_image_copy_capture_frame_v1* f=ext_image_copy_capture_session_v1_create_frame(session);
    ext_image_copy_capture_frame_v1_add_listener(f,&frame_listener,NULL);
    ext_image_copy_capture_frame_v1_attach_buffer(f,b.buffer);
    ext_image_copy_capture_frame_v1_damage_buffer(f,0,0,width,height);
    ext_image_copy_capture_frame_v1_capture(f);pump(&ready);
    uint64_t hash=1469598103934665603ULL;unsigned exact=0,translucent=0;
    for(int y=LY;y<LY+H;y++)for(int x=LX;x<LX+W;x++) {
        uint32_t got=((uint32_t*)(b.data+y*b.stride))[x]&0xffffff;
        bool covers=top&&x>=ux&&x<ux+W&&y>=UY&&y<UY+H;
        bool stripe=covers&&x>=ux+W/2&&x<ux+W/2+STRIPE;
        uint32_t want=(covers&&x<ux+W/2?TOP:lower)&0xffffff;
        if(!stripe&&got!=want){fprintf(stderr,"%s x=%d y=%d got=%06x want=%06x\n",label,x,y,got,want);die("synthetic scene mismatch");}
        if(stripe){if(got==want||got==(TOP&0xffffff))die("translucent stripe not blended");translucent++;}else exact++;
        hash^=got;hash*=1099511628211ULL;
    }
    for(uint32_t y=0;y<height;y++)for(int x=width*4;x<b.stride;x++)if(b.data[y*b.stride+x]!=0xa5)die("padding overwritten");
    printf("%s exact=%u translucent=%u synthetic_hash=%016llx padding=unchanged\n",label,exact,translucent,(unsigned long long)hash);
    ext_image_copy_capture_frame_v1_destroy(f);ext_image_copy_capture_session_v1_destroy(session);wl_buffer_destroy(b.buffer);munmap(b.data,b.len);
}
int main(void) {
    display=wl_display_connect(NULL);if(!display)die("connect");
    struct wl_registry *r=wl_display_get_registry(display);wl_registry_add_listener(r,&reg_listener,NULL);
    if(wl_display_roundtrip(display)<0||!compositor||!shm||!output||!layer_shell||!source_manager||!capture_manager)die("required protocols");
    struct tile lower={0},upper={0};init_at(&lower,ZWLR_LAYER_SHELL_V1_LAYER_TOP,LX,LY);opaque(&lower,W);paint(&lower,L0);
    init_at(&upper,ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY,UX,UY);paint_top(&upper);settle();
    struct ext_image_capture_source_v1* source=ext_output_image_capture_source_manager_v1_create_source(source_manager,output);
    check_scene(source,"initial-overlap",L0,UX,true);
    paint(&lower,L1);settle();check_scene(source,"changed-under-opaque-and-transparent",L1,UX,true);
    zwlr_layer_surface_v1_set_margin(upper.layer,UY,0,0,UX+40);
    wl_surface_damage_buffer(upper.surface,0,0,W,H);wl_surface_commit(upper.surface);settle();
    check_scene(source,"moved-overlay-uncovered-content",L1,UX+40,true);
    zwlr_layer_surface_v1_destroy(upper.layer);wl_surface_destroy(upper.surface);settle();
    check_scene(source,"removed-overlay",L1,UX+40,false);
    puts("PASS: opaque overlap, transparent hole, translucent blend, moved/removed overlay");
    ext_image_capture_source_v1_destroy(source);wl_display_disconnect(display);return 0;
}
