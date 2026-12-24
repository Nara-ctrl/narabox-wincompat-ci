#define _GNU_SOURCE

#include <android/sharedmem.h>
#include <errno.h>
#include <fcntl.h>
#include <jni.h>
#include <linux/memfd.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

#ifndef MFD_CLOEXEC
#define MFD_CLOEXEC 0x0001U
#endif

#ifndef MFD_ALLOW_SEALING
#define MFD_ALLOW_SEALING 0x0002U
#endif

#define NARABOX_ASHMEM_NAME_LEN 256
#define NARABOX_ASHMEM_IOC 0x77
#define NARABOX_ASHMEM_SET_NAME _IOW(NARABOX_ASHMEM_IOC, 1, char[NARABOX_ASHMEM_NAME_LEN])
#define NARABOX_ASHMEM_SET_SIZE _IOW(NARABOX_ASHMEM_IOC, 3, size_t)

static int narabox_memfd_create(const char *name, unsigned int flags) {
#ifdef __NR_memfd_create
    return (int)syscall(__NR_memfd_create, name, flags);
#else
    (void)name;
    (void)flags;
    errno = ENOSYS;
    return -1;
#endif
}

static int narabox_ftruncate_retry(int fd, off_t size) {
    int res;
    do {
        res = ftruncate(fd, size);
    } while (res < 0 && errno == EINTR);
    return res;
}

static int narabox_ashmem_device_create(const char *name, size_t size) {
    char nameBuf[NARABOX_ASHMEM_NAME_LEN];
    int fd;

    fd = open("/dev/ashmem", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        return -1;
    }

    memset(nameBuf, 0, sizeof(nameBuf));
    snprintf(nameBuf, sizeof(nameBuf), "%s", name);

    if (ioctl(fd, (int)NARABOX_ASHMEM_SET_NAME, nameBuf) < 0) {
        close(fd);
        return -1;
    }

    if (ioctl(fd, (int)NARABOX_ASHMEM_SET_SIZE, size) < 0) {
        close(fd);
        return -1;
    }

    return fd;
}

static int narabox_create_shm_fd(const char *name, size_t size) {
    int fd;

    if (name == NULL || name[0] == '\0' || size == 0 || size > (size_t)INT32_MAX) {
        return -1;
    }

    fd = narabox_memfd_create(name, MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (fd < 0 && errno == EINVAL) {
        fd = narabox_memfd_create(name, MFD_CLOEXEC);
    }
    if (fd >= 0) {
        if (narabox_ftruncate_retry(fd, (off_t)size) == 0) {
            return fd;
        }
        close(fd);
    }

    fd = ASharedMemory_create(name, size);
    if (fd >= 0) {
        (void)fcntl(fd, F_SETFD, FD_CLOEXEC);
        return fd;
    }

    return narabox_ashmem_device_create(name, size);
}

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_SysVSharedMemory_ashmemCreateRegion(
    JNIEnv *env,
    jclass cls,
    jint index,
    jlong size) {
    char name[64];

    (void)env;
    (void)cls;

    if (size <= 0 || size > (jlong)INT32_MAX) {
        return -1;
    }

    snprintf(name, sizeof(name), "sysvshm-%d", (int)index);
    return (jint)narabox_create_shm_fd(name, (size_t)size);
}

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_SysVSharedMemory_createMemoryFd(
    JNIEnv *env,
    jclass cls,
    jstring name,
    jint size) {
    char nameBuf[NARABOX_ASHMEM_NAME_LEN];
    const char *namePtr;

    (void)cls;

    if (name == NULL || size <= 0) {
        return -1;
    }

    namePtr = (*env)->GetStringUTFChars(env, name, NULL);
    if (namePtr == NULL) {
        return -1;
    }

    if (namePtr[0] == '\0') {
        (*env)->ReleaseStringUTFChars(env, name, namePtr);
        return -1;
    }

    snprintf(nameBuf, sizeof(nameBuf), "%s", namePtr);
    (*env)->ReleaseStringUTFChars(env, name, namePtr);

    return (jint)narabox_create_shm_fd(nameBuf, (size_t)size);
}

JNIEXPORT jobject JNICALL
Java_com_narabox_wincompat_xserver_SysVSharedMemory_mapSHMSegment(
    JNIEnv *env,
    jclass cls,
    jint fd,
    jlong size,
    jint offset,
    jboolean readonly) {
    int prot;
    void *data;
    jobject buffer;

    (void)cls;

    if (fd < 0 || size <= 0 || size > (jlong)INT32_MAX || offset < 0) {
        return NULL;
    }

    prot = readonly ? PROT_READ : (PROT_READ | PROT_WRITE);
    data = mmap(NULL, (size_t)size, prot, MAP_SHARED, (int)fd, (off_t)offset);
    if (data == MAP_FAILED) {
        return NULL;
    }

    buffer = (*env)->NewDirectByteBuffer(env, data, size);
    if (buffer == NULL || (*env)->ExceptionCheck(env)) {
        (void)munmap(data, (size_t)size);
        return NULL;
    }

    return buffer;
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_SysVSharedMemory_unmapSHMSegment(
    JNIEnv *env,
    jclass cls,
    jobject data,
    jlong size) {
    void *dataAddr;
    jlong capacity;

    (void)cls;

    if (data == NULL || size <= 0) {
        return;
    }

    dataAddr = (*env)->GetDirectBufferAddress(env, data);
    capacity = (*env)->GetDirectBufferCapacity(env, data);
    if (dataAddr == NULL || capacity <= 0 || size > capacity) {
        return;
    }

    (void)munmap(dataAddr, (size_t)size);
}
