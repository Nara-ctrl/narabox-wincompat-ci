#define _GNU_SOURCE

#include <errno.h>
#include <jni.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#define NARABOX_MAX_EVENTS 16
#define NARABOX_MAX_FDS 32
#define NARABOX_LISTEN_BACKLOG 128

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_XConnectorEpoll_createAFUnixSocket(
    JNIEnv *env,
    jobject obj,
    jstring path) {
    struct sockaddr_un serverAddr;
    const char *pathPtr;
    size_t pathLen;
    socklen_t addrLen;
    int fd;

    (void)obj;

    if (path == NULL) {
        return -1;
    }

    pathPtr = (*env)->GetStringUTFChars(env, path, NULL);
    if (pathPtr == NULL) {
        return -1;
    }

    pathLen = strlen(pathPtr);
    if (pathLen == 0 || pathPtr[0] != '/' || pathLen >= sizeof(serverAddr.sun_path)) {
        (*env)->ReleaseStringUTFChars(env, path, pathPtr);
        return -1;
    }

    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sun_family = AF_UNIX;
    memcpy(serverAddr.sun_path, pathPtr, pathLen);
    (*env)->ReleaseStringUTFChars(env, path, pathPtr);

    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return -1;
    }

    (void)unlink(serverAddr.sun_path);
    addrLen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + pathLen + 1U);
    if (bind(fd, (const struct sockaddr *)&serverAddr, addrLen) < 0) {
        close(fd);
        return -1;
    }

    (void)chmod(serverAddr.sun_path, 0600);

    if (listen(fd, NARABOX_LISTEN_BACKLOG) < 0) {
        close(fd);
        (void)unlink(serverAddr.sun_path);
        return -1;
    }

    return (jint)fd;
}

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_XConnectorEpoll_createEpollFd(
    JNIEnv *env,
    jobject obj) {
    (void)env;
    (void)obj;
    return (jint)epoll_create1(EPOLL_CLOEXEC);
}

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_XConnectorEpoll_createEventFd(
    JNIEnv *env,
    jobject obj) {
    (void)env;
    (void)obj;
    return (jint)eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_XConnectorEpoll_closeFd(
    JNIEnv *env,
    jclass cls,
    jint fd) {
    (void)env;
    (void)cls;
    if (fd >= 0) {
        close((int)fd);
    }
}

JNIEXPORT jboolean JNICALL
Java_com_narabox_wincompat_xserver_XConnectorEpoll_addFdToEpoll(
    JNIEnv *env,
    jobject obj,
    jint epollFd,
    jint fd) {
    struct epoll_event event;

    (void)env;
    (void)obj;

    if (epollFd < 0 || fd < 0) {
        return JNI_FALSE;
    }

    memset(&event, 0, sizeof(event));
    event.data.fd = (int)fd;
    event.events = EPOLLIN;

    if (epoll_ctl((int)epollFd, EPOLL_CTL_ADD, (int)fd, &event) < 0) {
        return JNI_FALSE;
    }

    return JNI_TRUE;
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_XConnectorEpoll_removeFdFromEpoll(
    JNIEnv *env,
    jobject obj,
    jint epollFd,
    jint fd) {
    (void)env;
    (void)obj;

    if (epollFd < 0 || fd < 0) {
        return;
    }

    (void)epoll_ctl((int)epollFd, EPOLL_CTL_DEL, (int)fd, NULL);
}

JNIEXPORT jboolean JNICALL
Java_com_narabox_wincompat_xserver_XConnectorEpoll_doEpollIndefinitely(
    JNIEnv *env,
    jobject obj,
    jint epollFd,
    jint serverFd,
    jboolean addClientToEpoll) {
    struct epoll_event events[NARABOX_MAX_EVENTS];
    jclass cls;
    jmethodID handleNewConnection;
    jmethodID handleExistingConnection;
    int numFds;
    int i;

    if (obj == NULL || epollFd < 0 || serverFd < 0) {
        return JNI_FALSE;
    }

    cls = (*env)->GetObjectClass(env, obj);
    if (cls == NULL || (*env)->ExceptionCheck(env)) {
        return JNI_FALSE;
    }

    handleNewConnection = (*env)->GetMethodID(env, cls, "handleNewConnection", "(I)V");
    if (handleNewConnection == NULL || (*env)->ExceptionCheck(env)) {
        (*env)->DeleteLocalRef(env, cls);
        return JNI_FALSE;
    }

    handleExistingConnection = (*env)->GetMethodID(env, cls, "handleExistingConnection", "(I)V");
    if (handleExistingConnection == NULL || (*env)->ExceptionCheck(env)) {
        (*env)->DeleteLocalRef(env, cls);
        return JNI_FALSE;
    }

    numFds = epoll_wait((int)epollFd, events, NARABOX_MAX_EVENTS, -1);
    if (numFds < 0) {
        int err = errno;
        (*env)->DeleteLocalRef(env, cls);
        return err == EINTR ? JNI_TRUE : JNI_FALSE;
    }

    for (i = 0; i < numFds; i++) {
        if (events[i].data.fd == (int)serverFd) {
            int clientFd;

            if (events[i].events & (EPOLLERR | EPOLLHUP)) {
                (*env)->DeleteLocalRef(env, cls);
                return JNI_FALSE;
            }

            do {
                clientFd = accept4((int)serverFd, NULL, NULL, SOCK_CLOEXEC);
            } while (clientFd < 0 && errno == EINTR);

            if (clientFd >= 0) {
                if (addClientToEpoll) {
                    struct epoll_event clientEvent;
                    memset(&clientEvent, 0, sizeof(clientEvent));
                    clientEvent.data.fd = clientFd;
                    clientEvent.events = EPOLLIN;

                    if (epoll_ctl((int)epollFd, EPOLL_CTL_ADD, clientFd, &clientEvent) == 0) {
                        (*env)->CallVoidMethod(env, obj, handleNewConnection, (jint)clientFd);
                    } else {
                        close(clientFd);
                    }
                } else {
                    (*env)->CallVoidMethod(env, obj, handleNewConnection, (jint)clientFd);
                }

                if ((*env)->ExceptionCheck(env)) {
                    (*env)->DeleteLocalRef(env, cls);
                    return JNI_FALSE;
                }
            }
        } else if (events[i].events & (EPOLLIN | EPOLLERR | EPOLLHUP)) {
            (*env)->CallVoidMethod(env, obj, handleExistingConnection, (jint)events[i].data.fd);
            if ((*env)->ExceptionCheck(env)) {
                (*env)->DeleteLocalRef(env, cls);
                return JNI_FALSE;
            }
        }
    }

    (*env)->DeleteLocalRef(env, cls);
    return JNI_TRUE;
}

JNIEXPORT jboolean JNICALL
Java_com_narabox_wincompat_xserver_XConnectorEpoll_waitForSocketRead(
    JNIEnv *env,
    jobject obj,
    jint clientFd,
    jint shutdownFd) {
    struct pollfd pfds[2];
    int res;

    if (obj == NULL || clientFd < 0 || shutdownFd < 0) {
        return JNI_FALSE;
    }

    pfds[0].fd = (int)clientFd;
    pfds[0].events = POLLIN;
    pfds[0].revents = 0;

    pfds[1].fd = (int)shutdownFd;
    pfds[1].events = POLLIN;
    pfds[1].revents = 0;

    res = poll(pfds, 2, -1);
    if (res < 0) {
        return errno == EINTR ? JNI_TRUE : JNI_FALSE;
    }

    if (pfds[1].revents & (POLLIN | POLLERR | POLLHUP | POLLNVAL)) {
        return JNI_FALSE;
    }

    if (pfds[0].revents & POLLNVAL) {
        return JNI_FALSE;
    }

    if (pfds[0].revents & (POLLIN | POLLERR | POLLHUP)) {
        jclass cls;
        jmethodID handleExistingConnection;
        jboolean hasExc;

        cls = (*env)->GetObjectClass(env, obj);
        if (cls == NULL || (*env)->ExceptionCheck(env)) {
            return JNI_FALSE;
        }

        handleExistingConnection = (*env)->GetMethodID(env, cls, "handleExistingConnection", "(I)V");
        if (handleExistingConnection == NULL || (*env)->ExceptionCheck(env)) {
            (*env)->DeleteLocalRef(env, cls);
            return JNI_FALSE;
        }

        (*env)->CallVoidMethod(env, obj, handleExistingConnection, clientFd);
        hasExc = (*env)->ExceptionCheck(env);
        (*env)->DeleteLocalRef(env, cls);
        if (hasExc) {
            return JNI_FALSE;
        }
    }

    return JNI_TRUE;
}

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_ClientSocket_read(
    JNIEnv *env,
    jobject obj,
    jint fd,
    jobject data,
    jint offset,
    jint length) {
    uint8_t *dataAddr;
    jlong capacity;
    ssize_t bytesRead;

    (void)obj;

    if (fd < 0 || data == NULL || offset < 0 || length < 0) {
        return -1;
    }

    dataAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, data);
    capacity = (*env)->GetDirectBufferCapacity(env, data);
    if (dataAddr == NULL || capacity < 0 || (jlong)offset > capacity || (jlong)length > capacity - (jlong)offset) {
        return -1;
    }

    if (length == 0) {
        return 0;
    }

    do {
        bytesRead = read((int)fd, dataAddr + (size_t)offset, (size_t)length);
    } while (bytesRead < 0 && errno == EINTR);

    if (bytesRead < 0) {
        return -1;
    }

    return (jint)bytesRead;
}

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_ClientSocket_write(
    JNIEnv *env,
    jobject obj,
    jint fd,
    jobject data,
    jint length) {
    const uint8_t *dataAddr;
    jlong capacity;
    ssize_t bytesWritten;

    (void)obj;

    if (fd < 0 || data == NULL || length < 0) {
        return -1;
    }

    dataAddr = (const uint8_t *)(*env)->GetDirectBufferAddress(env, data);
    capacity = (*env)->GetDirectBufferCapacity(env, data);
    if (dataAddr == NULL || capacity < 0 || (jlong)length > capacity) {
        return -1;
    }

    if (length == 0) {
        return 0;
    }

    do {
        bytesWritten = write((int)fd, dataAddr, (size_t)length);
    } while (bytesWritten < 0 && errno == EINTR);

    if (bytesWritten < 0) {
        return -1;
    }

    return (jint)bytesWritten;
}

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_ClientSocket_recvAncillaryMsg(
    JNIEnv *env,
    jobject obj,
    jint clientFd,
    jobject data,
    jint offset,
    jint length) {
    uint8_t *dataAddr;
    jlong capacity;
    struct iovec iov;
    union {
        struct cmsghdr align;
        unsigned char buf[CMSG_SPACE(NARABOX_MAX_FDS * sizeof(int))];
    } ctrl;
    struct msghdr msg;
    struct cmsghdr *cmsg;
    ssize_t bytesRead;
    jclass cls = NULL;
    jmethodID addAncillaryFd = NULL;
    int callbackFailed = 0;

    if (obj == NULL || clientFd < 0 || data == NULL || offset < 0 || length < 0) {
        return -1;
    }

    dataAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, data);
    capacity = (*env)->GetDirectBufferCapacity(env, data);
    if (dataAddr == NULL || capacity < 0 || (jlong)offset > capacity || (jlong)length > capacity - (jlong)offset) {
        return -1;
    }

    if (length == 0) {
        return 0;
    }

    memset(&ctrl, 0, sizeof(ctrl));
    memset(&msg, 0, sizeof(msg));
    iov.iov_base = dataAddr + (size_t)offset;
    iov.iov_len = (size_t)length;
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = ctrl.buf;
    msg.msg_controllen = sizeof(ctrl.buf);

    do {
        bytesRead = recvmsg((int)clientFd, &msg, MSG_CMSG_CLOEXEC);
    } while (bytesRead < 0 && errno == EINTR);

    if (bytesRead < 0) {
        return -1;
    }

    for (cmsg = CMSG_FIRSTHDR(&msg); cmsg != NULL; cmsg = CMSG_NXTHDR(&msg, cmsg)) {
        if (cmsg->cmsg_level == SOL_SOCKET && cmsg->cmsg_type == SCM_RIGHTS) {
            size_t cmsgLen = (size_t)cmsg->cmsg_len;
            size_t hdrLen = (size_t)CMSG_LEN(0);
            if (cmsgLen > hdrLen) {
                size_t numFds = (cmsgLen - hdrLen) / sizeof(int);
                const unsigned char *fdBytes = CMSG_DATA(cmsg);
                size_t i;

                if (!callbackFailed && addAncillaryFd == NULL) {
                    cls = (*env)->GetObjectClass(env, obj);
                    if (cls == NULL || (*env)->ExceptionCheck(env)) {
                        callbackFailed = 1;
                    } else {
                        addAncillaryFd = (*env)->GetMethodID(env, cls, "addAncillaryFd", "(I)V");
                        if (addAncillaryFd == NULL || (*env)->ExceptionCheck(env)) {
                            callbackFailed = 1;
                        }
                    }
                }

                for (i = 0; i < numFds; i++) {
                    int ancillaryFd = -1;
                    memcpy(&ancillaryFd, fdBytes + i * sizeof(int), sizeof(int));
                    if (callbackFailed) {
                        if (ancillaryFd >= 0) {
                            close(ancillaryFd);
                        }
                    } else {
                        (*env)->CallVoidMethod(env, obj, addAncillaryFd, (jint)ancillaryFd);
                        if ((*env)->ExceptionCheck(env)) {
                            callbackFailed = 1;
                        }
                    }
                }
            }
        }
    }

    if (cls != NULL) {
        (*env)->DeleteLocalRef(env, cls);
    }

    if (callbackFailed) {
        return -1;
    }

    return (jint)bytesRead;
}

JNIEXPORT jint JNICALL
Java_com_narabox_wincompat_xserver_ClientSocket_sendAncillaryMsg(
    JNIEnv *env,
    jobject obj,
    jint clientFd,
    jobject data,
    jint length,
    jint ancillaryFd) {
    uint8_t *dataAddr;
    jlong capacity;
    struct iovec iov;
    union {
        struct cmsghdr align;
        unsigned char buf[CMSG_SPACE(sizeof(int))];
    } ctrl;
    struct msghdr msg;
    struct cmsghdr *cmsg;
    int fdVal;
    ssize_t bytesSent;

    (void)obj;

    if (clientFd < 0 || ancillaryFd < 0 || data == NULL || length < 0) {
        return -1;
    }

    dataAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, data);
    capacity = (*env)->GetDirectBufferCapacity(env, data);
    if (dataAddr == NULL || capacity < 0 || (jlong)length > capacity) {
        return -1;
    }

    if (length == 0) {
        return 0;
    }

    memset(&ctrl, 0, sizeof(ctrl));
    memset(&msg, 0, sizeof(msg));
    iov.iov_base = dataAddr;
    iov.iov_len = (size_t)length;
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = ctrl.buf;
    msg.msg_controllen = sizeof(ctrl.buf);

    cmsg = CMSG_FIRSTHDR(&msg);
    if (cmsg == NULL) {
        return -1;
    }

    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type = SCM_RIGHTS;
    cmsg->cmsg_len = CMSG_LEN(sizeof(int));
    fdVal = (int)ancillaryFd;
    memcpy(CMSG_DATA(cmsg), &fdVal, sizeof(int));

    do {
        bytesSent = sendmsg((int)clientFd, &msg, MSG_NOSIGNAL);
    } while (bytesSent < 0 && errno == EINTR);

    if (bytesSent < 0) {
        return -1;
    }

    return (jint)bytesSent;
}
