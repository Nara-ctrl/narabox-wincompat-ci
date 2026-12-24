#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <android/hardware_buffer.h>
#include <android/log.h>
#include <jni.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define NARABOX_LOG_TAG "NaraBoxXServer"
#define NARABOX_MAX_AHB_DIM 16384
#define NARABOX_AHB_CPU_USAGE (AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN | AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN)
#define NARABOX_AHB_USAGE (AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | NARABOX_AHB_CPU_USAGE)

static void narabox_load_egl_proc(const char *name, void *dst, size_t dstSize) {
    __eglMustCastToProperFunctionPointerType fn = eglGetProcAddress(name);
    if (dstSize == sizeof(fn)) {
        memcpy(dst, &fn, sizeof(fn));
    }
}

JNIEXPORT jlong JNICALL
Java_com_narabox_wincompat_xserver_Drawable_ahbAllocate(
    JNIEnv *env,
    jclass cls,
    jint width,
    jint height) {
    AHardwareBuffer_Desc desc;
    AHardwareBuffer *buffer = NULL;

    (void)env;
    (void)cls;

    if (width <= 0 || height <= 0 || width > NARABOX_MAX_AHB_DIM || height > NARABOX_MAX_AHB_DIM) {
        return 0;
    }

    memset(&desc, 0, sizeof(desc));
    desc.width = (uint32_t)width;
    desc.height = (uint32_t)height;
    desc.layers = 1U;
    desc.format = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM;
    desc.usage = NARABOX_AHB_USAGE;

    if (AHardwareBuffer_allocate(&desc, &buffer) != 0 || buffer == NULL) {
        return 0;
    }

    AHardwareBuffer_describe(buffer, &desc);
    if (desc.stride != (uint32_t)width) {
        __android_log_print(
            ANDROID_LOG_INFO,
            NARABOX_LOG_TAG,
            "%dx%d stride %u != width: falling back to direct buffer",
            (int)width,
            (int)height,
            desc.stride);
        AHardwareBuffer_release(buffer);
        return 0;
    }

    return (jlong)(uintptr_t)buffer;
}

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_Drawable_ahbGetStride(
    JNIEnv *env,
    jclass cls,
    jlong ahb) {
    AHardwareBuffer *buffer;
    AHardwareBuffer_Desc desc;

    (void)env;
    (void)cls;

    if (ahb == 0) {
        return 0;
    }

    buffer = (AHardwareBuffer *)(uintptr_t)ahb;
    memset(&desc, 0, sizeof(desc));
    AHardwareBuffer_describe(buffer, &desc);
    return (jint)desc.stride;
}

JNIEXPORT jobject JNICALL
Java_com_narabox_wincompat_xserver_Drawable_ahbLock(
    JNIEnv *env,
    jclass cls,
    jlong ahb) {
    AHardwareBuffer *buffer;
    AHardwareBuffer_Desc desc;
    uint64_t byteSize;
    void *ptr = NULL;
    jobject directBuf;

    (void)cls;

    if (ahb == 0) {
        return NULL;
    }

    buffer = (AHardwareBuffer *)(uintptr_t)ahb;
    memset(&desc, 0, sizeof(desc));
    AHardwareBuffer_describe(buffer, &desc);
    if (desc.width == 0 || desc.height == 0 || desc.stride < desc.width) {
        return NULL;
    }

    byteSize = (uint64_t)desc.stride * (uint64_t)desc.height * 4ULL;
    if (byteSize == 0 || byteSize > (uint64_t)INT32_MAX) {
        return NULL;
    }

    if (AHardwareBuffer_lock(buffer, NARABOX_AHB_CPU_USAGE, -1, NULL, &ptr) != 0 || ptr == NULL) {
        return NULL;
    }

    memset(ptr, 0, (size_t)byteSize);
    directBuf = (*env)->NewDirectByteBuffer(env, ptr, (jlong)byteSize);
    if (directBuf == NULL || (*env)->ExceptionCheck(env)) {
        (void)AHardwareBuffer_unlock(buffer, NULL);
        return NULL;
    }

    return directBuf;
}

JNIEXPORT jobject JNICALL
Java_com_narabox_wincompat_xserver_Drawable_ahbSync(
    JNIEnv *env,
    jclass cls,
    jlong ahb,
    jobject data) {
    AHardwareBuffer *buffer;
    void *oldPtr;
    jlong capacity;
    void *newPtr = NULL;
    jobject directBuf;

    (void)cls;

    if (ahb == 0 || data == NULL) {
        return NULL;
    }

    oldPtr = (*env)->GetDirectBufferAddress(env, data);
    capacity = (*env)->GetDirectBufferCapacity(env, data);
    if (oldPtr == NULL || capacity <= 0) {
        return NULL;
    }

    buffer = (AHardwareBuffer *)(uintptr_t)ahb;
    (void)AHardwareBuffer_unlock(buffer, NULL);

    if (AHardwareBuffer_lock(buffer, NARABOX_AHB_CPU_USAGE, -1, NULL, &newPtr) != 0 || newPtr == NULL) {
        __android_log_print(ANDROID_LOG_WARN, NARABOX_LOG_TAG, "AHardwareBuffer relock failed");
        return NULL;
    }

    if (newPtr == oldPtr) {
        return NULL;
    }

    directBuf = (*env)->NewDirectByteBuffer(env, newPtr, capacity);
    if (directBuf == NULL || (*env)->ExceptionCheck(env)) {
        return NULL;
    }

    return directBuf;
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Drawable_ahbRelease(
    JNIEnv *env,
    jclass cls,
    jlong ahb) {
    AHardwareBuffer *buffer;

    (void)env;
    (void)cls;

    if (ahb == 0) {
        return;
    }

    buffer = (AHardwareBuffer *)(uintptr_t)ahb;
    (void)AHardwareBuffer_unlock(buffer, NULL);
    AHardwareBuffer_release(buffer);
}

JNIEXPORT jlong JNICALL
Java_com_narabox_wincompat_xserver_Texture_bindAhb(
    JNIEnv *env,
    jclass cls,
    jlong ahb) {
    EGLDisplay display;
    PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC pfnGetNativeClientBuffer = NULL;
    PFNEGLCREATEIMAGEKHRPROC pfnCreateImage = NULL;
    PFNGLEGLIMAGETARGETTEXTURE2DOESPROC pfnImageTargetTexture2D = NULL;
    EGLClientBuffer clientBuffer;
    EGLImageKHR image;
    const EGLint attrs[] = {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};

    (void)env;
    (void)cls;

    if (ahb == 0) {
        return 0;
    }

    display = eglGetCurrentDisplay();
    if (display == EGL_NO_DISPLAY) {
        return 0;
    }

    narabox_load_egl_proc(
        "eglGetNativeClientBufferANDROID",
        &pfnGetNativeClientBuffer,
        sizeof(pfnGetNativeClientBuffer));
    narabox_load_egl_proc(
        "eglCreateImageKHR",
        &pfnCreateImage,
        sizeof(pfnCreateImage));
    narabox_load_egl_proc(
        "glEGLImageTargetTexture2DOES",
        &pfnImageTargetTexture2D,
        sizeof(pfnImageTargetTexture2D));
    if (pfnGetNativeClientBuffer == NULL || pfnCreateImage == NULL || pfnImageTargetTexture2D == NULL) {
        __android_log_print(ANDROID_LOG_WARN, NARABOX_LOG_TAG, "EGLImage AHB extensions unavailable");
        return 0;
    }

    clientBuffer = pfnGetNativeClientBuffer((const AHardwareBuffer *)(uintptr_t)ahb);
    if (clientBuffer == NULL) {
        return 0;
    }

    image = pfnCreateImage(display, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID, clientBuffer, attrs);
    if (image == EGL_NO_IMAGE_KHR) {
        __android_log_print(ANDROID_LOG_WARN, NARABOX_LOG_TAG, "eglCreateImageKHR failed 0x%x", (unsigned int)eglGetError());
        return 0;
    }

    pfnImageTargetTexture2D(GL_TEXTURE_2D, (GLeglImageOES)image);
    return (jlong)(uintptr_t)image;
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Texture_destroyImage(
    JNIEnv *env,
    jclass cls,
    jlong image) {
    EGLDisplay display;
    PFNEGLDESTROYIMAGEKHRPROC pfnDestroyImage = NULL;

    (void)env;
    (void)cls;

    if (image == 0) {
        return;
    }

    display = eglGetCurrentDisplay();
    if (display == EGL_NO_DISPLAY) {
        return;
    }

    narabox_load_egl_proc(
        "eglDestroyImageKHR",
        &pfnDestroyImage,
        sizeof(pfnDestroyImage));
    if (pfnDestroyImage != NULL) {
        (void)pfnDestroyImage(display, (EGLImageKHR)(uintptr_t)image);
    }
}
