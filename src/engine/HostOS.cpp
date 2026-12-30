#include "HostOS.h"
#include <chrono>
#include <cstdio>
#include <mutex>
#ifdef _WIN32
 #include <io.h>
#else
 #include <unistd.h>
#endif

namespace
{
enum { FR_OK, FR_DISK_ERR, FR_INT_ERR, FR_NOT_READY, FR_NO_FILE, FR_NO_PATH, FR_INVALID_NAME, FR_DENIED, FR_EXIST, FR_INVALID_OBJECT };
// same layout as in kPreludeOS
struct Fil { uint32_t slot, gen, fsize, fptr, flag; };
struct DirObj { uint32_t slot, gen; };
struct FilInfo { uint32_t fsize; uint16_t fdate, ftime; uint8_t fattrib; char fname[256]; char* lfname; uint32_t lfsize; };

struct Slot { std::FILE* f = nullptr; juce::Array<juce::File> list; int next = 0; bool dir = false, used = false, writable = false; char last = 0; uint32_t gen = 0; uint64_t written = 0, age = 0; };
std::mutex lock; Slot slots[128]; uint64_t clockCount = 0; juce::File card;
constexpr uint64_t maxWrite = 1ull << 30;       // per open file

void release (Slot& s) { if (s.f) std::fclose (s.f); s.f = nullptr; s.list.clear(); s.used = false; }
Slot& take (uint32_t& index, uint32_t& gen)     // modules may forget to close files: recycle the oldest slot when all are taken
{
    Slot* best = &slots[0]; for (auto& s : slots) { if (! s.used) { best = &s; break; } if (s.age < best->age) best = &s; }
    release (*best); best->used = true; best->age = ++clockCount; best->written = 0; best->last = 0; best->next = 0; ++best->gen; index = (uint32_t) (best - slots); gen = best->gen; return *best;
}
template <typename T> Slot* get (T* p, bool dir) { if (! p || p->slot >= std::size (slots)) return nullptr; auto& s = slots[p->slot]; return s.used && s.gen == p->gen && s.dir == dir ? &s : nullptr; }
int seekTo (std::FILE* f, uint32_t pos)
{
   #ifdef _WIN32
    return _fseeki64 (f, (int64_t) pos, SEEK_SET);
   #else
    return fseeko (f, (off_t) pos, SEEK_SET);
   #endif
}

int fOpen (Fil* p, const char* path, int mode)
{
    const std::lock_guard g (lock); if (! p || ! path) return FR_INVALID_OBJECT; if (card == juce::File()) return FR_NOT_READY;
    const auto f = HostOS::resolve (path); if (f == juce::File() || f == card) return FR_INVALID_NAME;
    const bool wr = mode & 2, exists = f.existsAsFile(); if (f.isDirectory()) return FR_DENIED;
    if ((mode & 4) && exists) return FR_EXIST; if (! exists && ! (mode & (4 | 8 | 16))) return f.getParentDirectory().isDirectory() ? FR_NO_FILE : FR_NO_PATH;
    if (! exists || (mode & 8)) { if (! wr) return FR_DENIED; if (! card.isDirectory()) card.createDirectory(); if (! f.getParentDirectory().isDirectory()) return FR_NO_PATH; }
    const bool create = ! exists || (mode & 8);
   #ifdef _WIN32
    auto* h = _wfopen (f.getFullPathName().toWideCharPointer(), create ? L"w+b" : wr ? L"r+b" : L"rb");
   #else
    auto* h = std::fopen (f.getFullPathName().toRawUTF8(), create ? "w+b" : wr ? "r+b" : "rb");
   #endif
    if (! h) return FR_DENIED;
    auto& s = take (p->slot, p->gen); s.f = h; s.dir = false; s.writable = wr; p->fptr = 0; p->flag = (uint32_t) mode; p->fsize = create ? 0 : (uint32_t) juce::jmin<int64_t> (f.getSize(), 0xffffffffll); return FR_OK;
}
int fClose (Fil* p) { const std::lock_guard g (lock); auto* s = get (p, false); if (! s) return FR_INVALID_OBJECT; release (*s); return FR_OK; }
void direction (Slot& s, char d) { if (s.last && s.last != d) std::fseek (s.f, 0, SEEK_CUR); s.last = d; }      // C requires a seek between reading and writing
int fRead (Fil* p, void* d, uint32_t n, uint32_t* got)
{
    const std::lock_guard g (lock); if (got) *got = 0; auto* s = get (p, false); if (! s || ! d) return FR_INVALID_OBJECT; direction (*s, 'r');
    const auto r = (uint32_t) std::fread (d, 1, n, s->f); p->fptr += r; if (got) *got = r; return r < n && std::ferror (s->f) ? FR_DISK_ERR : FR_OK;
}
int fWrite (Fil* p, const void* d, uint32_t n, uint32_t* put)
{
    const std::lock_guard g (lock); if (put) *put = 0; auto* s = get (p, false); if (! s || ! d) return FR_INVALID_OBJECT; if (! s->writable || (s->written += n) > maxWrite) return FR_DENIED; direction (*s, 'w');
    const auto r = (uint32_t) std::fwrite (d, 1, n, s->f); p->fptr += r; p->fsize = juce::jmax (p->fsize, p->fptr); if (put) *put = r; return r == n ? FR_OK : FR_DISK_ERR;
}
int fLseek (Fil* p, uint32_t pos)      // seeking past the end only reserves space on the card; here nothing needs to happen until data is written
{
    const std::lock_guard g (lock); auto* s = get (p, false); if (! s) return FR_INVALID_OBJECT; if (! s->writable || pos > maxWrite) pos = juce::jmin (pos, p->fsize);
    if (seekTo (s->f, pos) != 0) return FR_DISK_ERR; s->last = 0; p->fptr = pos; return FR_OK;
}
int fTruncate (Fil* p)
{
    const std::lock_guard g (lock); auto* s = get (p, false); if (! s || ! s->writable) return FR_INVALID_OBJECT; if (p->fptr >= p->fsize) return FR_OK; std::fflush (s->f); p->fsize = p->fptr;
   #ifdef _WIN32
    return _chsize_s (_fileno (s->f), p->fptr) == 0 ? FR_OK : FR_DISK_ERR;
   #else
    return ftruncate (fileno (s->f), p->fptr) == 0 ? FR_OK : FR_DISK_ERR;
   #endif
}
int fSync (Fil* p) { const std::lock_guard g (lock); auto* s = get (p, false); if (! s) return FR_INVALID_OBJECT; std::fflush (s->f); return FR_OK; }
void describe (const juce::File& f, FilInfo* i)
{
    const auto t = f.getLastModificationTime(); i->fsize = (uint32_t) f.getSize(); i->fdate = (uint16_t) (juce::jlimit (0, 127, t.getYear() - 1980) << 9 | (t.getMonth() + 1) << 5 | t.getDayOfMonth()); i->ftime = (uint16_t) (t.getHours() << 11 | t.getMinutes() << 5 | t.getSeconds() / 2);
    i->fattrib = f.isDirectory() ? 0x10 : 0x20; f.getFileName().copyToUTF8 (i->fname, sizeof i->fname);     // lfname is often left uninitialised by modules, so it is not written
}
int fStat (const char* path, FilInfo* i) { const std::lock_guard g (lock); if (card == juce::File()) return FR_NOT_READY; const auto f = path ? HostOS::resolve (path) : juce::File(); if (f == juce::File() || ! f.exists()) return FR_NO_FILE; if (i) describe (f, i); return FR_OK; }
int fOpendir (DirObj* d, const char* path)
{
    const std::lock_guard g (lock); if (card == juce::File()) return FR_NOT_READY; const auto f = path && d ? HostOS::resolve (path) : juce::File(); if (f == juce::File() || ! f.isDirectory()) return FR_NO_PATH;
    auto& s = take (d->slot, d->gen); s.dir = true; s.list = f.findChildFiles (juce::File::findFilesAndDirectories | juce::File::ignoreHiddenFiles, false); s.list.sort(); return FR_OK;
}
int fReaddir (DirObj* d, FilInfo* i)
{
    const std::lock_guard g (lock); auto* s = get (d, true); if (! s) return FR_INVALID_OBJECT; if (! i) { s->next = 0; return FR_OK; }
    if (s->next >= s->list.size()) { i->fname[0] = 0; return FR_OK; } describe (s->list[s->next++], i); return FR_OK;
}
int fClosedir (DirObj* d) { const std::lock_guard g (lock); auto* s = get (d, true); if (s) release (*s); return FR_OK; }
int fMkdir (const char* path) { const std::lock_guard g (lock); const auto f = path ? HostOS::resolve (path) : juce::File(); if (f == juce::File()) return FR_INVALID_NAME; if (f.exists()) return FR_EXIST; return f.createDirectory().wasOk() ? FR_OK : FR_DENIED; }
// "Deleted" files are moved to a folder next to the card, so a patch can never destroy a recording.
int fUnlink (const char* path)
{
    const std::lock_guard g (lock); const auto f = path ? HostOS::resolve (path) : juce::File(); if (f == juce::File() || f == card) return FR_INVALID_NAME; if (! f.exists()) return FR_NO_FILE;
    if (f.isDirectory()) return f.getNumberOfChildFiles (juce::File::findFilesAndDirectories) > 0 ? FR_DENIED : f.deleteFile() ? FR_OK : FR_DENIED;
    const auto to = card.getSiblingFile (card.getFileName() + "-deleted").getChildFile (juce::Time::getCurrentTime().formatted ("%Y-%m-%d")).getChildFile (f.getRelativePathFrom (card)); if (! to.getParentDirectory().createDirectory()) return FR_DENIED;
    return f.moveFileTo (to.getNonexistentSibling()) ? FR_OK : FR_DENIED;
}
int fGetfree (const char*, uint32_t* clusters, void** fs)
{
    const std::lock_guard g (lock); if (card == juce::File()) return FR_NOT_READY; static struct { uint8_t type; uint16_t csize; uint32_t freeClusters; } info; if (! card.isDirectory()) card.createDirectory();
    info = { 3, 64, (uint32_t) (juce::jlimit<int64_t> (0, 32ll << 30, card.getBytesFreeOnVolume()) / (64 * 512)) }; if (clusters) *clusters = info.freeClusters; if (fs) *fs = &info; return FR_OK;      // a 32 GB FAT32 card
}
int cardReady() { const std::lock_guard g (lock); return card != juce::File(); }
// chSysLock protects a few instructions. The wait is limited: a module that forgets to unlock must not stop the audio.
std::atomic_flag sysBusy = ATOMIC_FLAG_INIT;
void sysLock() { for (int i = 0; i < 4000 && sysBusy.test_and_set (std::memory_order_acquire); ++i) {} }
void sysUnlock() { sysBusy.clear (std::memory_order_release); }
int fRename (const char* a, const char* b)
{
    const std::lock_guard g (lock); const auto x = a ? HostOS::resolve (a) : juce::File(), y = b ? HostOS::resolve (b) : juce::File(); if (x == juce::File() || y == juce::File() || x == card) return FR_INVALID_NAME;
    if (! x.exists()) return FR_NO_FILE; if (y.exists()) return FR_EXIST; return x.moveFileTo (y) ? FR_OK : FR_DENIED;
}
int fGetcwd (char* b, uint32_t n) { if (b && n > 1) { b[0] = '/'; b[1] = 0; } return FR_OK; }

// ---- threads
thread_local HostThread* self = nullptr;
// The board's threads never run without its audio, and modules rely on that: they ask the audio cycle for something, sleep
// a moment and expect it to be done. A DAW may start the audio much later, stop it, or run it in bursts. So the threads
// wait for the patch to be live, and they sleep in audio time. False if the thread has been asked to end.
bool waitCycles (HostThread& t, uint64_t n)
{
    auto& clock = *t.ctx.cycles; const auto end = clock.load (std::memory_order_acquire) + n; int idle = 0;
    for (auto last = end - n;;)
    {
        if (t.stop) return false; const auto now = clock.load (std::memory_order_acquire); if (now >= end) return true;
        idle = now == last ? idle + 1 : 0; last = now; std::this_thread::sleep_for (std::chrono::milliseconds (idle > 100 ? 10 : juce::jlimit<uint64_t> (1, 10, (end - now) / 3)));
    }
}
bool waitLive (HostThread& t) { if (! t.ctx.cycles || ! t.ctx.live) return true; for (int i = 0; ! *t.ctx.live; ++i) { if (t.stop) return false; std::this_thread::sleep_for (std::chrono::milliseconds (i > 100 ? 10 : 1)); } return waitCycles (t, 1); }
HostThread* thdCreate (void*, uint64_t, int, int32_t (*fn) (void*), void* arg)
{
    auto* list = HostContext::current.threads; if (! list || ! fn || list->size() >= 8) return nullptr;     // only while a module initialises
    auto t = std::make_shared<HostThread>(); t->fn = fn; t->arg = arg; t->ctx.sdram = HostContext::current.sdram; t->ctx.retired = HostContext::current.retired; t->ctx.cycles = HostContext::current.cycles; t->ctx.live = HostContext::current.live; list->push_back (t);
    t->th = std::thread ([p = t.get()] { self = p; HostContext::current = p->ctx; if (waitLive (*p)) p->fn (p->arg); p->done = true; }); return t.get();
}
void thdTerminate (HostThread* t) { if (t) { t->stop = true; t->event.release(); } }
int  thdWait (HostThread* t) { if (t && t != self) for (int i = 0; i < 1000 && ! t->done; ++i) std::this_thread::sleep_for (std::chrono::milliseconds (1)); return 0; }
int  thdShouldTerminate() { return self ? self->stop.load() : 1; }
// Opening a file on a real card takes longer than an audio cycle, so whatever a thread asked the audio cycle for has happened
// by then. Modules depend on that without knowing (clear a slot, then load it). Two steps = one complete cycle in between.
int fOpenOnCard (Fil* p, const char* path, int mode) { if (self && self->ctx.cycles) waitCycles (*self, 2); return fOpen (p, path, mode); }
void thdSleepMs (uint32_t ms)
{
    if (self && self->ctx.cycles) waitCycles (*self, juce::jmax<uint64_t> (2, (uint64_t) ms * 3));
    else if (self) { for (uint32_t i = 0; i < ms && ! self->stop; i += 10) std::this_thread::sleep_for (std::chrono::milliseconds (juce::jmin (10u, ms - i))); }
    else if (HostContext::current.threads) std::this_thread::sleep_for (std::chrono::milliseconds (juce::jmin (20u, ms)));      // never on the audio thread
}
void evtSignal (HostThread* t, uint32_t) { if (t) t->event.release(); }
uint32_t evtWait (uint32_t mask, uint32_t ms) { if (! self) return 0; const bool ok = self->event.try_acquire_for (std::chrono::milliseconds (juce::jmin (ms, 1000u))); while (self->event.try_acquire()) {} return ok ? mask : 0; }
uint32_t timeNow() { auto& c = HostContext::current.cycles; return c ? (uint32_t) (c->load (std::memory_order_relaxed) / 3) : juce::Time::getMillisecondCounter(); }
void fatError (int, const char*) {}
}

bool HostThread::finish (int ms)
{
    stop = true; event.release(); for (int i = 0; i < ms && ! done; ++i) std::this_thread::sleep_for (std::chrono::milliseconds (1));
    if (! th.joinable()) return true; if (done) { th.join(); return true; } th.detach(); return false;
}

void HostOS::setSdCard (const juce::File& f) { const std::lock_guard g (lock); card = f; }
juce::File HostOS::resolve (const char* path)
{
    auto f = card; if (f == juce::File() || ! juce::CharPointer_UTF8::isValidString (path, (int) strnlen (path, 512))) return {};
    auto t = juce::StringArray::fromTokens (juce::String::fromUTF8 (path, (int) strnlen (path, 512)).trim().replaceCharacter ('\\', '/'), "/", {}); if (t.size() > 0 && t[0].length() == 2 && t[0][1] == ':' && juce::CharacterFunctions::isDigit (t[0][0])) t.remove (0);     // FatFS drive "0:"
    for (auto& p : t)
    {
        if (p.isEmpty() || p == ".") continue;
        if (p.containsAnyOf (":*?\"<>|") || p.containsOnly (". ") || p.endsWithChar ('.')) return {};
        f = f.getChildFile (p);
    }
    return f == card || f.isAChildOf (card) ? f : juce::File();
}
void HostOS::addSymbols (std::unordered_map<std::string, void*>& m)
{
    m["f_open"] = (void*) fOpenOnCard; m["f_close"] = (void*) fClose; m["f_read"] = (void*) fRead; m["f_write"] = (void*) fWrite; m["f_lseek"] = (void*) fLseek; m["f_truncate"] = (void*) fTruncate; m["f_sync"] = (void*) fSync;
    m["f_stat"] = (void*) fStat; m["f_opendir"] = (void*) fOpendir; m["f_readdir"] = (void*) fReaddir; m["f_closedir"] = (void*) fClosedir; m["f_mkdir"] = (void*) fMkdir; m["f_unlink"] = (void*) fUnlink; m["f_rename"] = (void*) fRename; m["f_getcwd"] = (void*) fGetcwd; m["f_getfree"] = (void*) fGetfree; m["f_mkfs"] = (void*) +[] (const char*, int, unsigned) { return (int) FR_DENIED; }; m["plx_card_ready"] = (void*) cardReady; m["plx_sys_lock"] = (void*) sysLock; m["plx_sys_unlock"] = (void*) sysUnlock;
    m["chThdCreateStatic"] = (void*) thdCreate; m["chThdTerminate"] = (void*) thdTerminate; m["chThdWait"] = (void*) thdWait; m["chThdShouldTerminate"] = (void*) thdShouldTerminate; m["chThdSleepMilliseconds"] = (void*) thdSleepMs;
    m["chEvtSignal"] = (void*) evtSignal; m["chEvtWaitAnyTimeout"] = (void*) evtWait; m["chTimeNow"] = (void*) timeNow; m["chThdExit"] = (void*) +[] (int) {}; for (auto* n : { "sysmon_disable_blinker", "sysmon_enable_blinker" }) m[n] = (void*) +[] {}; m["report_fatfs_error"] = (void*) fatError;
}
