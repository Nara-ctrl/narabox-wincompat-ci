#ifndef NARABOX_ANDROID_SYS_SHM_H
#define NARABOX_ANDROID_SYS_SHM_H

#include <sys/ipc.h>
#include <sys/types.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef SHM_RDONLY
#define SHM_RDONLY 010000
#endif

#ifndef SHM_RND
#define SHM_RND 020000
#endif

#ifndef SHM_REMAP
#define SHM_REMAP 040000
#endif

#ifndef SHM_EXEC
#define SHM_EXEC 0100000
#endif

#ifndef SHM_LOCK
#define SHM_LOCK 11
#endif

#ifndef SHM_UNLOCK
#define SHM_UNLOCK 12
#endif

#ifndef SHM_STAT
#define SHM_STAT 13
#endif

#ifndef SHM_INFO
#define SHM_INFO 14
#endif

#ifndef SHM_DEST
#define SHM_DEST 01000
#endif

#ifndef SHM_LOCKED
#define SHM_LOCKED 02000
#endif

typedef unsigned long shmatt_t;

struct shmid_ds {
    struct ipc_perm shm_perm;
    size_t shm_segsz;
    time_t shm_atime;
    time_t shm_dtime;
    time_t shm_ctime;
    pid_t shm_cpid;
    pid_t shm_lpid;
    shmatt_t shm_nattch;
    unsigned long __unused4;
    unsigned long __unused5;
};

int shmget(key_t key, size_t size, int shmflg);
void *shmat(int shmid, const void *shmaddr, int shmflg);
int shmdt(const void *shmaddr);
int shmctl(int shmid, int cmd, struct shmid_ds *buf);

int libandroid_shmget(key_t key, size_t size, int shmflg);
void *libandroid_shmat(int shmid, const void *shmaddr, int shmflg);
int libandroid_shmdt(const void *shmaddr);
int libandroid_shmctl(int shmid, int cmd, struct shmid_ds *buf);

#ifdef __cplusplus
}
#endif

#endif
