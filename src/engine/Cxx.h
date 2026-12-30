// Turns the simple C++ that some modules use into C: classes with methods, constructors and single inheritance,
// namespaces, casts. Templates, operators and exceptions are not supported; such a module gets a compiler error.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

class Cxx
{
public:
    static bool neededFor (const std::string& codeWithoutComments);
    std::string declarations (const std::string& code, const std::string& usedBy);      // classes become structs and functions; classes that nothing uses are left out
    std::string body (const std::string& code);              // code that runs inside a function
    std::string startup() const { return onStart; }          // constructor calls of global objects

private:
    struct Tok { enum Kind { Id, Num, Str, Op, Space, Directive } kind; std::string s; };
    using Toks = std::vector<Tok>;
    struct Method { std::string name, result; Toks params, inits, code; bool isStatic = false, defined = false; };
    struct Field { std::string name, type, array; bool pointer = false; Toks init; };
    struct Class { std::string name, base, fieldText; std::vector<Field> fields; std::vector<Method> methods; std::map<std::string, std::string> constants; std::string before; Toks all; };
    struct Scope { const Class* self = nullptr; std::map<std::string, std::string> types; std::set<std::string> names; };

    static Toks scan (const std::string&);
    static std::string text (const Toks&, size_t from = 0, size_t to = std::string::npos);
    static size_t next (const Toks&, size_t);                // next token that is not white space
    static size_t match (const Toks&, size_t open);
    Toks clean (Toks);
    void parseClass (const std::string& name, const std::string& base, const Toks& body, Class&);
    void addField (Class&, const Toks& statement);
    std::string classToC (const Class&);
    std::string macro (const std::string& directive);
    const Class* find (const std::string& n) const { auto it = classes.find (n); return it == classes.end() ? nullptr : &it->second; }
    const Method* findMethod (const Class*, const std::string&, const Class*& owner) const;
    const Field* findField (const Class*, const std::string&) const;
    std::string constant (const Class*, const std::string&) const;
    bool needsConstructor (const Class&) const;
    bool hasEmptyConstructor (const Class&) const;
    std::string construct (const Class&, const std::string& address, const std::string& args) const;
    std::string objects (const Toks&, size_t& i, Scope&, std::string* start);
    std::string code (const Toks&, Scope&);
    std::string expression (const Toks&, size_t& i, Scope&);
    void addParams (const Toks&, Scope&) const;
    std::map<std::string, Class> classes; std::vector<std::string> order; std::set<std::string> spaces { "std", "stmlib" }; std::map<std::string, std::string> globals; std::string onStart; std::set<std::string> statementMacros;     // "MACRO  name = 1;" is no declaration
};
