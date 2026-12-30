// In-memory C compiler (MIR). One JitModule == one compiled module instance.
#pragma once
#include <memory>
#include <string>
#include <unordered_map>

struct JitModule
{
    ~JitModule();
    // Returns nullptr and fills `error` when the source does not compile.
    static std::unique_ptr<JitModule> compile (const std::string& source, const std::string& name,
                                               const std::unordered_map<std::string, void*>& externs,
                                               std::string& error);
    void* symbol (const std::string& name) const
    {
        auto it = symbols.find (name);
        return it == symbols.end() ? nullptr : it->second;
    }
private:
    JitModule() = default;
    void* ctx = nullptr;
    std::unordered_map<std::string, void*> symbols;
};
