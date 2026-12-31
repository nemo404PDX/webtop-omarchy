// Opt-in GL call timing for the exact Hyprland process. No arguments, pixels
// or identifiers are captured, other than readback dimensions/format/type.
#define _GNU_SOURCE
#include <GLES3/gl3.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <inttypes.h>

static FILE *trace;
static uint64_t ns(clockid_t clock) {
    struct timespec t;
    if (clock_gettime(clock, &t)) return 0;
    return (uint64_t)t.tv_sec * 1000000000ULL + t.tv_nsec;
}
static void write_event(const char *name, uint64_t w, uint64_t cpu, int width,
                        int height, unsigned format, unsigned type) {
    if (!trace) return;
    int saved = errno;
    uint64_t end = ns(CLOCK_MONOTONIC), cend = ns(CLOCK_PROCESS_CPUTIME_ID);
    fprintf(trace, "%" PRIu64 ",%s,%.3f,%.3f,%d,%d,%u,%u\n", w, name,
            (end-w)/1000.0, (cend-cpu)/1000.0, width, height, format, type);
    errno = saved;
}
__attribute__((constructor)) static void init(void) {
    char exe[4096];
    ssize_t len = readlink("/proc/self/exe", exe, sizeof(exe)-1);
    if (len <= 0) return;
    exe[len] = 0;
    const char *base = strrchr(exe, '/');
    if (!base || strcmp(base+1, "Hyprland") != 0) return;
    const char *name = getenv("WEBTOP_GL_PROFILE_FILE");
    if (name && *name) {
        trace = fopen(name, "w");
        if (trace) {
            setvbuf(trace, NULL, _IOLBF, 0);
            fputs("start_ns,event,wall_us,process_cpu_us,width,height,format,type\n", trace);
        }
    }
    // Do not inject the tracer into the desktop's child applications.
    unsetenv("LD_PRELOAD");
}
__attribute__((destructor)) static void fini(void) { if (trace) fclose(trace); }
void glFinish(void) {
    static void (*real)(void);
    if (!real) real = dlsym(RTLD_NEXT, "glFinish");
    if (!trace) {real(); return;}
    uint64_t w=ns(CLOCK_MONOTONIC), c=ns(CLOCK_PROCESS_CPUTIME_ID);
    real(); write_event("finish",w,c,0,0,0,0);
}
void glFlush(void) {
    static void (*real)(void);
    if (!real) real = dlsym(RTLD_NEXT, "glFlush");
    if (!trace) {real(); return;}
    uint64_t w=ns(CLOCK_MONOTONIC), c=ns(CLOCK_PROCESS_CPUTIME_ID);
    real(); write_event("flush",w,c,0,0,0,0);
}
void glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format,
                  GLenum type, void *pixels) {
    static void (*real)(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void*);
    if (!real) real = dlsym(RTLD_NEXT, "glReadPixels");
    if (!trace) {real(x,y,width,height,format,type,pixels); return;}
    uint64_t w=ns(CLOCK_MONOTONIC), c=ns(CLOCK_PROCESS_CPUTIME_ID);
    real(x,y,width,height,format,type,pixels);
    write_event("readpixels",w,c,width,height,format,type);
}
