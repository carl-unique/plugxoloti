#include "CvBus.h"
#include <cstdlib>
#ifdef _WIN32
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
#else
 #include <fcntl.h>
 #include <sys/mman.h>
 #include <unistd.h>
#endif

CvBus& CvBus::get() { static CvBus b; return b; }
CvBus::CvBus()
{
    constexpr size_t bytes = sizeof (Channel) * channels;
   #ifdef _WIN32
    if (HANDLE h = CreateFileMappingW (INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD) bytes, L"Local\\PlugxolotiCvBus1"))
        data = static_cast<Channel*> (MapViewOfFile (h, FILE_MAP_ALL_ACCESS, 0, 0, bytes));      // kept for the life of the process
   #else
    if (int fd = shm_open ("/plugxoloti_cv1", O_CREAT | O_RDWR, 0600); fd >= 0) { if (ftruncate (fd, (off_t) bytes) == 0) if (void* p = mmap (nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); p != MAP_FAILED) data = static_cast<Channel*> (p); close (fd); }
   #endif
    shared = data != nullptr;
    if (! data) data = static_cast<Channel*> (std::calloc (1, bytes));
}
void CvBus::send (int ch, const int32_t* b)
{
    if (! data || ch < 0 || ch >= channels) return;
    auto& c = data[ch]; const auto w = c.written.load (std::memory_order_relaxed);
    for (int i = 0; i < blockSize; ++i) c.ring[(w + (uint64_t) i) % ringSize].store (b[i], std::memory_order_relaxed);
    c.written.store (w + blockSize, std::memory_order_release);
}
void CvBus::receive (int64_t* s, int ch, int32_t* b)
{
    if (! data || ch < 0 || ch >= channels) { for (int i = 0; i < blockSize; ++i) b[i] = 0; return; }
    auto& c = data[ch]; const auto w = c.written.load (std::memory_order_acquire); auto r = (uint64_t) s[0];
    if (! s[3] || r > w || w - r > ringSize / 2) { r = w; s[3] = 1; }        // first use, sender restarted, or fell far behind
    if (w - r >= blockSize)
    {
        for (int i = 0; i < blockSize; ++i) b[i] = c.ring[(r + (uint64_t) i) % ringSize].load (std::memory_order_relaxed);
        r += blockSize; s[1] = 0; s[2] = b[blockSize - 1];
    }
    else   // nothing new yet: hold. This also settles the delay to one host buffer when the sender runs after us.
    {
        const int32_t v = ++s[1] > 750 ? 0 : (int32_t) s[2]; for (int i = 0; i < blockSize; ++i) b[i] = v;
    }
    s[0] = (int64_t) r;
}
