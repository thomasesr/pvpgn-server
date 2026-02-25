#ifndef _WIN32

#include "win_compat.h"
#include <sys/resource.h>
#include <sched.h>
#include <time.h>
#include <stdlib.h>
#include <stdio.h>

namespace pvpgn {
namespace d2gs {

enum HandleType {
    HANDLE_TYPE_UNKNOWN,
    HANDLE_TYPE_EVENT,
    HANDLE_TYPE_THREAD,
    HANDLE_TYPE_MUTEX,
    HANDLE_TYPE_PROCESS
};

struct event_handle {
    pthread_cond_t cond;
    pthread_mutex_t mutex;
    bool signaled;
    bool manual_reset;
};

struct thread_handle {
    pthread_t thread;
    DWORD (WINAPI *start_routine)(void*);
    void* arg;
};

struct mutex_handle {
    const char* name;
    int fd;
};

struct generic_handle {
    HandleType type;
    union {
        event_handle* event;
        thread_handle* thread;
        mutex_handle* mutex;
    } h;
};

HANDLE CreateEvent(void* sec_attrs, BOOL manual_reset, BOOL initial_state, const char* name) {
    generic_handle* gh = (generic_handle*)malloc(sizeof(generic_handle));
    event_handle* h = (event_handle*)malloc(sizeof(event_handle));
    if (!h) return NULL;

    pthread_mutex_init(&h->mutex, NULL);
    pthread_cond_init(&h->cond, NULL);
    h->signaled = initial_state;
    h->manual_reset = manual_reset;

    gh->type = HANDLE_TYPE_EVENT;
    gh->h.event = h;

    return (HANDLE)gh;
}

BOOL SetEvent(HANDLE handle) {
    generic_handle* gh = (generic_handle*)handle;
    if (!gh || gh->type != HANDLE_TYPE_EVENT) return FALSE;
    event_handle* h = gh->h.event;
    if (!h) return FALSE;

    pthread_mutex_lock(&h->mutex);
    h->signaled = true;
    pthread_cond_broadcast(&h->cond);
    pthread_mutex_unlock(&h->mutex);

    return TRUE;
}

DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds) {
    generic_handle* gh = (generic_handle*)handle;
    if (!gh) return -1; // WAIT_FAILED

    if (gh->type == HANDLE_TYPE_THREAD) {
        thread_handle* h = gh->h.thread;
        if (!h) return -1;
        pthread_join(h->thread, NULL);
        return WAIT_OBJECT_0;
    }

    if (gh->type != HANDLE_TYPE_EVENT) return -1;
    event_handle* h = gh->h.event;
    pthread_mutex_lock(&h->mutex);
    if (!h->signaled) {
        if (milliseconds == INFINITE) {
            pthread_cond_wait(&h->cond, &h->mutex);
        } else {
            struct timespec ts;
            struct timeval tv;
            gettimeofday(&tv, NULL);

            ts.tv_sec = tv.tv_sec + milliseconds / 1000;
            ts.tv_nsec = tv.tv_usec * 1000 + (milliseconds % 1000) * 1000000;
            ts.tv_sec += ts.tv_nsec / 1000000000;
            ts.tv_nsec %= 1000000000;

            if (pthread_cond_timedwait(&h->cond, &h->mutex, &ts) == ETIMEDOUT) {
                pthread_mutex_unlock(&h->mutex);
                return WAIT_TIMEOUT;
            }
        }
    }

    if (!h->manual_reset) {
        h->signaled = false;
    }

    pthread_mutex_unlock(&h->mutex);
    return WAIT_OBJECT_0;
}

BOOL CloseHandle(HANDLE handle) {
    generic_handle* gh = (generic_handle*)handle;
    if (!gh) return FALSE;

    switch (gh->type) {
        case HANDLE_TYPE_EVENT: {
            event_handle* h = gh->h.event;
            pthread_cond_destroy(&h->cond);
            pthread_mutex_destroy(&h->mutex);
            free(h);
            break;
        }
        case HANDLE_TYPE_THREAD: {
            thread_handle* h = gh->h.thread;
            // The thread should be joined before closing the handle
            free(h);
            break;
        }
        case HANDLE_TYPE_MUTEX: {
            mutex_handle* h = gh->h.mutex;
            if (h->fd != -1) {
                close(h->fd);
            }
            free(h);
            break;
        }
        case HANDLE_TYPE_PROCESS: {
            // Nothing to do for process handle on Linux for now
            break;
        }
        default:
            break;
    }

    free(gh);
    return TRUE;
}

void* thread_proc_wrapper(void* arg) {
    thread_handle* h = (thread_handle*)arg;
    h->start_routine(h->arg);
    return NULL;
}

HANDLE CreateThread(void* sec_attrs, DWORD stack_size, DWORD (WINAPI *start_routine)(void*), void* arg, DWORD creation_flags, LPDWORD thread_id) {
    generic_handle* gh = (generic_handle*)malloc(sizeof(generic_handle));
    thread_handle* h = (thread_handle*)malloc(sizeof(thread_handle));
    if (!h) return NULL;

    h->start_routine = start_routine;
    h->arg = arg;

    if (pthread_create(&h->thread, NULL, thread_proc_wrapper, h) != 0) {
        free(h);
        return NULL;
    }
    if (thread_id) *thread_id = (DWORD)h->thread;

    gh->type = HANDLE_TYPE_THREAD;
    gh->h.thread = h;
    return (HANDLE)gh;
}

BOOL TerminateThread(HANDLE handle, DWORD exit_code) {
    generic_handle* gh = (generic_handle*)handle;
    if (!gh || gh->type != HANDLE_TYPE_THREAD) return FALSE;
    thread_handle* h = gh->h.thread;
    pthread_cancel(h->thread);
    return TRUE;
}

BOOL SetThreadAffinityMask(HANDLE hThread, DWORD dwThreadAffinityMask) {
    generic_handle* gh = (generic_handle*)hThread;
    if (!gh || gh->type != HANDLE_TYPE_THREAD) return FALSE;
    thread_handle* h = gh->h.thread;

    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    for (int i = 0; i < sizeof(DWORD) * 8; ++i) {
        if ((dwThreadAffinityMask >> i) & 1) {
            CPU_SET(i, &cpuset);
        }
    }

    if (pthread_setaffinity_np(h->thread, sizeof(cpu_set_t), &cpuset) != 0) {
        return FALSE;
    }
    return TRUE;
}

BOOL GetProcessMemoryInfo(HANDLE hProcess, PPROCESS_MEMORY_COUNTERS psmem, DWORD cb) {
    // Stub implementation for Linux. Reads from /proc/self/statm
    // This is a simplified version.
    FILE* f = fopen("/proc/self/statm", "r");
    if (!f) return FALSE;
    long pagesize = sysconf(_SC_PAGESIZE);
    unsigned long vm_size_pages = 0, rss_pages = 0;
    fscanf(f, "%lu %lu", &vm_size_pages, &rss_pages);
    fclose(f);
    psmem->WorkingSetSize = rss_pages * pagesize;
    psmem->PagefileUsage = vm_size_pages * pagesize;
    psmem->PeakWorkingSetSize = psmem->WorkingSetSize; // Not easily available
    psmem->PeakPagefileUsage = psmem->PagefileUsage; // Not easily available
    return TRUE;
}

BOOL GetProcessTimes(HANDLE hProcess, LPFILETIME lpCreationTime, LPFILETIME lpExitTime, LPFILETIME lpKernelTime, LPFILETIME lpUserTime) {
    // Stub implementation for Linux
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);

    // User time
    uint64_t user_time = (uint64_t)usage.ru_utime.tv_sec * 10000000 + usage.ru_utime.tv_usec * 10;
    lpUserTime->dwLowDateTime = (DWORD)(user_time & 0xFFFFFFFF);
    lpUserTime->dwHighDateTime = (DWORD)(user_time >> 32);

    // Kernel time
    uint64_t kernel_time = (uint64_t)usage.ru_stime.tv_sec * 10000000 + usage.ru_stime.tv_usec * 10;
    lpKernelTime->dwLowDateTime = (DWORD)(kernel_time & 0xFFFFFFFF);
    lpKernelTime->dwHighDateTime = (DWORD)(kernel_time >> 32);

    // Creation and Exit times are not as straightforward. Stubs for now.
    lpCreationTime->dwLowDateTime = 0;
    lpCreationTime->dwHighDateTime = 0;
    lpExitTime->dwLowDateTime = 0;
    lpExitTime->dwHighDateTime = 0;

    return TRUE;
}

BOOL QueryPerformanceCounter(LARGE_INTEGER* lpPerformanceCount) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    lpPerformanceCount->QuadPart = ts.tv_sec * 1000000000LL + ts.tv_nsec;
    return TRUE;
}

BOOL QueryPerformanceFrequency(LARGE_INTEGER* lpFrequency) {
    lpFrequency->QuadPart = 1000000000; // Nanoseconds for clock_gettime
    return TRUE;
}

HANDLE OpenProcess(DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwProcessId) {
    // This is a stub. On Linux, we don't need a handle to get info about our own process.
    // We return a dummy handle that our compat functions will recognize.
    generic_handle* gh = (generic_handle*)malloc(sizeof(generic_handle));
    gh->type = HANDLE_TYPE_PROCESS;
    return (HANDLE)gh;
}

HANDLE CreateMutex(void* lpMutexAttributes, BOOL bInitialOwner, const char* lpName) {
    // Use a lock file for system-wide mutex simulation on Linux
    char lock_path[256];
    snprintf(lock_path, sizeof(lock_path), "/tmp/%s.lock", lpName);

    int fd = open(lock_path, O_RDWR | O_CREAT, 0666);
    if (fd == -1) {
        return NULL;
    }

    if (flock(fd, LOCK_EX | LOCK_NB) == -1) {
        if (errno == EWOULDBLOCK) {
            // Mutex already exists and is locked
            close(fd);
            errno = ERROR_ALREADY_EXISTS;
            return NULL;
        }
    }

    generic_handle* gh = (generic_handle*)malloc(sizeof(generic_handle));
    mutex_handle* h = (mutex_handle*)malloc(sizeof(mutex_handle));
    h->name = lpName;
    h->fd = fd;

    gh->type = HANDLE_TYPE_MUTEX;
    gh->h.mutex = h;

    return (HANDLE)gh;
}

BOOL ReleaseMutex(HANDLE hMutex) {
    generic_handle* gh = (generic_handle*)hMutex;
    if (!gh || gh->type != HANDLE_TYPE_MUTEX) return FALSE;
    mutex_handle* h = gh->h.mutex;
    if (h->fd != -1) {
        flock(h->fd, LOCK_UN);
    }
    return TRUE;
}

} // namespace d2gs
} // namespace pvpgn

#endif // !_WIN32