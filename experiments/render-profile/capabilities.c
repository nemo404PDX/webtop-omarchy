// Query the actual GLES/EGL software driver and Vulkan external-memory
// compatibility. Absence of a legal handle type is not a reason to fake one.
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <vulkan/vulkan.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool has_egl(const char *s,const char *e){size_t n=strlen(e);if(!s)return false;for(const char *p=s;(p=strstr(p,e));p+=n)if((p==s||p[-1]==' ')&&(p[n]==' '||p[n]==0))return true;return false;}
static bool has_gl(const char *e){GLint n;glGetIntegerv(GL_NUM_EXTENSIONS,&n);for(GLint i=0;i<n;i++)if(!strcmp((const char*)glGetStringi(GL_EXTENSIONS,i),e))return true;return false;}
static void print_props(VkPhysicalDevice pd,VkExternalMemoryHandleTypeFlagBits h,VkImageTiling tiling,const char *name){
    VkPhysicalDeviceExternalImageFormatInfo ext={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO,.handleType=h};
    VkPhysicalDeviceImageFormatInfo2 f={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2,.pNext=&ext,.format=VK_FORMAT_B8G8R8A8_UNORM,.type=VK_IMAGE_TYPE_2D,.tiling=tiling,.usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT};
    VkExternalImageFormatProperties x={.sType=VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES};VkImageFormatProperties2 p={.sType=VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2,.pNext=&x};
    VkResult r=vkGetPhysicalDeviceImageFormatProperties2(pd,&f,&p);
    printf("Vulkan %s %s: result=%d features=0x%x compatible=0x%x exportFromImported=0x%x\n",name,tiling==VK_IMAGE_TILING_LINEAR?"linear":"optimal",r,x.externalMemoryProperties.externalMemoryFeatures,x.externalMemoryProperties.compatibleHandleTypes,x.externalMemoryProperties.exportFromImportedHandleTypes);
}
int main(void){
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);if(d==EGL_NO_DISPLAY||!eglInitialize(d,NULL,NULL)||!eglBindAPI(EGL_OPENGL_ES_API))return 1;
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE},count;EGLConfig cfg;
    if(!eglChooseConfig(d,attrs,&cfg,1,&count)||count!=1)return 2;
    EGLint surface[]={EGL_WIDTH,64,EGL_HEIGHT,64,EGL_NONE},context[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    EGLSurface surf=eglCreatePbufferSurface(d,cfg,surface);EGLContext ctx=eglCreateContext(d,cfg,EGL_NO_CONTEXT,context);
    if(surf==EGL_NO_SURFACE||ctx==EGL_NO_CONTEXT||!eglMakeCurrent(d,surf,surf,ctx))return 3;
    printf("GLES renderer: %s; version: %s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
    const char *ee[]={"EGL_EXT_image_dma_buf_import","EGL_EXT_image_dma_buf_import_modifiers","EGL_MESA_image_dma_buf_export","EGL_MESA_drm_image","EGL_EXT_platform_device"};
    for(size_t i=0;i<sizeof(ee)/sizeof(*ee);i++)printf("%s=%d\n",ee[i],has_egl(eglQueryString(d,EGL_EXTENSIONS),ee[i]));
    const char *ge[]={"GL_EXT_memory_object","GL_EXT_memory_object_fd","GL_EXT_external_buffer","GL_EXT_buffer_storage","GL_OES_EGL_image","GL_EXT_read_format_bgra","GL_EXT_semaphore","GL_EXT_semaphore_fd"};
    for(size_t i=0;i<sizeof(ge)/sizeof(*ge);i++)printf("%s=%d\n",ge[i],has_gl(ge[i]));
    unsigned char gl_uuid[16]={0},gl_driver[16]={0};
    if(has_gl("GL_EXT_memory_object")){
        PFNGLGETUNSIGNEDBYTEVEXTPROC get=(PFNGLGETUNSIGNEDBYTEVEXTPROC)eglGetProcAddress("glGetUnsignedBytevEXT");
        PFNGLGETUNSIGNEDBYTEI_VEXTPROC geti=(PFNGLGETUNSIGNEDBYTEI_VEXTPROC)eglGetProcAddress("glGetUnsignedBytei_vEXT");
        GLint count=0;glGetIntegerv(GL_NUM_DEVICE_UUIDS_EXT,&count);if(get&&geti&&count){geti(GL_DEVICE_UUID_EXT,0,gl_uuid);get(GL_DRIVER_UUID_EXT,gl_driver);}
        printf("GLES device UUIDs=%d\n",count);
    }
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);eglDestroyContext(d,ctx);eglDestroySurface(d,surf);eglTerminate(d);
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_2};VkInstanceCreateInfo ci={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};VkInstance in;if(vkCreateInstance(&ci,NULL,&in)!=VK_SUCCESS)return 4;
    uint32_t n=0;vkEnumeratePhysicalDevices(in,&n,NULL);if(!n)return 5;VkPhysicalDevice *p=calloc(n,sizeof(*p));if(!p)return 6;vkEnumeratePhysicalDevices(in,&n,p);
    VkPhysicalDevice pd=VK_NULL_HANDLE;VkPhysicalDeviceProperties props;for(uint32_t i=0;i<n;i++){vkGetPhysicalDeviceProperties(p[i],&props);if(props.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU){pd=p[i];break;}}free(p);if(!pd)return 7;
    printf("Vulkan CPU: %s\n",props.deviceName);
    VkPhysicalDeviceIDProperties id={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES};VkPhysicalDeviceProperties2 p2={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&id};vkGetPhysicalDeviceProperties2(pd,&p2);
    printf("GLES/Vulkan device UUID match=%d driver UUID match=%d\n",memcmp(gl_uuid,id.deviceUUID,16)==0,memcmp(gl_driver,id.driverUUID,16)==0);
    VkPhysicalDeviceExternalSemaphoreInfo si={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_SEMAPHORE_INFO,.handleType=VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT};VkExternalSemaphoreProperties sp={.sType=VK_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_PROPERTIES};vkGetPhysicalDeviceExternalSemaphoreProperties(pd,&si,&sp);printf("Vulkan opaque FD semaphore: features=0x%x compatible=0x%x\n",sp.externalSemaphoreFeatures,sp.compatibleHandleTypes);
    for(int t=0;t<2;t++){VkImageTiling tiling=t?VK_IMAGE_TILING_OPTIMAL:VK_IMAGE_TILING_LINEAR;print_props(pd,VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT,tiling,"HOST_ALLOCATION");print_props(pd,VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT,tiling,"OPAQUE_FD");print_props(pd,VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,tiling,"DMA_BUF");}
    vkDestroyInstance(in,NULL);return 0;
}
