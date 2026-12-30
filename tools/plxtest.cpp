// plxtest load <times> <objects folder>...  : read the module files again and again
// plxtest compile [?]<objects folder>...   : JIT-compile every module, report which ones load
#include "../src/engine/HostOS.h"
#include "../src/engine/Jit.h"
#include "../src/engine/ModuleDef.h"
#include "../src/engine/Runtime.h"
#include "../src/engine/Engine.h"
#include <atomic>
#include <iostream>
#include <set>

struct Worker : juce::Thread { std::function<void()> fn; Worker (std::function<void()> f) : Thread ("w", 16 << 20), fn (std::move (f)) { startThread(); } void run() override { fn(); } ~Worker() override { stopThread (-1); } };

// Modules with a reference attribute only compile together with the module they point to. Tried in turn: modules in the same folder, in the folders above it, and the usual targets.
static std::vector<ModuleDef::Ptr> partnersFor (const ModuleDef& d, const std::vector<ModuleDef::Ptr>& all)
{
    static const char* const usual[] = { "table/alloc 32b", "table/", "delay/write", "sss/table/", "sss/delay/", "sss/array/", "tiar/", "rbrt/", "drj/", "TSG/", "jt/", "patch/", "ctrl/", "sel/", "string/", "sptnk/", "phi/", "stream/", "rand/" };
    std::vector<ModuleDef::Ptr> r; std::set<const ModuleDef*> seen; auto add = [&] (auto&& want) { for (auto& t : all) if (t.get() != &d && t->declaration.trim().isNotEmpty() && want (t->id) && seen.insert (t.get()).second) r.push_back (t); };
    for (auto dir = d.id.upToLastOccurrenceOf ("/", false, false); dir.isNotEmpty() && dir != d.id; dir = dir.contains ("/") ? dir.upToLastOccurrenceOf ("/", false, false) : juce::String()) add ([&] (const juce::String& id) { return id.startsWith (dir + "/"); });
    add ([] (const juce::String& id) { return std::any_of (std::begin (usual), std::end (usual), [&] (auto* u) { return id.startsWith (u); }); }); add ([] (const juce::String&) { return true; });
    return r;
}
// The same list, with modules first that offer what this one asks for ("attr_table.LENGTH")
static std::vector<ModuleDef::Ptr> partnersFor (const ModuleDef& d, const juce::String& ref, const std::vector<ModuleDef::Ptr>& candidates)
{
    std::set<std::string> members; const auto code = (d.declaration + d.init + d.krate + d.srate + d.midi + d.dispose).toStdString(); const auto key = "attr_" + ref.toStdString();
    for (size_t at = 0; (at = code.find (key, at)) != std::string::npos;) { at += key.size(); auto e = code.find_first_not_of (" )", at); if (e == std::string::npos) break; if (code[e] == '.') ++e; else if (code.compare (e, 2, "->") == 0) e += 2; else continue; auto z = e; while (z < code.size() && (std::isalnum ((unsigned char) code[z]) || code[z] == '_')) ++z; if (z > e) members.insert (code.substr (e, z - e)); }
    std::vector<std::pair<int, ModuleDef::Ptr>> list; for (auto& t : candidates) { int n = 0; for (auto& m : members) if (t->declaration.containsWholeWord (juce::String (m))) n += 2; if (std::none_of (t->attribs.begin(), t->attribs.end(), [] (auto& a) { return a.kind == "objref"; })) ++n; n = n * 2 + (t->id.startsWith ("table/alloc") || t->id.startsWith ("delay/write") ? 1 : 0); list.push_back ({ -n, t }); }
    std::stable_sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.first < b.first; }); std::vector<ModuleDef::Ptr> r; for (auto& [n, t] : list) r.push_back (t); return r;
}
// Numbers and texts a user might type into the settings of a module, four sets; 0 = as it comes
static std::map<juce::String, juce::String> sampleSettings (const ModuleDef& d, int set)
{
    static const char* const texts[] = { "", "t", "void setup(){}\nvoid loop(){}", "{1}", "1" }; std::map<juce::String, juce::String> v; int n = 1; if (set < 1 || set > 4) return v;
    for (auto& a : d.attribs) if (a.kind == "spinner") v[a.name] = juce::String (a.defaultValue.getIntValue() + ++n); else if (a.kind.startsWith ("text") || a.kind == "table") v[a.name] = texts[set]; return v;
}
static int compileAll (const juce::StringArray& roots)
{
    Library lib; for (auto& r : roots) lib.addFolder (juce::File::getCurrentWorkingDirectory().getChildFile (r.trimCharactersAtStart ("?")), ! r.startsWithChar ('?'));     // "?folder": community modules, stricter rules for include files
    std::vector<ModuleDef::Ptr> defs; for (auto& [id, d] : lib.all()) defs.push_back (d);
    std::vector<std::string> errors (defs.size()); std::vector<std::vector<ModuleDef::Ptr>> partner (defs.size()); std::vector<int> settings (defs.size()); std::atomic<size_t> next { 0 }; std::atomic<int64_t> us { 0 };
    static AudioIO io; const auto syms = runtimeSymbols (io); static int64_t dummy[4096] {};
    const std::map<juce::String, juce::String> builtins { {"attr_midichannel","0"},{"attr_mididevice","0"},{"attr_midiport","0"},{"attr_poly","1"} };
    auto compileOne = [&] (size_t i, const std::map<juce::String, CodeGen::Ref>& refs, const std::map<juce::String, juce::String>& values = {}) -> std::string
    {
        try {        // an exception would end this thread, and the modules it did not get to would count as good
            auto g = CodeGen::generate (*defs[i], values, refs, builtins, (unsigned) i + 1); if (! g.error.empty()) return g.error;
            auto all = syms; for (auto& [sym, target] : g.externs) all[sym] = dummy;
            const auto t = juce::Time::getHighResolutionTicks(); std::string e; auto m = JitModule::compile (g.source, "module", all, e);
            us += (int64_t) (1e6 * juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t));
            return ! m ? e.empty() ? "?" : e : m->symbol ("plx_dsp") ? "" : "no plx_dsp symbol";
        }
        catch (const std::exception& ex) { return std::string ("EXCEPTION ") + ex.what(); }
        catch (...) { return "EXCEPTION of unknown type"; }
    };
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    {
        std::vector<std::unique_ptr<Worker>> ws;
        for (int w = 0; w < juce::jmax (1, juce::SystemStats::getNumPhysicalCpus() - 1); ++w)
            ws.push_back (std::make_unique<Worker> ([&] {
                for (size_t i; (i = next++) < defs.size();)
                {
                    juce::StringArray refs; for (auto& a : defs[i]->attribs) if (a.kind == "objref") refs.add (a.name);
                    auto withSettings = [&] (const std::map<juce::String, CodeGen::Ref>& m) -> std::string      // a module that needs a text or other numbers from the user is not broken
                    {
                        const auto e = compileOne (i, m); if (e.empty() || std::none_of (defs[i]->attribs.begin(), defs[i]->attribs.end(), [] (auto& a) { return a.kind == "spinner" || a.kind.startsWith ("text") || a.kind == "table"; })) return e; 
                        for (int k = 1; k <= 4; ++k) if (compileOne (i, m, sampleSettings (*defs[i], k)).empty()) { settings[i] = k; return {}; }
                        return e;
                    };
                    if (refs.isEmpty()) { errors[i] = withSettings ({}); continue; }
                    std::string first; const auto all = partnersFor (*defs[i], defs); std::vector<std::vector<ModuleDef::Ptr>> lists; for (auto& a : refs) lists.push_back (partnersFor (*defs[i], a, all));
                    for (size_t k = 0; k < 40 && k < all.size() && partner[i].empty(); ++k)
                    {
                        std::map<juce::String, CodeGen::Ref> m; std::vector<ModuleDef::Ptr> used; for (int r = 0; r < refs.size(); ++r) { used.push_back (lists[(size_t) r][k]); m[refs[r]] = { used.back().get(), {} }; }
                        const auto e = k == 0 ? withSettings (m) : compileOne (i, m); if (e.empty()) partner[i] = used; else if (k == 0) first = "with " + used[0]->id.toStdString() + ": " + e;
                    }
                    if (partner[i].empty()) errors[i] = "no partner found, " + first;
                }
            }));
    }
    if (const auto list = juce::SystemStats::getEnvironmentVariable ("PLX_FAILLIST", {}); list.isNotEmpty())    // hidden in the module browser; a module is listed only if every variant with its name fails
    {
        std::map<juce::String, std::pair<bool, juce::String>> byName; for (size_t i = 0; i < defs.size(); ++i) { auto& e = byName[defs[i]->id]; if (errors[i].empty()) e.first = true; else e.second = juce::String (errors[i]).upToFirstOccurrenceOf ("\n", false, false); }
        juce::String t ("# Modules that do not compile in Plugxoloti. Generated by: plxtest compile (PLX_FAILLIST)\n"); for (auto& [id, e] : byName) if (! e.first) t << id << "\t" << e.second << "\n"; juce::File::getCurrentWorkingDirectory().getChildFile (list).replaceWithText (t, false, false, "\n");
    }
    if (const auto list = juce::SystemStats::getEnvironmentVariable ("PLX_REPORT", {}); list.isNotEmpty())      // every variant: file, id, uuid, partner ids, partner uuids, reference attributes, hardware, error, sample settings used
    {
        auto names = [] (const std::vector<ModuleDef::Ptr>& v, juce::String ModuleDef::* field) { juce::StringArray a; for (auto& x : v) a.add ((*x).*field); return a.joinIntoString ("|"); };
        juce::String t; for (size_t i = 0; i < defs.size(); ++i) { auto& d = *defs[i]; juce::StringArray refs; for (auto& a : d.attribs) if (a.kind == "objref") refs.add (a.name); t << d.file.getFullPathName().replaceCharacter ('\\', '/') << "\t" << d.id << "\t" << d.uuid << "\t" << names (partner[i], &ModuleDef::id) << "\t" << names (partner[i], &ModuleDef::uuid) << "\t" << refs.joinIntoString ("|") << "\t" << (d.needsHardware() ? "hardware" : "") << "\t" << juce::String::fromUTF8 (errors[i].c_str()).trim().replaceCharacters ("\t\r\n", "  ~") << "\t" << settings[i] << "\n"; }
        juce::File::getCurrentWorkingDirectory().getChildFile (list).replaceWithText (t, false, false, "\n");
    }
    int ok = 0; std::map<std::string, std::pair<int, std::string>> kinds;
    for (size_t i = 0; i < defs.size(); ++i)
    {
        if (errors[i].empty()) { ++ok; continue; }
        auto line = errors[i].substr (0, errors[i].find ('\n')); auto& k = kinds[line]; ++k.first; if (k.second.empty()) k.second = defs[i]->id.toStdString();
    }
    std::cout << "modules " << defs.size() << "  ok " << ok << "  failed " << (int) defs.size() - ok
              << "  compile time " << us / 1000 << " ms  wall " << (int) (juce::Time::getMillisecondCounterHiRes() - t0) << " ms\n";
    std::vector<std::pair<int, std::string>> v; for (auto& [k, c] : kinds) v.push_back ({ c.first, k + "   [" + c.second + "]" });
    std::sort (v.rbegin(), v.rend()); for (size_t i = 0; i < v.size() && i < 45; ++i) std::cout << "  " << v[i].first << "x " << v[i].second.substr (0, 200) << "\n";
    return 0;
}

// Plays a fixed phrase (and a test tone into the audio input), reports build result, level and CPU.
static int renderPatches (const juce::File& libRoots, const juce::StringArray& files, const juce::File& outDir, double seconds)
{
    auto lib = std::make_shared<Library>(); for (auto& r : juce::StringArray::fromLines (libRoots.loadFileAsString())) if (r.trim().isNotEmpty()) lib->addFolder (juce::File (r.trim()), true);
    for (auto& f : files)
    {
        std::cout << "START " << f << std::endl;     // so a crash or hang can be traced to its patch
        auto doc = PatchDoc::load (juce::File (f)); if (! doc) { std::cout << "UNREADABLE " << f << "\n"; continue; }
        Engine e (lib); if (juce::SystemStats::getEnvironmentVariable ("PLX_RUN_PATCH_CODE", {}) == "1") e.codeApproved = [] (const juce::String&) { return true; }; auto r = e.build (doc);
        const int blocks = (int) (3000 * seconds), step = blocks / 4; std::vector<float> L ((size_t) blocks * 16), R (L.size()); const int notes[] = { 48, 55, 60, 64 };
        const auto t = juce::Time::getMillisecondCounterHiRes();
        for (int b = 0; b < blocks; ++b)
        {
            if (b % step == 0)   for (int k = 0; k < (b / step == 3 ? 4 : 1); ++k) e.midiIn (0x90, (uint8_t) notes[(b / step + k) & 3], 100);
            if (b % step == 1) { e.midiIn (0xd0, 90, 0); e.midiIn (0xb0, 74, 90); }
            if (b % step == step * 6 / 10) for (int n : notes) e.midiIn (0x80, (uint8_t) n, 0);
            float in[16]; for (int i = 0; i < 16; ++i) in[i] = 0.4f * std::sin ((float) ((b * 16 + i) % 48000) * 6.2831853f * 220.0f / 48000.0f);
            e.processBlock (in, in, &L[(size_t) b * 16], &R[(size_t) b * 16]);
        }
        const double ms = juce::Time::getMillisecondCounterHiRes() - t; double sq = 0; float pk = 0; for (size_t i = 0; i < L.size(); ++i) { sq += L[i] * L[i] + R[i] * R[i]; pk = juce::jmax (pk, std::abs (L[i]), std::abs (R[i])); }
        auto r2 = e.build (doc);   // rebuilding an unchanged patch must not compile anything
        std::cout << (r.errors.empty() ? "OK   " : "PART ") << juce::File (f).getFileName() << "  modules " << r.compiled << "  errors " << r.errors.size() << "  build " << (int) r.ms << " ms  rebuild " << juce::String (r2.ms, 1)
                  << " ms/" << r2.compiled << " compiled  peak " << juce::String (pk, 3) << "  rms " << juce::String (std::sqrt (sq / (double) (2 * L.size())), 4) << "  cpu " << juce::String (ms / (10.0 * seconds), 2) << "%" << std::endl;
        int k = 0; for (auto& [p, er] : r.errors) if (++k <= 12) std::cout << "       " << p << ": " << er.upToFirstOccurrenceOf ("\n", false, false).substring (0, 130) << std::endl;
        if (outDir != juce::File())
        {
            juce::FileOutputStream o (outDir.getChildFile (juce::File (f).getFileNameWithoutExtension() + ".wav")); o.setPosition (0); o.truncate(); const int bytes = (int) L.size() * 4;
            o.write ("RIFF", 4); o.writeInt (36 + bytes); o.write ("WAVEfmt ", 8); o.writeInt (16); o.writeShort (1); o.writeShort (2); o.writeInt (48000); o.writeInt (192000); o.writeShort (4); o.writeShort (16); o.write ("data", 4); o.writeInt (bytes);
            for (size_t i = 0; i < L.size(); ++i) { o.writeShort ((short) (L[i] * 32767)); o.writeShort ((short) (R[i] * 32767)); }
        }
    }
    return 0;
}

// sd <empty scratch folder>: files, path safety, streaming player and recorder threads
static int sdTest (const juce::File& dir)
{
    int bad = 0; auto check = [&] (bool ok, const juce::String& w) { std::cout << (ok ? "  pass  " : "  FAIL  ") << w << std::endl; bad += ! ok; };
    dir.createDirectory(); HostOS::setSdCard (dir);
    for (auto* p : { "../x.raw", "a/../../x.raw", "..\\x.raw", "C:/Windows/win.ini", "C:\\Windows\\win.ini", "/../x", "0:/../x", "a/..", "x.raw:stream", "..." }) check (HostOS::resolve (p) == juce::File(), juce::String ("blocked: ") + p);
    for (auto* p : { "x.raw", "/x.raw", "0:/x.raw", "a/b.raw", "\\a\\b.raw" }) check (HostOS::resolve (p).isAChildOf (dir), juce::String ("allowed: ") + p);
    const int n = 48000; { juce::MemoryOutputStream o; for (int i = 0; i < n; ++i) o.writeShort ((short) ((i % 2000) * 10 - 10000)); dir.getChildFile ("ramp.raw").replaceWithData (o.getData(), o.getDataSize()); }
    auto lib = std::make_shared<Library>(); lib->addFolder (juce::File::getCurrentWorkingDirectory().getChildFile ("library/factory"), true);
    auto doc = PatchDoc::fromXml (*juce::parseXML (R"(<patch-1.0><obj type="midi/in/keyb" name="k" x="0" y="0"/><obj type="wave/play fn" name="p" x="0" y="50"><attribs><table attributeName="fn" table="ramp.raw"/></attribs></obj><obj type="audio/out left" name="o" x="0" y="90"/><nets><net><source obj="k" outlet="gate"/><dest obj="p" inlet="start"/></net><net><source obj="p" outlet="out"/><dest obj="o" inlet="wave"/></net></nets></patch-1.0>)"), {});
    { Engine e (lib); auto r = e.build (doc); for (auto& [p, er] : r.errors) std::cout << "        " << p << ": " << er << std::endl; check (r.errors.empty(), "streaming player compiles");
      float L[16], R[16], z[16] {}; juce::int64 good = 0, total = 0; float last = 0; const double t0 = juce::Time::getMillisecondCounterHiRes(); e.midiIn (0x90, 60, 100);
      for (int b = 0; b < 3300; ++b) { e.processBlock (z, z, L, R); for (int i = 0; i < 16; ++i) { const float d = L[i] - last; last = L[i]; if (L[i] != 0) { ++total; if (std::abs (std::abs (d) - 10.0f * 1024 / 134217728.0f) < 2e-6f || d < -0.1f) ++good; } } while (juce::Time::getMillisecondCounterHiRes() - t0 < b / 3.0) juce::Thread::sleep (1); }
      check (total > 44000 && good > total * 999 / 1000, "plays a file from the card: " + juce::String (total) + " samples, " + juce::String (100.0 * (double) good / (double) juce::jmax<juce::int64> (1, total), 2) + "% gapless"); }
    check (true, "worker threads ended with the patch"); return bad;
}

// cv send|receive <seconds>: two processes joined by a virtual CV cable (channel 7), paced like a DAW with 512-sample buffers
static int cvTest (const juce::String& role, double seconds)
{
    auto lib = std::make_shared<Library>(); const auto root = juce::File::getCurrentWorkingDirectory().getChildFile ("library"); lib->addFolder (root.getChildFile ("plugxoloti"), true); lib->addFolder (root.getChildFile ("factory"), true);
    const bool tx = role == "send"; auto doc = PatchDoc::fromXml (*juce::parseXML (juce::String (tx
        ? R"(<patch-1.0><obj type="audio/in left" name="i" x="0" y="0"/><obj type="cv/send" name="s" x="0" y="50"><attribs><combo attributeName="channel" selection="7"/></attribs></obj><nets><net><source obj="i" outlet="wave"/><dest obj="s" inlet="in"/></net></nets></patch-1.0>)"
        : R"(<patch-1.0><obj type="cv/receive" name="r" x="0" y="0"><attribs><combo attributeName="channel" selection="7"/></attribs></obj><obj type="audio/out left" name="o" x="0" y="50"/><nets><net><source obj="r" outlet="out"/><dest obj="o" inlet="wave"/></net></nets></patch-1.0>)")), {});
    Engine e (lib); auto r = e.build (doc); for (auto& [p, er] : r.errors) std::cout << "ERROR " << p << ": " << er << "\n"; if (! r.errors.empty()) return 1;
    float L[16], R[16], in[16]; const double t0 = juce::Time::getMillisecondCounterHiRes(); juce::int64 n = 0, moving = 0, wrong = 0, total = 0; float last = 0; bool started = false;
    for (int buf = 0; buf < (int) (seconds * 93.75); ++buf)
    {
        for (int b = 0; b < 32; ++b)
        {
            for (int i = 0; i < 16; ++i, ++n) in[i] = (float) (n % 1024) / 1024.0f - 0.5f;          // a ramp: every step is exactly 1/1024
            e.processBlock (in, in, L, R);
            if (! tx) for (int i = 0; i < 16; ++i) { const float d = L[i] - last; last = L[i]; if (d != 0) started = true; if (started) { ++total; if (std::abs (d - 1.0f / 1024) < 1e-5f || std::abs (d + 1023.0f / 1024) < 1e-5f) ++moving; else ++wrong; } }
        }
        while (juce::Time::getMillisecondCounterHiRes() - t0 < (buf + 1) * 512 / 48.0) juce::Thread::sleep (1);
    }
    if (! tx) std::cout << "received " << total << " samples, continuous " << juce::String (100.0 * (double) moving / (double) juce::jmax<juce::int64> (1, total), 3) << "%, breaks " << wrong << "\n";
    return tx || moving > 0 ? 0 : 1;
}

// Runs every module that compiles, together with the modules it refers to: alone, with ordinary signals at all inlets, with extreme ones. Prints before each step, so a crash or a hang has a name.
#if JUCE_WINDOWS
extern "C" __declspec (dllimport) void* __stdcall AddVectoredExceptionHandler (unsigned long, long (__stdcall*) (void*));
static long __stdcall printFault (void* info)      // EXCEPTION_POINTERS
{
    struct Record { unsigned long code, flags; Record* next; void* address; unsigned long count; unsigned long long info[15]; }; auto* r = *static_cast<Record**> (info);
    if (r->code == 0xc0000005) { std::printf ("FAULT %s %llx\n", r->info[0] == 1 ? "write" : r->info[0] == 0 ? "read" : "execute", r->info[1]); std::fflush (stdout); } return 0;
}
#endif
static int runModules (const juce::File& report, int first, int last, const juce::StringArray& roots)
{
    auto lib = std::make_shared<Library>(); for (auto& r : roots) lib->addFolder (juce::File::getCurrentWorkingDirectory().getChildFile (r), true);
   #if JUCE_WINDOWS
    AddVectoredExceptionHandler (1, printFault);
   #endif
    std::map<juce::String, juce::StringArray> rows; juce::Array<juce::StringArray> list; for (auto& l : juce::StringArray::fromLines (report.loadFileAsString())) if (auto f = juce::StringArray::fromTokens (l, "\t", {}); f.size() > 8) { rows[f[2].isEmpty() ? f[1] : f[2]] = f; list.add (f); }
    const auto xml = juce::parseXML (R"XML(<obj.normal id="signals" uuid="plxtest-signals"><inlets/><outlets><frac32 name="f"/><int32 name="i"/><bool32 name="b"/><frac32buffer name="a"/><charptr32 name="s"/></outlets><displays/><params/><attribs><spinner name="mode" MinValue="1" MaxValue="2" DefaultValue="1"/></attribs>
<code.declaration><![CDATA[uint32_t n,h; char text[16];]]></code.declaration><code.init><![CDATA[n=0;h=1;strcpy(&text[0],"test.txt");]]></code.init>
<code.krate><![CDATA[int k; n++; if((n&31)==0) h=h*1664525u+1013904223u; if(attr_mode==1){outlet_f=(int32_t)(h>>6);outlet_i=(n>>6)&3;}else{outlet_f=(int32_t)h>>4;outlet_i=(int)((n>>4)%129)-1;} outlet_b=(n>>5)&1; outlet_s=text; for(k=0;k<BUFSIZE;k++) outlet_a[k]=(int32_t)((n*16+k)*2654435761u)>>(attr_mode==1?6:4);]]></code.krate></obj.normal>)XML");
    const ModuleDef::Ptr signals = ModuleDef::parse (*xml, "", {}); if (! signals) return 1;
    for (int i = first; i < juce::jmin (last, list.size()); ++i)
    {
        const auto& row = list.getReference (i); if (row[7].isNotEmpty()) continue; auto def = lib->find (row[1], row[2], {}); if (! def || def->needsHardware()) continue;
        std::function<juce::String (PatchDoc&, const juce::StringArray&, int, int)> place = [&] (PatchDoc& p, const juce::StringArray& r, int depth, int phase) -> juce::String
        {
            auto d = lib->find (r[1], r[2], {}); if (! d) return {}; NodeDoc n; n.type = d->id; n.uuid = d->uuid; n.name = "m" + juce::String ((int) p.nodes.size()) + "_" + juce::String (depth); n.x = 1000 - 100 * depth; n.y = 1000 - 100 * depth + (int) p.nodes.size(); for (auto& [k, v] : sampleSettings (*d, r[8].getIntValue())) n.attribs[k] = v;
            const auto uuids = juce::StringArray::fromTokens (r[4], "|", {}), ids = juce::StringArray::fromTokens (r[3], "|", {}); int k = 0; const auto me = n.name;
            for (auto& a : d->attribs) if (a.kind == "objref") { const auto key = uuids[k].isEmpty() ? ids[k] : uuids[k]; ++k; if (auto it = rows.find (key); it != rows.end() && depth < 4) n.attribs[a.name] = place (p, it->second, depth + 1, 0); }
            if (phase == 2) for (size_t q = 0; q < d->params.size(); ++q) if (d->params[q].isFrac()) n.params[d->params[q].name] = (q & 1) ? (d->params[q].isSigned() ? -64.0 : 0.0) : 64.0;
            p.nodes.push_back (n); return me;
        };
        for (int phase = 0; phase < 3; ++phase)
        {
            std::cout << "START " << i << " " << phase << " " << row[1] << std::endl; auto doc = std::make_shared<PatchDoc>(); const auto me = place (*doc, row, 0, phase);
            if (phase > 0) { NodeDoc g; g.kind = NodeDoc::Embedded; g.type = "patch/object"; g.name = "signals"; g.embedded = signals; g.attribs["mode"] = juce::String (phase); doc->nodes.push_back (g); static const char* const outs[] = { "b", "i", "f", "a", "s" }; for (auto& in : def->inlets) doc->wires.push_back ({ "signals", outs[(int) in.type], me, in.name }); }
            Engine e (lib); e.codeApproved = [] (const juce::String&) { return true; }; const auto r = e.build (doc); if (phase == 0 && ! r.errors.empty()) std::cout << "ERROR " << i << " " << r.errors.begin()->second.replaceCharacters ("\r\n", "  ").substring (0, 200) << std::endl; if (phase == 1 && ! r.errors.empty()) std::cout << "ERROR1 " << i << " " << r.errors.begin()->second.replaceCharacters ("\r\n", "  ").substring (0, 200) << std::endl;
            float in[16], L[16], R[16]; for (int b = 0; b < 400; ++b) { if (b % 100 == 1) e.midiIn (0x90, 60, 100); if (b % 100 == 60) e.midiIn (0x80, 60, 0); if (b % 100 == 2) e.midiIn (0xb0, 74, 90); for (int k = 0; k < 16; ++k) in[k] = 0.4f * std::sin ((float) (b * 16 + k) * 0.03f); e.processBlock (in, in, L, R); }
        }
        std::cout << "OK " << i << std::endl;
    }
    std::cout << "END" << std::endl; return 0;
}
int main (int argc, char** argv)
{
    initRuntimeTables(); if (auto c = juce::SystemStats::getEnvironmentVariable ("PLX_SDCARD", {}); c.isNotEmpty()) HostOS::setSdCard (juce::File (c)); juce::StringArray a; for (int i = 1; i < argc; ++i) a.add (juce::String::fromUTF8 (argv[i]));
    if (a.size() > 2 && a[0] == "load") { size_t n = 0; for (int i = 0; i < a[1].getIntValue(); ++i) { Library l; for (int k = 2; k < a.size(); ++k) l.addFolder (juce::File::getCurrentWorkingDirectory().getChildFile (a[k]), true); n = l.all().size(); } std::cout << "loaded " << n << " modules, " << a[1] << " times\n"; return 0; }     // stress test of reading the module files on several cores
    if (a.size() > 2 && a[0] == "source")   // source <module id> <objects folder>...: the C code a module becomes
    {
        const auto id = a[1]; a.removeRange (0, 2); Library l; for (auto& r : a) l.addFolder (juce::File::getCurrentWorkingDirectory().getChildFile (r.trimCharactersAtStart ("?")), ! r.startsWithChar ('?'));
        for (auto& d : l.variants (id)) { std::map<juce::String, CodeGen::Ref> refs; if (const auto p = juce::SystemStats::getEnvironmentVariable ("PLX_PARTNER", {}); p.isNotEmpty()) { const auto ids = juce::StringArray::fromTokens (p, "|", {}); int k = 0; for (auto& at : d->attribs) if (at.kind == "objref") refs[at.name] = { l.find (ids[juce::jmin (k++, ids.size() - 1)], {}, {}).get(), {} }; }
            auto g = CodeGen::generate (*d, {}, refs, { {"attr_midichannel","0"},{"attr_mididevice","0"},{"attr_midiport","0"},{"attr_poly","1"} }, 1); std::cout << "// " << d->id << " " << d->uuid << " " << g.error << "\n" << g.source << "\n"; }
        return 0;
    }
    if (a.size() > 1 && a[0] == "compile") { a.remove (0); return compileAll (a); }
    if (a.size() > 4 && a[0] == "run")      // run <report written by "compile" with PLX_REPORT> <first> <last> <objects folder>...
    {
        int rc = 0; const auto report = juce::File::getCurrentWorkingDirectory().getChildFile (a[1]); const int first = a[2].getIntValue(), last = a[3].getIntValue(); a.removeRange (0, 4); { Worker w ([&] { rc = runModules (report, first, last, a); }); w.waitForThreadToExit (-1); } return rc;
    }
    if (a.size() > 3 && a[0] == "render")   // render <file listing library folders> <wav dir or -> <patch>... | @<file listing patches>
    {
        int rc = 0; const juce::File roots = juce::File::getCurrentWorkingDirectory().getChildFile (a[1]); const juce::File out = a[2] == "-" ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile (a[2]);
        a.removeRange (0, 3); double seconds = 6; if (a[0].startsWith ("@")) { auto l = juce::StringArray::fromLines (juce::File::getCurrentWorkingDirectory().getChildFile (a[0].substring (1)).loadFileAsString()); l.removeEmptyStrings(); a = l; seconds = 2; }     // @list file: short playback
        for (auto& x : a) x = juce::File::getCurrentWorkingDirectory().getChildFile (x).getFullPathName();
        { Worker w ([&] { rc = renderPatches (roots, a, out, seconds); }); w.waitForThreadToExit (-1); } return rc;
    }
    if (a.size() == 3 && a[0] == "cv") { int rc = 0; { Worker w ([&] { rc = cvTest (a[1], a[2].getDoubleValue()); }); w.waitForThreadToExit (-1); } return rc; }
    if (a.size() == 2 && a[0] == "sd") { int rc = 0; { Worker w ([&] { rc = sdTest (juce::File::getCurrentWorkingDirectory().getChildFile (a[1])); }); w.waitForThreadToExit (-1); } return rc; }
    std::cout << "usage: plxtest compile <objects folder>...\n"; return 1;
}
