#define _GNU_SOURCE
#include "frame.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

int frame_alloc(struct frame_memory *m, size_t bytes, size_t alignment) {
    *m=(struct frame_memory){.fd=-1};
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    if (alignment<page) alignment=page;
    if (!bytes || !alignment || (alignment & (alignment-1)) || bytes>SIZE_MAX-alignment) {
        errno=EINVAL; return -1;
    }
    m->capacity=(bytes+alignment-1)&~(alignment-1);
    if (m->capacity>INT64_MAX) {errno=EOVERFLOW; return -1;}
    m->fd=memfd_create("cpu-frame",MFD_CLOEXEC|MFD_ALLOW_SEALING);
    if (m->fd<0) return -1;
    if (ftruncate(m->fd,(off_t)m->capacity)<0 ||
        fcntl(m->fd,F_ADD_SEALS,F_SEAL_SHRINK|F_SEAL_GROW|F_SEAL_SEAL)<0) goto error;
    // Reserve an aligned address range, then replace only our own mapping.
    if (m->capacity>SIZE_MAX-alignment) goto error;
    size_t reserve=m->capacity+alignment;
    void *base=mmap(NULL,reserve,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if (base==MAP_FAILED) goto error;
    uintptr_t addr=((uintptr_t)base+alignment-1)&~(uintptr_t)(alignment-1);
    m->pixels=mmap((void*)addr,m->capacity,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_FIXED,m->fd,0);
    if (m->pixels==MAP_FAILED) {munmap(base,reserve);goto error;}
    size_t prefix=addr-(uintptr_t)base, suffix=reserve-prefix-m->capacity;
    if(prefix) munmap(base,prefix);
    if(suffix) munmap((void*)(addr+m->capacity),suffix);
    return 0;
error:
    close(m->fd); m->fd=-1; m->pixels=NULL; return -1;
}
void frame_free(struct frame_memory *m) {
    if (m->pixels && m->pixels!=MAP_FAILED) munmap(m->pixels,m->capacity);
    if (m->fd>=0) close(m->fd);
    *m=(struct frame_memory){.fd=-1};
}
int frame_send(int sock,const struct frame_info *info,int fd) {
    char ancillary[CMSG_SPACE(sizeof(int))]={0};
    struct iovec iov={.iov_base=(void*)info,.iov_len=sizeof(*info)};
    struct msghdr msg={.msg_iov=&iov,.msg_iovlen=1,.msg_control=ancillary,.msg_controllen=sizeof(ancillary)};
    struct cmsghdr *c=CMSG_FIRSTHDR(&msg);
    c->cmsg_level=SOL_SOCKET;c->cmsg_type=SCM_RIGHTS;c->cmsg_len=CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(c),&fd,sizeof(fd));
    return sendmsg(sock,&msg,MSG_NOSIGNAL)==(ssize_t)sizeof(*info)?0:-1;
}
int frame_recv(int sock,struct frame_info *info) {
    char ancillary[CMSG_SPACE(sizeof(int)*4)]={0};
    struct iovec iov={.iov_base=info,.iov_len=sizeof(*info)};
    struct msghdr msg={.msg_iov=&iov,.msg_iovlen=1,.msg_control=ancillary,.msg_controllen=sizeof(ancillary)};
    ssize_t n=recvmsg(sock,&msg,MSG_CMSG_CLOEXEC);
    if(n<=0) return -1;
    int fd=-1, count=0;
    for(struct cmsghdr *c=CMSG_FIRSTHDR(&msg);c;c=CMSG_NXTHDR(&msg,c)){
        if(c->cmsg_level!=SOL_SOCKET||c->cmsg_type!=SCM_RIGHTS) continue;
        size_t num=(c->cmsg_len-CMSG_LEN(0))/sizeof(int);
        for(size_t i=0;i<num;i++){
            int tmp; memcpy(&tmp,(char*)CMSG_DATA(c)+i*sizeof(int),sizeof(tmp));
            if(count++==0) fd=tmp; else close(tmp);
        }
    }
    if(n!=(ssize_t)sizeof(*info)||msg.msg_flags&(MSG_TRUNC|MSG_CTRUNC)||count!=1) {
        if(fd>=0) close(fd);
        errno=EBADMSG; return -1;
    }
    return fd;
}
int frame_validate(int fd,const struct frame_info *i) {
    struct stat st;
    if(i->magic!=FRAME_MAGIC||i->version!=FRAME_VERSION||(i->format!=FORMAT_RGBA8&&i->format!=FORMAT_BGRA8)||i->pattern>1||
       !i->width||!i->height||i->width>16384||i->height>16384||i->stride<4*i->width||i->stride%4||i->offset%4||
       i->offset>i->bytes||i->bytes-i->offset<(uint64_t)i->stride*(i->height-1)+4*i->width||i->bytes>SIZE_MAX||
       fstat(fd,&st)<0||st.st_size<0||(uint64_t)st.st_size<i->bytes) return -1;
    int seals=fcntl(fd,F_GET_SEALS);
    if(seals<0||(seals&(F_SEAL_SHRINK|F_SEAL_GROW))!=(F_SEAL_SHRINK|F_SEAL_GROW)) return -1;
    return 0;
}
