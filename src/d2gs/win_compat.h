#ifndef INCLUDED_WIN_COMPAT_H
#define INCLUDED_WIN_COMPAT_H
#include <cstdarg>

#ifndef _WIN32

#include <cstdint>
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <strings.h>

// Basic types
typedef uint32_t DWORD;
typedef int BOOL;
typedef void* HKEY;
typedef void* HMODULE;
typedef void* HINSTANCE;
typedef unsigned char BYTE;
typedef unsigned char UCHAR;
typedef unsigned short WORD;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned char u_char;
typedef int LONG;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef char* LPTSTR;
typedef const char* LPCTSTR;
typedef uint32_t* LPDWORD;
typedef void* LPVOID;
typedef void* PVOID;
typedef HKEY* PHKEY;
typedef int REGSAM;

typedef struct _PROCESS_MEMORY_COUNTERS {
    DWORD cb;
    DWORD PageFaultCount;
    size_t PeakWorkingSetSize;
    size_t WorkingSetSize;
    size_t QuotaPeakPagedPoolUsage;
    size_t QuotaPagedPoolUsage;
    size_t QuotaPeakNonPagedPoolUsage;
    size_t QuotaNonPagedPoolUsage;
    size_t PagefileUsage;
    size_t PeakPagefileUsage;
} PROCESS_MEMORY_COUNTERS, *PPROCESS_MEMORY_COUNTERS;

#define TRUE 1
#define FALSE 0

#define MAX_PATH 260

// Calling conventions
#define WINAPI
#define __fastcall
#define __cdecl

// Misc
#define ERROR_ALREADY_EXISTS EEXIST
#define INVALID_HANDLE_VALUE ((HANDLE)-1)

// Sockets
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SD_BOTH SHUT_RDWR
#define closesocket(s) close(s)
#define ioctlsocket(s, c, a) ioctl(s, c, a)
#define WSAGetLastError() (errno)
#define WSAEWOULDBLOCK EWOULDBLOCK

#define FD_READ   0x01
#define FD_WRITE  0x02
#define FD_CLOSE  0x20

// Synchronization
typedef pthread_mutex_t CRITICAL_SECTION;
#define InitializeCriticalSection(x) pthread_mutex_init(x, NULL)
#define EnterCriticalSection(x) pthread_mutex_lock(x)
#define LeaveCriticalSection(x) pthread_mutex_unlock(x)
#define DeleteCriticalSection(x) pthread_mutex_destroy(x)

typedef void* HANDLE;

HANDLE CreateMutex(void*, BOOL, const char*);
BOOL ReleaseMutex(HANDLE);

HANDLE CreateEvent(void*, BOOL, BOOL, const char*);
BOOL SetEvent(HANDLE);
DWORD WaitForSingleObject(HANDLE, DWORD);
BOOL CloseHandle(HANDLE);
BOOL TerminateThread(HANDLE, DWORD);
BOOL SetThreadAffinityMask(HANDLE hThread, DWORD dwThreadAffinityMask);

typedef struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME, *PFILETIME, *LPFILETIME;

typedef union _LARGE_INTEGER {
  struct {
    DWORD LowPart;
    LONG  HighPart;
  };
  long long QuadPart;
} LARGE_INTEGER;

HANDLE CreateThread(void*, DWORD, DWORD (WINAPI *start_routine)(void*), void*, DWORD, LPDWORD);

const DWORD WAIT_OBJECT_0 = 0;
const DWORD WAIT_TIMEOUT = 0x102;
const DWORD INFINITE = 0xFFFFFFFF;

// Functions
#define ZeroMemory(p, size) memset(p, 0, size)
#define CopyMemory(d, s, l) memcpy(d, s, l)
#define Sleep(ms) usleep((ms) * 1000)
#define _getch() getchar()
#define _snprintf snprintf

BOOL GetProcessMemoryInfo(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
BOOL GetProcessTimes(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME, LPFILETIME);
BOOL QueryPerformanceCounter(LARGE_INTEGER*);
BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
HANDLE OpenProcess(DWORD, BOOL, DWORD);

inline DWORD GetTickCount()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (ts.tv_sec * 1000) + (ts.tv_nsec / 1000000);
}

inline int wsprintf(LPTSTR dest, LPCTSTR format, ...) {
    va_list args;
    va_start(args, format);
    int ret = vsprintf(dest, format, args);
    va_end(args);
    return ret;
}

inline int strcmpi(const char* s1, const char* s2) { return strcasecmp(s1, s2); }
inline int stricmp(const char* s1, const char* s2) { return strcasecmp(s1, s2); }
inline int strnicmp(const char* s1, const char* s2, size_t n) { return strncasecmp(s1, s2, n); }

#endif // !_WIN32

#endif // INCLUDED_WIN_COMPAT_H