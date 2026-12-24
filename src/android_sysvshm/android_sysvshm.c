#include <errno.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#include "sys/shm.h"

#define SYSVSHM_REQ_SHMGET 0
#define SYSVSHM_REQ_GET_FD 1
#define SYSVSHM_REQ_DELETE 2
#define SYSVSHM_REQ_LEN 5

typedef struct {
    int id;
    void *addr;
    int fd;
    size_t size;
    int marked_for_delete;
} shm_entry_t;

static shm_entry_t *g_entries = NULL;
static size_t g_entry_count = 0;
static int g_server_fd = -1;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;

static size_t align_page_size(size_t size) {
    long ps = sysconf(_SC_PAGESIZE);
    size_t page = ps > 0 ? (size_t)ps : 4096U;
    if (size == 0) {
        return page;
    }
    return ((size + page - 1U) / page) * page;
}

static int find_entry_by_id(int shmid) {
    size_t i;
    for (i = 0; i < g_entry_count; i++) {
        if (g_entries[i].id == shmid) {
            return (int)i;
        }
    }
    return -1;
}

static int find_entry_by_addr(const void *addr) {
    size_t i;
    for (i = 0; i < g_entry_count; i++) {
        if (g_entries[i].addr == addr) {
            return (int)i;
        }
    }
    return -1;
}

static void server_close_locked(void) {
    if (g_server_fd >= 0) {
        close(g_server_fd);
        g_server_fd = -1;
    }
}

static int write_exact(int fd, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    size_t off = 0;
    while (off < len) {
        ssize_t n = write(fd, p + off, len - off);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        off += (size_t)n;
    }
    return 0;
}

static int read_exact(int fd, void *buf, size_t len) {
    uint8_t *p = (uint8_t *)buf;
    size_t off = 0;
    while (off < len) {
        ssize_t n = read(fd, p + off, len - off);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        off += (size_t)n;
    }
    return 0;
}

static int server_connect_locked(void) {
    const char *path;
    struct sockaddr_un addr;
    size_t path_len;
    int fd;

    if (g_server_fd >= 0) {
        return 0;
    }

    path = getenv("ANDROID_SYSVSHM_SERVER");
    if (!path || path[0] != '/') {
        errno = ENOSYS;
        return -1;
    }

    path_len = strlen(path);
    if (path_len == 0 || path_len >= sizeof(addr.sun_path)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return -1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path, path, path_len);

    while (connect(fd, (const struct sockaddr *)&addr, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + path_len + 1U)) < 0) {
        if (errno == EINTR) {
            continue;
        }
        close(fd);
        return -1;
    }

    g_server_fd = fd;
    return 0;
}

static int rpc_shmget_locked(uint32_t size) {
    uint8_t req[SYSVSHM_REQ_LEN];
    int32_t shmid = 0;

    if (g_server_fd < 0) {
        return 0;
    }

    req[0] = SYSVSHM_REQ_SHMGET;
    memcpy(req + 1, &size, sizeof(size));

    if (write_exact(g_server_fd, req, sizeof(req)) != 0 ||
        read_exact(g_server_fd, &shmid, sizeof(shmid)) != 0) {
        server_close_locked();
        return 0;
    }

    return (int)shmid;
}

static int rpc_get_fd_locked(int shmid) {
    uint8_t req[SYSVSHM_REQ_LEN];
    int32_t id = (int32_t)shmid;
    uint8_t zero = 0;
    struct iovec iov;
    union {
        struct cmsghdr align;
        char buf[CMSG_SPACE(sizeof(int))];
    } ctrl;
    struct msghdr msg;
    struct cmsghdr *cmsg;
    ssize_t n;
    int fd = -1;

    if (g_server_fd < 0) {
        return -1;
    }

    req[0] = SYSVSHM_REQ_GET_FD;
    memcpy(req + 1, &id, sizeof(id));

    if (write_exact(g_server_fd, req, sizeof(req)) != 0) {
        server_close_locked();
        return -1;
    }

    memset(&ctrl, 0, sizeof(ctrl));
    memset(&msg, 0, sizeof(msg));
    iov.iov_base = &zero;
    iov.iov_len = sizeof(zero);
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = ctrl.buf;
    msg.msg_controllen = sizeof(ctrl.buf);

    do {
        n = recvmsg(g_server_fd, &msg, MSG_CMSG_CLOEXEC);
    } while (n < 0 && errno == EINTR);

    if (n <= 0) {
        server_close_locked();
        return -1;
    }

    cmsg = CMSG_FIRSTHDR(&msg);
    if (!cmsg || cmsg->cmsg_level != SOL_SOCKET || cmsg->cmsg_type != SCM_RIGHTS ||
        cmsg->cmsg_len < CMSG_LEN(sizeof(int))) {
        return -1;
    }

    memcpy(&fd, CMSG_DATA(cmsg), sizeof(fd));
    return fd;
}

static void rpc_delete_locked(int shmid) {
    uint8_t req[SYSVSHM_REQ_LEN];
    int32_t id = (int32_t)shmid;

    if (g_server_fd < 0) {
        return;
    }

    req[0] = SYSVSHM_REQ_DELETE;
    memcpy(req + 1, &id, sizeof(id));

    if (write_exact(g_server_fd, req, sizeof(req)) != 0) {
        server_close_locked();
    }
}

static void remove_entry_locked(int idx) {
    if (idx < 0 || (size_t)idx >= g_entry_count) {
        return;
    }
    if (g_entries[idx].fd >= 0) {
        close(g_entries[idx].fd);
    }
    if ((size_t)idx + 1U < g_entry_count) {
        memmove(&g_entries[idx], &g_entries[idx + 1], (g_entry_count - (size_t)idx - 1U) * sizeof(shm_entry_t));
    }
    g_entry_count--;
    if (g_entry_count == 0) {
        free(g_entries);
        g_entries = NULL;
    } else {
        shm_entry_t *shrunk = (shm_entry_t *)realloc(g_entries, g_entry_count * sizeof(shm_entry_t));
        if (shrunk) {
            g_entries = shrunk;
        }
    }
}

int shmget(key_t key, size_t size, int shmflg) {
    size_t aligned;
    int shmid;
    int fd;
    shm_entry_t *grown;

    (void)key;
    (void)shmflg;

    aligned = align_page_size(size);
    if (aligned > (size_t)UINT32_MAX) {
        errno = EINVAL;
        return -1;
    }

    pthread_mutex_lock(&g_mutex);
    if (server_connect_locked() != 0) {
        pthread_mutex_unlock(&g_mutex);
        return -1;
    }

    shmid = rpc_shmget_locked((uint32_t)aligned);
    if (shmid <= 0) {
        pthread_mutex_unlock(&g_mutex);
        errno = ENOMEM;
        return -1;
    }

    fd = rpc_get_fd_locked(shmid);
    if (fd < 0) {
        rpc_delete_locked(shmid);
        pthread_mutex_unlock(&g_mutex);
        errno = ENOMEM;
        return -1;
    }

    grown = (shm_entry_t *)realloc(g_entries, (g_entry_count + 1U) * sizeof(shm_entry_t));
    if (!grown) {
        close(fd);
        rpc_delete_locked(shmid);
        pthread_mutex_unlock(&g_mutex);
        errno = ENOMEM;
        return -1;
    }

    g_entries = grown;
    g_entries[g_entry_count].id = shmid;
    g_entries[g_entry_count].addr = NULL;
    g_entries[g_entry_count].fd = fd;
    g_entries[g_entry_count].size = aligned;
    g_entries[g_entry_count].marked_for_delete = 0;
    g_entry_count++;

    pthread_mutex_unlock(&g_mutex);
    return shmid;
}

void *shmat(int shmid, const void *shmaddr, int shmflg) {
    int idx;
    int prot;
    void *addr;

    (void)shmaddr;

    pthread_mutex_lock(&g_mutex);
    idx = find_entry_by_id(shmid);
    if (idx < 0) {
        pthread_mutex_unlock(&g_mutex);
        errno = EINVAL;
        return (void *)-1;
    }

    if (g_entries[idx].addr != NULL) {
        addr = g_entries[idx].addr;
        pthread_mutex_unlock(&g_mutex);
        return addr;
    }

    prot = (shmflg & SHM_RDONLY) ? PROT_READ : (PROT_READ | PROT_WRITE);
    addr = mmap(NULL, g_entries[idx].size, prot, MAP_SHARED, g_entries[idx].fd, 0);
    if (addr == MAP_FAILED) {
        pthread_mutex_unlock(&g_mutex);
        return (void *)-1;
    }

    g_entries[idx].addr = addr;
    pthread_mutex_unlock(&g_mutex);
    return addr;
}

int shmdt(const void *shmaddr) {
    int idx;
    void *addr;
    size_t size;
    int del;
    int shmid;

    if (!shmaddr) {
        errno = EINVAL;
        return -1;
    }

    pthread_mutex_lock(&g_mutex);
    idx = find_entry_by_addr(shmaddr);
    if (idx < 0) {
        pthread_mutex_unlock(&g_mutex);
        errno = EINVAL;
        return -1;
    }

    addr = g_entries[idx].addr;
    size = g_entries[idx].size;
    del = g_entries[idx].marked_for_delete;
    shmid = g_entries[idx].id;

    munmap(addr, size);
    g_entries[idx].addr = NULL;

    if (del) {
        rpc_delete_locked(shmid);
        remove_entry_locked(idx);
    }

    pthread_mutex_unlock(&g_mutex);
    return 0;
}

int shmctl(int shmid, int cmd, struct shmid_ds *buf) {
    int idx;

    pthread_mutex_lock(&g_mutex);
    idx = find_entry_by_id(shmid);
    if (idx < 0) {
        pthread_mutex_unlock(&g_mutex);
        errno = EINVAL;
        return -1;
    }

    if (cmd == IPC_RMID) {
        g_entries[idx].marked_for_delete = 1;
        if (g_entries[idx].addr == NULL) {
            rpc_delete_locked(shmid);
            remove_entry_locked(idx);
        }
        pthread_mutex_unlock(&g_mutex);
        return 0;
    }

    if (cmd == IPC_STAT) {
        if (!buf) {
            pthread_mutex_unlock(&g_mutex);
            errno = EFAULT;
            return -1;
        }
        memset(buf, 0, sizeof(*buf));
        buf->shm_segsz = g_entries[idx].size;
        buf->shm_nattch = g_entries[idx].addr ? 1U : 0U;
        buf->shm_perm.mode = 0600;
        pthread_mutex_unlock(&g_mutex);
        return 0;
    }

    pthread_mutex_unlock(&g_mutex);
    return 0;
}

int libandroid_shmget(key_t key, size_t size, int shmflg) {
    return shmget(key, size, shmflg);
}

void *libandroid_shmat(int shmid, const void *shmaddr, int shmflg) {
    return shmat(shmid, shmaddr, shmflg);
}

int libandroid_shmdt(const void *shmaddr) {
    return shmdt(shmaddr);
}

int libandroid_shmctl(int shmid, int cmd, struct shmid_ds *buf) {
    return shmctl(shmid, cmd, buf);
}
