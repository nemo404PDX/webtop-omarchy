#define _GNU_SOURCE
#include "frame.h"
#include "encoder.h"
#include "wayland_sink.h"
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <vulkan/vulkan.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define VK_CHECK(x) do { VkResult r=(x); if(r!=VK_SUCCESS){fprintf(stderr,"%s: Vulkan %d\n",#x,r);exit(1);} }while(0)
#define CHECK(x) do {if(!(x)){fprintf(stderr,"failed: %s (%s)\n",#x,strerror(errno));exit(1);}}while(0)
static unsigned width=1728,height=1046,frames=60;
static const char *encode_path=NULL;
static bool wayland_output=false;
static VkFormat pixel_vk_format=VK_FORMAT_R8G8B8A8_UNORM;
static uint32_t pixel_format=FORMAT_RGBA8;
static double cpu_time(void){struct timespec t;clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t);return t.tv_sec+t.tv_nsec/1e9;}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static uint32_t rgba(unsigned n){return 0xff000000u | (((n&1)^(pixel_format==FORMAT_BGRA8))?0x000000ffu:0x00ff0000u);}
static void publish_layout(int sock,struct frame_memory *m,unsigned n,uint32_t stride,uint64_t offset,uint32_t pattern){
    struct frame_info i={.magic=FRAME_MAGIC,.version=FRAME_VERSION,.width=width,.height=height,.stride=stride,.format=pixel_format,
      .sequence=n,.bytes=offset+(uint64_t)stride*(height-1)+width*4,.offset=offset,.expected_rgba=rgba(n),.pattern=pattern};
    CHECK(frame_send(sock,&i,m->fd)==0);
    char ack=0; CHECK(recv(sock,&ack,1,0)==1&&ack=='Y');
}
static void publish(int sock,struct frame_memory *m,unsigned n){publish_layout(sock,m,n,width*4,0,0);}
static int consumer(int sock){
    struct wayland_sink *wl=wayland_output?wayland_sink_open():NULL;
    if(wayland_output&&!wl){fprintf(stderr,"could not open Wayland sink\n");return 8;}
    struct encoder *enc=encode_path?encoder_open(encode_path,width,height):NULL;
    if(encode_path&&!enc){fprintf(stderr,"could not start encoder\n");return 5;}
    // Independent consumer maps each descriptor and checks every pixel. Normal
    // sinks acknowledge the current slot; Wayland acknowledges the preceding
    // slot after wl_buffer.release, and releases the final slot before its ack.
    for(unsigned n=0;n<frames;n++){
        struct frame_info i;int fd=frame_recv(sock,&i);
        if(fd<0||frame_validate(fd,&i)<0||i.sequence!=n||i.expected_rgba!=rgba(n)||
           i.format!=pixel_format||i.width!=width||i.height!=height) return 1;
        const uint32_t *pixels=mmap(NULL,i.bytes,PROT_READ,MAP_SHARED,fd,0);
        if(pixels==MAP_FAILED)return 2;
        for(uint32_t y=0;y<i.height;y++)for(uint32_t x=0;x<i.width;x++){
            uint64_t j=(i.offset+(uint64_t)y*i.stride)/4+x;
            uint32_t expected=rgba(n+(i.pattern?(x/64+y/64):0));
            if(pixels[j]!=expected){fprintf(stderr,"frame %u pixel %llu: %08x != %08x\n",n,(unsigned long long)j,pixels[j],expected);return 3;}
        }
        if(wl&&wayland_sink_push(wl,fd,&i,n==frames-1)<0){fprintf(stderr,"Wayland presentation failed\n");return 9;}
        if(enc&&encoder_push(enc,(const uint8_t*)pixels+i.offset,i.stride,n)<0){fprintf(stderr,"encode failed\n");return 6;}
        munmap((void*)pixels,i.bytes);close(fd);
        if(send(sock,"Y",1,MSG_NOSIGNAL)!=1)return 4;
    }
    if(wl)wayland_sink_close(wl);
    return enc&&encoder_finish(enc)<0?7:0;
}
static void egl_probe(int sock){
    struct frame_memory m;
    CHECK(frame_alloc(&m,(size_t)width*height*4,4096)==0);
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);CHECK(d!=EGL_NO_DISPLAY);
    CHECK(eglInitialize(d,NULL,NULL));CHECK(eglBindAPI(EGL_OPENGL_ES_API));
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLConfig conf;EGLint count;
    CHECK(eglChooseConfig(d,attrs,&conf,1,&count)&&count==1);
    EGLint surfattrs[]={EGL_WIDTH,(int)width,EGL_HEIGHT,(int)height,EGL_NONE};
    EGLSurface surf=eglCreatePbufferSurface(d,conf,surfattrs);CHECK(surf!=EGL_NO_SURFACE);
    EGLint ctxattrs[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
    EGLContext ctx=eglCreateContext(d,conf,EGL_NO_CONTEXT,ctxattrs);CHECK(ctx!=EGL_NO_CONTEXT);
    CHECK(eglMakeCurrent(d,surf,surf,ctx));
    printf("EGL renderer: %s\n",glGetString(GL_RENDERER));fflush(stdout);
    glViewport(0,0,width,height);glPixelStorei(GL_PACK_ALIGNMENT,1);
    double start=now();
    for(unsigned n=0;n<frames;n++){
        glClearColor(n&1?1:0,0,n&1?0:1,1);glClear(GL_COLOR_BUFFER_BIT);
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,m.pixels);
        CHECK(glGetError()==GL_NO_ERROR);
        publish(sock,&m,n);
    }
    printf("EGL render/readback/shared consumer: %u frames in %.3fs (%.1f frames/s)\n",frames,now()-start,frames/(now()-start));
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);eglDestroyContext(d,ctx);eglDestroySurface(d,surf);eglTerminate(d);frame_free(&m);
}
static bool has_ext(VkPhysicalDevice pd,const char *name){
    uint32_t n=0;VK_CHECK(vkEnumerateDeviceExtensionProperties(pd,NULL,&n,NULL));
    VkExtensionProperties *p=calloc(n,sizeof(*p));CHECK(p);
    VK_CHECK(vkEnumerateDeviceExtensionProperties(pd,NULL,&n,p));
    bool yes=false;for(uint32_t j=0;j<n;j++)if(!strcmp(p[j].extensionName,name))yes=true;free(p);return yes;
}
static int choose_mem(VkPhysicalDevice pd,uint32_t mask,VkMemoryPropertyFlags want){
    VkPhysicalDeviceMemoryProperties mp;vkGetPhysicalDeviceMemoryProperties(pd,&mp);
    for(uint32_t j=0;j<mp.memoryTypeCount;j++)if((mask&(1u<<j))&&(mp.memoryTypes[j].propertyFlags&want)==want)return j;
    return -1;
}
static VkExternalMemoryFeatureFlags buffer_features(VkPhysicalDevice pd,VkExternalMemoryHandleTypeFlagBits handle){
    VkPhysicalDeviceExternalBufferInfo b={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_BUFFER_INFO,
        .usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT,.handleType=handle};
    VkExternalBufferProperties p={.sType=VK_STRUCTURE_TYPE_EXTERNAL_BUFFER_PROPERTIES};
    vkGetPhysicalDeviceExternalBufferProperties(pd,&b,&p);
    return p.externalMemoryProperties.externalMemoryFeatures;
}
static VkExternalMemoryFeatureFlags image_features(VkPhysicalDevice pd,VkExternalMemoryHandleTypeFlagBits handle,VkImageUsageFlags usage,VkImageTiling tiling){
    VkPhysicalDeviceExternalImageFormatInfo ext={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO,.handleType=handle};
    VkPhysicalDeviceImageFormatInfo2 f={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2,.pNext=&ext,.format=pixel_vk_format,
        .type=VK_IMAGE_TYPE_2D,.tiling=tiling,.usage=usage};
    VkExternalImageFormatProperties e={.sType=VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES};
    VkImageFormatProperties2 p={.sType=VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2,.pNext=&e};
    if(vkGetPhysicalDeviceImageFormatProperties2(pd,&f,&p)!=VK_SUCCESS)return 0;
    return e.externalMemoryProperties.externalMemoryFeatures;
}
static VkShaderModule shader(VkDevice dev,const char *path){
    FILE *f=fopen(path,"rb");CHECK(f);CHECK(fseek(f,0,SEEK_END)==0);long len=ftell(f);CHECK(len>0&&len%4==0);rewind(f);
    uint32_t *code=malloc((size_t)len);CHECK(code);CHECK(fread(code,1,(size_t)len,f)==(size_t)len);fclose(f);
    VkShaderModuleCreateInfo ci={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=(size_t)len,.pCode=code};
    VkShaderModule m;VK_CHECK(vkCreateShaderModule(dev,&ci,NULL,&m));free(code);return m;
}
static void render_shader(int sock,VkPhysicalDevice pd,VkDevice dev,VkQueue queue,uint32_t family,VkDeviceSize alignment,VkImageUsageFlags usage,bool direct,bool import_buffer){
    VkExternalMemoryImageCreateInfo external={.sType=VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO,.handleTypes=VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT};
    VkImageCreateInfo ix={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.pNext=direct?&external:NULL,.imageType=VK_IMAGE_TYPE_2D,.format=pixel_vk_format,
        .extent={width,height,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,.tiling=direct?VK_IMAGE_TILING_LINEAR:VK_IMAGE_TILING_OPTIMAL,
        .usage=usage|(direct?0:VK_IMAGE_USAGE_TRANSFER_SRC_BIT),.sharingMode=VK_SHARING_MODE_EXCLUSIVE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED};
    VkImage im;VK_CHECK(vkCreateImage(dev,&ix,NULL,&im));
    VkMemoryRequirements req;vkGetImageMemoryRequirements(dev,im,&req);
    struct frame_memory m={.fd=-1};VkDeviceMemory mem,buffer_mem=VK_NULL_HANDLE;VkBuffer buffer=VK_NULL_HANDLE;void *mapped=NULL;
    VkSubresourceLayout layout={.rowPitch=width*4,.offset=0};
    PFN_vkGetMemoryHostPointerPropertiesEXT fn=(PFN_vkGetMemoryHostPointerPropertiesEXT)vkGetDeviceProcAddr(dev,"vkGetMemoryHostPointerPropertiesEXT");
    VkImportMemoryHostPointerInfoEXT hi={.sType=VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT,.handleType=VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT};
    VkMemoryAllocateInfo ia={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size};
    if(direct){
        CHECK(fn);CHECK(frame_alloc(&m,req.size,alignment)==0);hi.pHostPointer=m.pixels;
        VkMemoryHostPointerPropertiesEXT h={.sType=VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT};VK_CHECK(fn(dev,hi.handleType,m.pixels,&h));
        int mt=choose_mem(pd,req.memoryTypeBits&h.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);CHECK(mt>=0);
        ia.pNext=&hi;ia.allocationSize=m.capacity;ia.memoryTypeIndex=(uint32_t)mt;
    }else{
        int mt=choose_mem(pd,req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);CHECK(mt>=0);ia.memoryTypeIndex=(uint32_t)mt;
    }
    VK_CHECK(vkAllocateMemory(dev,&ia,NULL,&mem));VK_CHECK(vkBindImageMemory(dev,im,mem,0));
    if(direct){
        VkImageSubresource sub={.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT};vkGetImageSubresourceLayout(dev,im,&sub,&layout);
        CHECK(layout.rowPitch<=UINT32_MAX&&layout.rowPitch>=4*width&&layout.offset+layout.rowPitch*(height-1)+(uint64_t)4*width<=m.capacity);
    }else{
        VkExternalMemoryBufferCreateInfo eb={.sType=VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,.handleTypes=VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT};
        VkBufferCreateInfo bc={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.pNext=import_buffer?&eb:NULL,.size=(VkDeviceSize)width*height*4,.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
        VK_CHECK(vkCreateBuffer(dev,&bc,NULL,&buffer));VkMemoryRequirements br;vkGetBufferMemoryRequirements(dev,buffer,&br);
        CHECK(frame_alloc(&m,br.size,import_buffer?alignment:4096)==0);
        uint32_t mask=br.memoryTypeBits;
        if(import_buffer){
            CHECK(fn);hi.pHostPointer=m.pixels;
            VkMemoryHostPointerPropertiesEXT h={.sType=VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT};VK_CHECK(fn(dev,hi.handleType,m.pixels,&h));mask&=h.memoryTypeBits;
        }
        int mt=choose_mem(pd,mask,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);CHECK(mt>=0);
        VkMemoryAllocateInfo ba={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.pNext=import_buffer?&hi:NULL,.allocationSize=import_buffer?m.capacity:br.size,.memoryTypeIndex=(uint32_t)mt};
        VK_CHECK(vkAllocateMemory(dev,&ba,NULL,&buffer_mem));VK_CHECK(vkBindBufferMemory(dev,buffer,buffer_mem,0));
        if(!import_buffer)VK_CHECK(vkMapMemory(dev,buffer_mem,0,bc.size,0,&mapped));
    }
    // Wayland retains the current image until a later commit; use two
    // shared render targets so slot N is not reused before compositor release.
    struct frame_memory second={.fd=-1};VkImage im2=VK_NULL_HANDLE;VkDeviceMemory mem2=VK_NULL_HANDLE;
    VkSubresourceLayout layout2=layout;
    if(wayland_output){
        CHECK(direct);VK_CHECK(vkCreateImage(dev,&ix,NULL,&im2));VkMemoryRequirements r2;vkGetImageMemoryRequirements(dev,im2,&r2);
        CHECK(frame_alloc(&second,r2.size,alignment)==0);hi.pHostPointer=second.pixels;
        VkMemoryHostPointerPropertiesEXT h2={.sType=VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT};VK_CHECK(fn(dev,hi.handleType,second.pixels,&h2));
        int mt=choose_mem(pd,r2.memoryTypeBits&h2.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);CHECK(mt>=0);
        VkMemoryAllocateInfo a2={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.pNext=&hi,.allocationSize=second.capacity,.memoryTypeIndex=(uint32_t)mt};
        VK_CHECK(vkAllocateMemory(dev,&a2,NULL,&mem2));VK_CHECK(vkBindImageMemory(dev,im2,mem2,0));
        VkImageSubresource sub={.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT};vkGetImageSubresourceLayout(dev,im2,&sub,&layout2);
        CHECK(layout2.rowPitch<=UINT32_MAX&&layout2.rowPitch>=4*width&&layout2.offset+layout2.rowPitch*(height-1)+(uint64_t)4*width<=second.capacity);
    }
    // A real graphics render pass targeting the imported linear image, with
    // a fragment shader that produces a per-pixel verifiable checkerboard.
    VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=im,.viewType=VK_IMAGE_VIEW_TYPE_2D,.format=pixel_vk_format,
        .subresourceRange={.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT,.levelCount=1,.layerCount=1}};
    VkImageView view;VK_CHECK(vkCreateImageView(dev,&vi,NULL,&view));
    VkAttachmentDescription ad={.format=pixel_vk_format,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=direct?VK_IMAGE_LAYOUT_GENERAL:VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
    VkAttachmentReference ar={.attachment=0,.layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&ar};
    VkSubpassDependency dep={.srcSubpass=0,.dstSubpass=VK_SUBPASS_EXTERNAL,.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask=direct?VK_PIPELINE_STAGE_HOST_BIT:VK_PIPELINE_STAGE_TRANSFER_BIT,.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,.dstAccessMask=direct?VK_ACCESS_HOST_READ_BIT:VK_ACCESS_TRANSFER_READ_BIT};
    VkRenderPassCreateInfo rpci={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=1,.pAttachments=&ad,.subpassCount=1,.pSubpasses=&sp,.dependencyCount=1,.pDependencies=&dep};
    VkRenderPass rp;VK_CHECK(vkCreateRenderPass(dev,&rpci,NULL,&rp));
    VkFramebufferCreateInfo fbci={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=rp,.attachmentCount=1,.pAttachments=&view,.width=width,.height=height,.layers=1};
    VkFramebuffer fb;VK_CHECK(vkCreateFramebuffer(dev,&fbci,NULL,&fb));
    VkImageView view2=VK_NULL_HANDLE;VkFramebuffer fb2=VK_NULL_HANDLE;
    if(wayland_output){vi.image=im2;VK_CHECK(vkCreateImageView(dev,&vi,NULL,&view2));fbci.pAttachments=&view2;VK_CHECK(vkCreateFramebuffer(dev,&fbci,NULL,&fb2));}

    VkPushConstantRange pr={.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT,.size=sizeof(uint32_t)};
    VkPipelineLayoutCreateInfo plci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.pushConstantRangeCount=1,.pPushConstantRanges=&pr};
    VkPipelineLayout pl;VK_CHECK(vkCreatePipelineLayout(dev,&plci,NULL,&pl));
    VkShaderModule vert=shader(dev,"/probe/checker.vert.spv"),frag=shader(dev,"/probe/checker.frag.spv");
    VkPipelineShaderStageCreateInfo stages[]={
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=vert,.pName="main"},
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=frag,.pName="main"}};
    VkPipelineVertexInputStateCreateInfo v={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo a={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkViewport viewport={.width=width,.height=height,.minDepth=0,.maxDepth=1};VkRect2D scissor={.extent={width,height}};
    VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.pViewports=&viewport,.scissorCount=1,.pScissors=&scissor};
    VkPipelineRasterizationStateCreateInfo raster={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};
    VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState blend={.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT};
    VkPipelineColorBlendStateCreateInfo cb={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&blend};
    VkGraphicsPipelineCreateInfo gp={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,.pVertexInputState=&v,.pInputAssemblyState=&a,.pViewportState=&vp,.pRasterizationState=&raster,.pMultisampleState=&ms,.pColorBlendState=&cb,.layout=pl,.renderPass=rp};
    VkPipeline pipeline;VK_CHECK(vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&gp,NULL,&pipeline));
    vkDestroyShaderModule(dev,vert,NULL);vkDestroyShaderModule(dev,frag,NULL);
    printf("Shader path: %s; rowPitch=%llu offset=%llu usage=%#x\n",direct?"direct linear shared image":import_buffer?"optimal image + shared-buffer transfer":"optimal image + staging transfer + memcpy",(unsigned long long)layout.rowPitch,(unsigned long long)layout.offset,usage);fflush(stdout);
    VkCommandPoolCreateInfo pc={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,.queueFamilyIndex=family};
    VkCommandPool pool;VK_CHECK(vkCreateCommandPool(dev,&pc,NULL,&pool));VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
    VkCommandBuffer cmd;VK_CHECK(vkAllocateCommandBuffers(dev,&ca,&cmd));
    double start=now(), cpu_start=cpu_time();
    for(unsigned j=0;j<frames;j++){
        VK_CHECK(vkResetCommandBuffer(cmd,0));VkCommandBufferBeginInfo bi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};VK_CHECK(vkBeginCommandBuffer(cmd,&bi));
        bool next=wayland_output&&(j&1);
        VkRenderPassBeginInfo begin={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=rp,.framebuffer=next?fb2:fb,.renderArea={.extent={width,height}}};
        vkCmdBeginRenderPass(cmd,&begin,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
        vkCmdPushConstants(cmd,pl,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(j),&j);vkCmdDraw(cmd,3,1,0,0);vkCmdEndRenderPass(cmd);
        if(!direct){
            VkBufferImageCopy copy={.imageSubresource={.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT,.layerCount=1},.imageExtent={width,height,1}};
            vkCmdCopyImageToBuffer(cmd,im,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buffer,1,&copy);
            VkBufferMemoryBarrier bb={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT,
                .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=buffer,.offset=0,.size=(VkDeviceSize)width*height*4};
            vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&bb,0,NULL);
        }
        VK_CHECK(vkEndCommandBuffer(cmd));VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
        VK_CHECK(vkQueueSubmit(queue,1,&si,VK_NULL_HANDLE));VK_CHECK(vkQueueWaitIdle(queue));if(mapped)memcpy(m.pixels,mapped,(size_t)width*height*4);publish_layout(sock,next?&second:&m,j,(uint32_t)(next?layout2.rowPitch:layout.rowPitch),next?layout2.offset:layout.offset,1);
    }
    double elapsed=now()-start;printf("Vulkan shader draw: %u frames in %.3fs (%.1f frames/s), producer CPU %.3fs (%.3f ms/frame)\n",frames,elapsed,frames/elapsed,cpu_time()-cpu_start,1000*(cpu_time()-cpu_start)/frames);
    vkDestroyCommandPool(dev,pool,NULL);vkDestroyPipeline(dev,pipeline,NULL);vkDestroyPipelineLayout(dev,pl,NULL);if(fb2)vkDestroyFramebuffer(dev,fb2,NULL);vkDestroyFramebuffer(dev,fb,NULL);vkDestroyRenderPass(dev,rp,NULL);if(view2)vkDestroyImageView(dev,view2,NULL);vkDestroyImageView(dev,view,NULL);if(im2)vkDestroyImage(dev,im2,NULL);if(mem2)vkFreeMemory(dev,mem2,NULL);frame_free(&second);vkDestroyImage(dev,im,NULL);vkFreeMemory(dev,mem,NULL);if(mapped)vkUnmapMemory(dev,buffer_mem);if(buffer)vkDestroyBuffer(dev,buffer,NULL);if(buffer_mem)vkFreeMemory(dev,buffer_mem,NULL);frame_free(&m);
}
static void vulkan_probe(int sock,bool request_host,bool direct_image,bool shader_draw){
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="cpu-buffer-probe",.apiVersion=VK_API_VERSION_1_2};
    VkInstanceCreateInfo ic={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
    VkInstance inst;VK_CHECK(vkCreateInstance(&ic,NULL,&inst));
    uint32_t n=0;VK_CHECK(vkEnumeratePhysicalDevices(inst,&n,NULL));CHECK(n);
    VkPhysicalDevice *p=calloc(n,sizeof(*p));CHECK(p);VK_CHECK(vkEnumeratePhysicalDevices(inst,&n,p));
    VkPhysicalDevice pd=VK_NULL_HANDLE;VkPhysicalDeviceProperties props;
    for(uint32_t j=0;j<n;j++){vkGetPhysicalDeviceProperties(p[j],&props);if(props.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU){pd=p[j];break;}}free(p);CHECK(pd);
    printf("Vulkan CPU device: %s\n",props.deviceName);
    bool host_ext=has_ext(pd,VK_EXT_EXTERNAL_MEMORY_HOST_EXTENSION_NAME);
    bool dma_ext=has_ext(pd,VK_EXT_EXTERNAL_MEMORY_DMA_BUF_EXTENSION_NAME);
    bool fd_ext=has_ext(pd,VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME);
    printf("extensions host=%d opaque_fd=%d dma_buf=%d\n",host_ext,fd_ext,dma_ext);
    VkExternalMemoryFeatureFlags features=host_ext?buffer_features(pd,VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT):0;
    printf("buffer external memory flags: host=%#x opaque_fd=%#x dma_buf=%#x (import=0x4 export=0x2)\n",
        features,fd_ext?buffer_features(pd,VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT):0,
        dma_ext?buffer_features(pd,VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT):0);
    VkPhysicalDeviceExternalMemoryHostPropertiesEXT hp={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_MEMORY_HOST_PROPERTIES_EXT};
    VkPhysicalDeviceProperties2 pp={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=host_ext?&hp:NULL};
    vkGetPhysicalDeviceProperties2(pd,&pp);
    VkImageUsageFlags image_usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
    VkExternalMemoryFeatureFlags image_host=host_ext?image_features(pd,VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT,image_usage,VK_IMAGE_TILING_LINEAR):0;
    VkExternalMemoryFeatureFlags image_dma=dma_ext?image_features(pd,VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,image_usage,VK_IMAGE_TILING_LINEAR):0;
    printf("linear render-target external flags: host=%#x dma_buf=%#x\n",image_host,image_dma);
    bool imported=request_host&&((direct_image?image_host:features)&VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT);
    if(request_host&&!imported){fprintf(stderr,"host import unsupported\n");exit(2);}
    uint32_t qn=0;vkGetPhysicalDeviceQueueFamilyProperties(pd,&qn,NULL);CHECK(qn);
    VkQueueFamilyProperties *q=calloc(qn,sizeof(*q));CHECK(q);vkGetPhysicalDeviceQueueFamilyProperties(pd,&qn,q);
    uint32_t family=UINT32_MAX;for(uint32_t j=0;j<qn;j++)if(q[j].queueFlags&VK_QUEUE_GRAPHICS_BIT){family=j;break;}free(q);CHECK(family!=UINT32_MAX);
    float priority=1;VkDeviceQueueCreateInfo qi={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
    const char *exts[]={VK_EXT_EXTERNAL_MEMORY_HOST_EXTENSION_NAME};
    VkDeviceCreateInfo di={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&qi,
        .enabledExtensionCount=imported?1:0,.ppEnabledExtensionNames=imported?exts:NULL};
    VkDevice dev;VK_CHECK(vkCreateDevice(pd,&di,NULL,&dev));VkQueue queue;vkGetDeviceQueue(dev,family,0,&queue);
    if(shader_draw){render_shader(sock,pd,dev,queue,family,hp.minImportedHostPointerAlignment,image_usage,direct_image,request_host&&!direct_image);vkDestroyDevice(dev,NULL);vkDestroyInstance(inst,NULL);return;}
    VkDeviceSize bytes=(VkDeviceSize)width*height*4;
    VkExternalMemoryBufferCreateInfo eb={.sType=VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,.handleTypes=VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT};
    VkBufferCreateInfo bc={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.pNext=imported?&eb:NULL,.size=bytes,.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
    VkBuffer buffer;VK_CHECK(vkCreateBuffer(dev,&bc,NULL,&buffer));VkMemoryRequirements br;vkGetBufferMemoryRequirements(dev,buffer,&br);
    struct frame_memory m; CHECK(frame_alloc(&m,br.size,imported?hp.minImportedHostPointerAlignment:4096)==0);
    uint32_t mask=br.memoryTypeBits;
    VkImportMemoryHostPointerInfoEXT hi={.sType=VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT,
        .handleType=VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT,.pHostPointer=m.pixels};
    if(imported){
        PFN_vkGetMemoryHostPointerPropertiesEXT fn=(PFN_vkGetMemoryHostPointerPropertiesEXT)vkGetDeviceProcAddr(dev,"vkGetMemoryHostPointerPropertiesEXT");CHECK(fn);
        VkMemoryHostPointerPropertiesEXT h={.sType=VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT};
        VK_CHECK(fn(dev,hi.handleType,hi.pHostPointer,&h));mask&=h.memoryTypeBits;
    }
    int mt=choose_mem(pd,mask,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);CHECK(mt>=0);
    VkMemoryAllocateInfo ba={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.pNext=imported?&hi:NULL,
        .allocationSize=imported?m.capacity:br.size,.memoryTypeIndex=(uint32_t)mt};
    VkDeviceMemory bm;VK_CHECK(vkAllocateMemory(dev,&ba,NULL,&bm));VK_CHECK(vkBindBufferMemory(dev,buffer,bm,0));
    void *mapped=NULL; if(!imported)VK_CHECK(vkMapMemory(dev,bm,0,bytes,0,&mapped));
    VkImageCreateInfo ix={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,.format=pixel_vk_format,
        .extent={width,height,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,
        .usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED};
    VkImage image;VK_CHECK(vkCreateImage(dev,&ix,NULL,&image));VkMemoryRequirements ir;vkGetImageMemoryRequirements(dev,image,&ir);
    int imt=choose_mem(pd,ir.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);CHECK(imt>=0);
    VkMemoryAllocateInfo ia={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=ir.size,.memoryTypeIndex=(uint32_t)imt};
    VkDeviceMemory im;VK_CHECK(vkAllocateMemory(dev,&ia,NULL,&im));VK_CHECK(vkBindImageMemory(dev,image,im,0));
    VkCommandPoolCreateInfo pc={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,.queueFamilyIndex=family};
    VkCommandPool pool;VK_CHECK(vkCreateCommandPool(dev,&pc,NULL,&pool));VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
    VkCommandBuffer cmd;VK_CHECK(vkAllocateCommandBuffers(dev,&ca,&cmd));
    VkImageSubresourceRange range={.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT,.levelCount=1,.layerCount=1};
    VkBufferImageCopy copy={.imageSubresource={.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT,.layerCount=1},.imageExtent={width,height,1}};
    printf("Vulkan path: %s; host alignment %llu\n",imported?"imported shared memfd (no application memcpy)":"mapped staging + memcpy",(unsigned long long)hp.minImportedHostPointerAlignment);fflush(stdout);
    double start=now();
    for(unsigned j=0;j<frames;j++){
        VK_CHECK(vkResetCommandBuffer(cmd,0));VkCommandBufferBeginInfo bi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};VK_CHECK(vkBeginCommandBuffer(cmd,&bi));
        VkImageMemoryBarrier ib={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=0,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
            .oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=image,.subresourceRange=range};
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&ib);
        VkClearColorValue color={.float32={j&1?1:0,0,j&1?0:1,1}};vkCmdClearColorImage(cmd,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&color,1,&range);
        ib.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;ib.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;ib.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;ib.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&ib);
        vkCmdCopyImageToBuffer(cmd,image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buffer,1,&copy);
        VkBufferMemoryBarrier bb={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT,
            .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=buffer,.offset=0,.size=bytes};
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&bb,0,NULL);
        VK_CHECK(vkEndCommandBuffer(cmd));VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
        VK_CHECK(vkQueueSubmit(queue,1,&si,VK_NULL_HANDLE));VK_CHECK(vkQueueWaitIdle(queue));
        if(!imported)memcpy(m.pixels,mapped,bytes);
        publish(sock,&m,j);
    }
    double elapsed=now()-start;
    printf("Vulkan clear/copy/shared consumer: %u frames in %.3fs (%.1f frames/s)\n",frames,elapsed,frames/elapsed);
    vkDestroyCommandPool(dev,pool,NULL);vkDestroyImage(dev,image,NULL);vkFreeMemory(dev,im,NULL);if(mapped)vkUnmapMemory(dev,bm);
    vkDestroyBuffer(dev,buffer,NULL);vkFreeMemory(dev,bm,NULL);frame_free(&m);vkDestroyDevice(dev,NULL);vkDestroyInstance(inst,NULL);
}
int main(int argc,char **argv){
    if(argc<2||argc>6){fprintf(stderr,"Usage: cpu-buffer-probe egl|vk-copy|vk-host|vk-host-image|vk-draw-copy|vk-draw-host [width height frames [output.h264|wayland]]\n");return 2;}
    if(argc>2)width=strtoul(argv[2],NULL,10);
    if(argc>3)height=strtoul(argv[3],NULL,10);
    if(argc>4)frames=strtoul(argv[4],NULL,10);
    if(argc>5){if(!strcmp(argv[5],"wayland")){wayland_output=true;pixel_format=FORMAT_BGRA8;pixel_vk_format=VK_FORMAT_B8G8R8A8_UNORM;if(strcmp(argv[1],"vk-host-image")){fprintf(stderr,"Wayland output requires the two-slot vk-host-image mode\n");return 2;}}else encode_path=argv[5];}
    CHECK(width&&height&&width<=8192&&height<=8192&&frames&&frames<=1000);
    int fds[2];CHECK(socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,fds)==0);
    pid_t child=fork();CHECK(child>=0);
    if(!child){close(fds[0]);int result=consumer(fds[1]);close(fds[1]);_exit(result);}
    close(fds[1]);
    if(!strcmp(argv[1],"egl"))egl_probe(fds[0]);
    else if(!strcmp(argv[1],"vk-copy"))vulkan_probe(fds[0],false,false,false);
    else if(!strcmp(argv[1],"vk-host"))vulkan_probe(fds[0],true,false,false);
    else if(!strcmp(argv[1],"vk-host-image"))vulkan_probe(fds[0],true,true,true);
    else if(!strcmp(argv[1],"vk-draw-copy"))vulkan_probe(fds[0],false,false,true);
    else if(!strcmp(argv[1],"vk-draw-host"))vulkan_probe(fds[0],true,false,true);
    else {fprintf(stderr,"unknown renderer\n");close(fds[0]);waitpid(child,NULL,0);return 2;}
    close(fds[0]);int st;struct rusage ru;CHECK(wait4(child,&st,0,&ru)==child&&WIFEXITED(st)&&WEXITSTATUS(st)==0);
    double c=ru.ru_utime.tv_sec+ru.ru_stime.tv_sec+(ru.ru_utime.tv_usec+ru.ru_stime.tv_usec)/1e6;
    printf("Consumer CPU %.3fs (%.3f ms/frame, including startup/flush)\n",c,1000*c/frames);
    puts("PASS: separate process received and validated every pixel of every frame");
}
