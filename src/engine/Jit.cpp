#include "Jit.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <set>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
#else
 #include <csetjmp>
 #include <csignal>
 #include <mutex>
 #if defined(__APPLE__) && defined(__aarch64__)
  #include <pthread.h>
 #endif
#endif
extern "C" {
#include "mir.h"
#include "mir-gen.h"
#include "c2mir/c2mir.h"
}

namespace
{
struct JitError : std::runtime_error { using std::runtime_error::runtime_error; };

void MIR_NO_RETURN onMirError (MIR_error_type_t, const char* format, ...)
{
    char buf[1024];
    va_list a; va_start (a, format); vsnprintf (buf, sizeof buf, format, a); va_end (a);
    throw JitError (buf);
}

struct Log { std::string text; int count = 0; };

void onCompilerLog (void* self, c2mir_log_type type, const c2mir_pos* pos, const char* message, va_list args)
{
    if (type == c2mir_log_verbose || type == c2mir_log_warning) return;
    auto& log = *static_cast<Log*> (self);
    if (++log.count > 6) return;
    char buf[1024];
    vsnprintf (buf, sizeof buf, message, args);
    if (pos != nullptr && pos->lno > 0) log.text += (pos->fname ? std::string (pos->fname) : std::string ("?")) + ":" + std::to_string (pos->lno) + ": ";
    log.text += buf;
    if (log.text.empty() || log.text.back() != '\n') log.text += '\n';
}

struct Source { const char* p; const char* end; };
int readChar (void* d) { auto& s = *static_cast<Source*> (d); return s.p < s.end ? (unsigned char) *s.p++ : EOF; }

// ARM's SDIV/UDIV give 0 for x/0 and wrap INT_MIN/-1; x86 raises a fault that would kill the
// host. Rewrite every integer division so it behaves like the ARM instruction.
void guardDivisions (MIR_context_t ctx, MIR_item_t fn)
{
    std::vector<MIR_insn_t> divs;
    for (auto* i = DLIST_HEAD (MIR_insn_t, fn->u.func->insns); i; i = DLIST_NEXT (MIR_insn_t, i))
        switch (i->code)
        {
            case MIR_DIV: case MIR_DIVS: case MIR_UDIV: case MIR_UDIVS:
            case MIR_MOD: case MIR_MODS: case MIR_UMOD: case MIR_UMODS: divs.push_back (i); break;
            default: break;
        }

    for (auto* i : divs)
    {
        const auto code = i->code;
        const bool isShort  = code == MIR_DIVS || code == MIR_UDIVS || code == MIR_MODS || code == MIR_UMODS;
        const bool isSigned = code == MIR_DIV || code == MIR_DIVS || code == MIR_MOD || code == MIR_MODS;
        const bool isMod    = code == MIR_MOD || code == MIR_MODS || code == MIR_UMOD || code == MIR_UMODS;
        auto dst = i->ops[0], a = i->ops[1], b = i->ops[2];
        if (b.mode == MIR_OP_INT || b.mode == MIR_OP_UINT)
        {
            const auto v = b.mode == MIR_OP_INT ? b.u.i : (int64_t) b.u.u;
            if ((isShort ? (int64_t) (int32_t) v : v) != 0 && (isShort ? (int64_t) (int32_t) v : v) != -1) continue;
        }
        auto newReg = [&] { return MIR_new_reg_op (ctx, _MIR_new_temp_reg (ctx, MIR_T_I64, fn->u.func)); };
        auto ra = newReg(), rb = newReg(), rt = newReg();
        auto* zero = MIR_new_label (ctx); auto* neg = MIR_new_label (ctx); auto* end = MIR_new_label (ctx);
        auto put = [&] (MIR_insn_t n) { MIR_insert_insn_before (ctx, fn, i, n); };
        put (MIR_new_insn (ctx, MIR_MOV, ra, a));
        put (MIR_new_insn (ctx, MIR_MOV, rb, b));
        put (MIR_new_insn (ctx, isShort ? MIR_BEQS : MIR_BEQ, MIR_new_label_op (ctx, zero), rb, MIR_new_int_op (ctx, 0)));
        if (isSigned)
            put (MIR_new_insn (ctx, isShort ? MIR_BEQS : MIR_BEQ, MIR_new_label_op (ctx, neg), rb, MIR_new_int_op (ctx, -1)));
        put (MIR_new_insn (ctx, code, rt, ra, rb));
        put (MIR_new_insn (ctx, MIR_JMP, MIR_new_label_op (ctx, end)));
        put (zero);
        put (MIR_new_insn (ctx, MIR_MOV, rt, isMod ? ra : MIR_new_int_op (ctx, 0)));
        put (MIR_new_insn (ctx, MIR_JMP, MIR_new_label_op (ctx, end)));
        put (neg);
        if (isMod) put (MIR_new_insn (ctx, MIR_MOV, rt, MIR_new_int_op (ctx, 0)));
        else       put (MIR_new_insn (ctx, isShort ? MIR_NEGS : MIR_NEG, rt, ra));
        put (end);
        put (MIR_new_insn (ctx, MIR_MOV, dst, rt));
        MIR_remove_insn (ctx, fn, i);
    }
}

// Some modules use a variable that they never gave a value ("for (int n; n < 9; ++n)"). What it holds then depends on
// the system: 0 here, a crash there. Give every variable that may be read first a 0; MIR removes the ones nobody needs.
void clearLocals (MIR_context_t ctx, MIR_item_t fn)
{
    auto* f = fn->u.func; std::set<MIR_reg_t> written, unset;
    auto reads = [&] (MIR_reg_t r) { if (r != 0 && written.count (r) == 0) unset.insert (r); };
    for (auto* i = DLIST_HEAD (MIR_insn_t, f->insns); i; i = DLIST_NEXT (MIR_insn_t, i))
    {
        if (i->code == MIR_LABEL) { written.clear(); continue; }      // code from elsewhere can arrive here
        std::vector<MIR_reg_t> out;
        for (size_t k = 0; k < i->nops; ++k)
        {
            const auto& op = i->ops[k]; int isOut = 0; MIR_insn_op_mode (ctx, i, k, &isOut);
            if (op.mode == MIR_OP_MEM) { reads (op.u.mem.base); reads (op.u.mem.index); }
            else if (op.mode == MIR_OP_REG) { if (isOut) out.push_back (op.u.reg); else reads (op.u.reg); }
        }
        written.insert (out.begin(), out.end());
    }
    for (size_t k = 0; k < f->nargs; ++k) unset.erase (MIR_reg (ctx, VARR_GET (MIR_var_t, f->vars, k).name, f));
    for (const auto r : unset)
    {
        const auto to = MIR_new_reg_op (ctx, r);
        switch (MIR_reg_type (ctx, r, f))
        {
            case MIR_T_F:  MIR_prepend_insn (ctx, fn, MIR_new_insn (ctx, MIR_FMOV, to, MIR_new_float_op (ctx, 0))); break;
            case MIR_T_D:  MIR_prepend_insn (ctx, fn, MIR_new_insn (ctx, MIR_DMOV, to, MIR_new_double_op (ctx, 0))); break;
            case MIR_T_LD: MIR_prepend_insn (ctx, fn, MIR_new_insn (ctx, MIR_LDMOV, to, MIR_new_ldouble_op (ctx, 0))); break;
            default:       MIR_prepend_insn (ctx, fn, MIR_new_insn (ctx, MIR_MOV, to, MIR_new_int_op (ctx, 0))); break;
        }
    }
}

// Malformed input can make c2mir dereference null. Contain it: a typo in the module editor must
// never take the DAW down. Only hardware faults are handled, C++ exceptions pass through.
#ifdef _WIN32
int faultFilter (unsigned long code)
{
    return code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_ILLEGAL_INSTRUCTION
               || code == 0x40000015 /* abort */ ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}
int compileGuarded (MIR_context_t ctx, c2mir_options* o, Source* s, const char* name)
{
    __try { return c2mir_compile (ctx, o, readChar, s, name, nullptr); }
    __except (faultFilter (GetExceptionCode())) { return -1; }
}
#else
// Signals belong to the whole program: our handlers are only installed while something compiles, and a fault in
// any other thread goes to the handler that was there before.
constexpr int faults[] { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT };
struct sigaction previous[std::size (faults)];
std::mutex handlerLock; int compiling = 0;
thread_local sigjmp_buf* recovery = nullptr;

void onFault (int sig, siginfo_t* info, void* context)
{
    if (recovery) siglongjmp (*recovery, 1);
    for (size_t i = 0; i < std::size (faults); ++i)
        if (faults[i] == sig)
        {
            auto& p = previous[i];
            if ((p.sa_flags & SA_SIGINFO) != 0) p.sa_sigaction (sig, info, context);
            else if (p.sa_handler == SIG_DFL) sigaction (sig, &p, nullptr);     // the instruction runs again and the system handles it
            else if (p.sa_handler != SIG_IGN) p.sa_handler (sig);
            return;
        }
}
struct FaultHandlers
{
    FaultHandlers()
    {
        const std::lock_guard g (handlerLock); if (compiling++ > 0) return;
        struct sigaction a {}; a.sa_sigaction = onFault; a.sa_flags = SA_SIGINFO; sigemptyset (&a.sa_mask);
        for (size_t i = 0; i < std::size (faults); ++i) sigaction (faults[i], &a, &previous[i]);
    }
    ~FaultHandlers()
    {
        const std::lock_guard g (handlerLock); if (--compiling > 0) return;
        for (size_t i = 0; i < std::size (faults); ++i) sigaction (faults[i], &previous[i], nullptr);
    }
};
int compileGuarded (MIR_context_t ctx, c2mir_options* o, Source* s, const char* name)
{
    const FaultHandlers handlers; sigjmp_buf here;
    if (sigsetjmp (here, 1) != 0) { recovery = nullptr; return -1; }
    recovery = &here;
    try { const int r = c2mir_compile (ctx, o, readChar, s, name, nullptr); recovery = nullptr; return r; }
    catch (...) { recovery = nullptr; throw; }
}
#endif
} // namespace

JitModule::~JitModule() { if (ctx) MIR_finish (static_cast<MIR_context_t> (ctx)); }

std::unique_ptr<JitModule> JitModule::compile (const std::string& source, const std::string& name,
                                               const std::unordered_map<std::string, void*>& externs, std::string& error)
{
    std::unique_ptr<JitModule> result (new JitModule());
    Log log;
    try
    {
        auto ctx = MIR_init();
        MIR_set_error_func (ctx, onMirError);
        c2mir_init (ctx);
        c2mir_options opt {};
        opt.ignore_warnings_p = 1;
        opt.console_log = onCompilerLog;
        opt.console_instance = &log;
        Source src { source.data(), source.data() + source.size() };
        const int status = compileGuarded (ctx, &opt, &src, name.c_str());
        if (status < 0) { error = log.text + "internal compiler error (unsupported construct)"; return nullptr; }
        const bool ok = status != 0;
        c2mir_finish (ctx);
        if (! ok || log.count > 0)
        {
            error = log.text.empty() ? "compilation failed" : log.text;
            MIR_finish (ctx);
            return nullptr;
        }
        for (auto& [n, p] : externs) MIR_load_external (ctx, n.c_str(), p);
        for (auto* m = DLIST_HEAD (MIR_module_t, *MIR_get_module_list (ctx)); m; m = DLIST_NEXT (MIR_module_t, m))
        {
            for (auto* it = DLIST_HEAD (MIR_item_t, m->items); it; it = DLIST_NEXT (MIR_item_t, it))
                if (it->item_type == MIR_func_item) { clearLocals (ctx, it); guardDivisions (ctx, it); }
            MIR_load_module (ctx, m);
        }
        MIR_gen_init (ctx);
        MIR_gen_set_optimize_level (ctx, 2);
        MIR_link (ctx, MIR_set_gen_interface, nullptr);
        for (auto* m = DLIST_HEAD (MIR_module_t, *MIR_get_module_list (ctx)); m; m = DLIST_NEXT (MIR_module_t, m))
            for (auto* it = DLIST_HEAD (MIR_item_t, m->items); it; it = DLIST_NEXT (MIR_item_t, it))
                if (it->item_type == MIR_func_item || it->item_type == MIR_data_item || it->item_type == MIR_bss_item
                    || it->item_type == MIR_ref_data_item)
                    if (auto* n = MIR_item_name (ctx, it); n != nullptr && it->addr != nullptr)
                        result->symbols.emplace (n, it->addr);
        MIR_gen_finish (ctx);
        result->ctx = ctx;
        return result;
    }
    catch (const JitError& e)
    {
        error = log.text + e.what();   // the half-built context is abandoned: MIR cannot unwind it safely
       #if defined(__APPLE__) && defined(__aarch64__)
        if (pthread_jit_write_protect_supported_np()) pthread_jit_write_protect_np (true);     // MIR may have stopped while this thread could write code; then it cannot run any
       #endif
        return nullptr;
    }
}
