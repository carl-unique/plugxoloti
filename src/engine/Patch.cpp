#include "Patch.h"
using juce::String; using juce::XmlElement;

NodeDoc* PatchDoc::find (const String& n) { for (auto& x : nodes) if (x.name == n && x.kind != NodeDoc::Comment) return &x; return nullptr; }

std::shared_ptr<PatchDoc> PatchDoc::fromXml (const XmlElement& x, const juce::File& folder)
{
    auto p = std::make_shared<PatchDoc>(); p->folder = folder;
    for (auto* e : x.getChildIterator())
    {
        const auto tag = e->getTagName();
        if (tag == "nets")
        {
            for (auto* net : e->getChildIterator())
            {
                WireDoc w; if (auto* s = net->getChildByName ("source")) { w.srcNode = s->getStringAttribute ("obj"); w.outlet = s->getStringAttribute ("outlet"); 
                    if (w.srcNode.contains (" ") && w.outlet.isEmpty()) { w.outlet = w.srcNode.fromLastOccurrenceOf (" ", false, false); w.srcNode = w.srcNode.upToLastOccurrenceOf (" ", false, false); } }
                for (auto* d : net->getChildWithTagNameIterator ("dest"))
                {
                    w.dstNode = d->getStringAttribute ("obj"); w.inlet = d->getStringAttribute ("inlet");
                    if (w.dstNode.contains (" ") && w.inlet.isEmpty()) { w.inlet = w.dstNode.fromLastOccurrenceOf (" ", false, false); w.dstNode = w.dstNode.upToLastOccurrenceOf (" ", false, false); }
                    if (w.srcNode.isNotEmpty()) p->wires.push_back (w);
                }
            }
            continue;
        }
        if (tag == "settings")
        {
            p->rawSettings = std::make_shared<XmlElement> (*e);
            if (auto* m = e->getChildByName ("subpatchmode")) p->mode = m->getAllSubText().trim();
            if (auto* m = e->getChildByName ("MidiChannel")) p->midiChannel = juce::jlimit (1, 16, m->getAllSubText().trim().getIntValue());
            continue;
        }
        if (tag == "notes") { p->notes = e->getAllSubText(); continue; }
        NodeDoc n;
        if (tag == "obj" || tag == "zombie") n.kind = NodeDoc::Module; else if (tag == "patcher") n.kind = NodeDoc::Patcher;
        else if (tag == "patchobj") n.kind = NodeDoc::Embedded; else if (tag == "comment" || tag == "hyperlink") n.kind = NodeDoc::Comment; else continue;
        n.type = e->getStringAttribute ("type"); n.uuid = e->getStringAttribute ("uuid"); n.sha = e->getStringAttribute ("sha");
        n.name = n.kind == NodeDoc::Comment ? e->getStringAttribute ("text", e->getStringAttribute ("name")) : e->getStringAttribute ("name");
        n.x = e->getIntAttribute ("x"); n.y = e->getIntAttribute ("y");
        if (auto* ps = e->getChildByName ("params")) for (auto* q : ps->getChildIterator())
        {
            const auto nm = q->getStringAttribute ("name"); auto v = q->getStringAttribute ("value");
            n.params[nm] = v == "true" ? 1.0 : v.getDoubleValue();
            if (q->getBoolAttribute ("onParent")) n.onParent.insert (nm);
        }
        if (auto* as = e->getChildByName ("attribs")) for (auto* q : as->getChildIterator())
        {
            const auto t = q->getTagName(); auto* st = q->getChildByName ("sText");
            n.attribs[q->getStringAttribute ("attributeName")] = t == "combo" ? q->getStringAttribute ("selection") : t == "objref" ? q->getStringAttribute ("obj")
                : t == "table" ? q->getStringAttribute ("table") : t == "file" ? q->getStringAttribute ("file") : t == "text" ? (st ? st->getAllSubText() : String()) : q->getStringAttribute ("value");
        }
        if (auto* s = e->getChildByName ("subpatch")) n.sub = fromXml (*s, folder);
        if (auto* o = e->getChildByName ("object")) { auto d = std::const_pointer_cast<ModuleDef> (ModuleDef::parse (*o, "embedded/", folder == juce::File() ? juce::File() : folder.getChildFile ("embedded.axo"))); d->root = folder; n.embedded = d; }
        auto raw = std::make_shared<XmlElement> (*e); raw->deleteAllChildElementsWithTagName ("subpatch"); raw->deleteAllChildElementsWithTagName ("object"); n.raw = raw;
        p->nodes.push_back (std::move (n));
    }
    return p;
}

juce::File PatchDoc::localSubPatch (const String& type) const
{
    if (folder == juce::File() || ! isPlainRelativePath (type)) return {}; auto f = folder.getChildFile (type + ".axs"); return f.existsAsFile() ? f : juce::File();
}
std::shared_ptr<PatchDoc> PatchDoc::load (const juce::File& f) { auto x = juce::parseXML (f); return x ? fromXml (*x, f.getParentDirectory()) : nullptr; }

std::shared_ptr<PatchDoc> PatchDoc::clone() const
{
    auto p = std::make_shared<PatchDoc> (*this);
    for (auto& n : p->nodes) if (n.sub) n.sub = n.sub->clone();
    return p;
}

static XmlElement* childOf (XmlElement& e, const char* n) { auto* c = e.getChildByName (n); return c ? c : e.createNewChildElement (n); }

static XmlElement* moduleXml (const ModuleDef&);   // embedded definitions

std::unique_ptr<XmlElement> PatchDoc::toXml() const
{
    auto x = std::make_unique<XmlElement> ("patch-1.0"); x->setAttribute ("appVersion", "1.0.12");
    for (auto& n : nodes)
    {
        auto* e = n.raw ? new XmlElement (*n.raw) : new XmlElement (n.kind == NodeDoc::Patcher ? "patcher" : n.kind == NodeDoc::Embedded ? "patchobj" : n.kind == NodeDoc::Comment ? "comment" : "obj");
        x->addChildElement (e);
        e->setAttribute ("type", n.type); if (n.uuid.isNotEmpty()) e->setAttribute ("uuid", n.uuid);
        e->setAttribute (n.kind == NodeDoc::Comment ? "text" : "name", n.name); e->setAttribute ("x", n.x); e->setAttribute ("y", n.y);
        if (n.kind == NodeDoc::Comment) continue;
        auto* ps = childOf (*e, "params"); auto* as = childOf (*e, "attribs");
        for (auto& [k, v] : n.params)
        {
            XmlElement* q = ps->getChildByAttribute ("name", k);
            if (! q)
            {
                String tag = "frac32.u.map";
                if (n.embedded) for (auto& d : n.embedded->params) if (d.name == k) tag = d.type;
                if (n.raw == nullptr) if (auto it = n.attribs.find ("__ptype_" + k); it != n.attribs.end()) tag = it->second;
                if (tag.startsWith ("frac32.s.mapvsl")) tag = "frac32.s.mapvsl"; else if (tag.startsWith ("frac32.s")) tag = "frac32.s.map"; else if (tag.startsWith ("frac32.u.map") && tag != "frac32.u.mapvsl") tag = "frac32.u.map";
                q = ps->createNewChildElement (tag); q->setAttribute ("name", k);
            }
            q->setAttribute ("value", q->getTagName().startsWith ("frac32") ? String (v) : String ((juce::int64) v));
            if (n.onParent.count (k)) q->setAttribute ("onParent", "true"); else q->removeAttribute ("onParent");
        }
        for (auto& [k, v] : n.attribs)
        {
            if (k.startsWith ("__")) continue;
            XmlElement* q = as->getChildByAttribute ("attributeName", k);
            if (! q) { auto it = n.attribs.find ("__akind_" + k); q = as->createNewChildElement (it != n.attribs.end() ? it->second : String ("combo")); q->setAttribute ("attributeName", k); }
            const auto t = q->getTagName();
            if (t == "text") { q->deleteAllChildElements(); q->createNewChildElement ("sText")->addTextElement (v); }
            else q->setAttribute (t == "combo" ? "selection" : t == "objref" ? "obj" : t == "table" ? "table" : t == "file" ? "file" : "value", v);
        }
        if (n.sub) { auto s = n.sub->toXml(); s->setTagName ("subpatch"); e->addChildElement (s.release()); }
        if (n.embedded) e->addChildElement (moduleXml (*n.embedded));
    }
    auto* nets = x->createNewChildElement ("nets"); std::map<std::pair<String, String>, XmlElement*> bySource;
    for (auto& w : wires)
    {
        auto& net = bySource[{ w.srcNode, w.outlet }];
        if (! net) { net = nets->createNewChildElement ("net"); auto* s = net->createNewChildElement ("source"); s->setAttribute ("obj", w.srcNode); s->setAttribute ("outlet", w.outlet); }
        auto* d = net->createNewChildElement ("dest"); d->setAttribute ("obj", w.dstNode); d->setAttribute ("inlet", w.inlet);
    }
    auto* st = rawSettings ? new XmlElement (*rawSettings) : new XmlElement ("settings"); x->addChildElement (st);
    auto set = [st] (const char* k, const String& v) { auto* c = childOf (*st, k); c->deleteAllChildElements(); c->addTextElement (v); };
    set ("subpatchmode", mode); set ("MidiChannel", String (midiChannel));
    x->createNewChildElement ("notes")->addTextElement (notes);
    return x;
}

static XmlElement* moduleXml (const ModuleDef& d)
{
    static const char* pt[] = { "bool32", "int32", "frac32", "frac32buffer", "charptr32" };
    auto* e = new XmlElement ("object"); e->setAttribute ("id", d.id.fromLastOccurrenceOf ("/", false, false)); e->setAttribute ("uuid", d.uuid);
    auto text = [e] (const char* n, const String& t) { if (t.isNotEmpty()) e->createNewChildElement (n)->addTextElement (t); };
    text ("sDescription", d.description); text ("author", d.author);
    auto* in = e->createNewChildElement ("inlets");   for (auto& p : d.inlets)  in->createNewChildElement (pt[(int) p.type])->setAttribute ("name", p.name);
    auto* ou = e->createNewChildElement ("outlets");  for (auto& p : d.outlets) ou->createNewChildElement (pt[(int) p.type])->setAttribute ("name", p.name);
    auto* di = e->createNewChildElement ("displays"); for (auto& p : d.displays) { auto* q = di->createNewChildElement (p.type); q->setAttribute ("name", p.name); if (! p.label) q->setAttribute ("noLabel", "true"); }
    auto* pa = e->createNewChildElement ("params");
    for (auto& p : d.params)
    {
        auto* q = pa->createNewChildElement (p.type); q->setAttribute ("name", p.name);
        if (p.defaultValue != 0) q->createNewChildElement ("DefaultValue")->setAttribute ("v", p.defaultValue);
        if (p.type.startsWith ("int32")) { q->createNewChildElement ("MinValue")->setAttribute ("i", p.minValue); q->createNewChildElement ("MaxValue")->setAttribute ("i", p.maxValue); }
    }
    auto* at = e->createNewChildElement ("attribs");
    for (auto& a : d.attribs)
    {
        auto* q = at->createNewChildElement (a.kind); q->setAttribute ("name", a.name);
        if (a.kind == "spinner") q->setAttribute ("DefaultValue", a.defaultValue);
        if (a.kind == "combo") { auto* m = q->createNewChildElement ("MenuEntries"); for (auto& s : a.menu) m->createNewChildElement ("string")->addTextElement (s);
                                 auto* c = q->createNewChildElement ("CEntries");    for (auto& s : a.cvalues) c->createNewChildElement ("string")->addTextElement (s); }
    }
    if (! d.includes.isEmpty()) { auto* i = e->createNewChildElement ("includes"); for (auto& s : d.includes) i->createNewChildElement ("include")->addTextElement (s); }
    text ("code.declaration", d.declaration); text ("code.init", d.init); text ("code.krate", d.krate); text ("code.srate", d.srate); text ("code.dispose", d.dispose); text ("code.midihandler", d.midi);
    return e;
}

String PatchDoc::uniqueName (const String& base) const { for (int i = 1;; ++i) if (auto n = base + "_" + String (i); ! find (n)) return n; }

void PatchDoc::connect (const WireDoc& w)
{
    std::erase_if (wires, [&] (auto& o) { return o.dstNode == w.dstNode && o.inlet == w.inlet; });
    wires.push_back (w);
}
void PatchDoc::removeNode (const String& n)
{
    std::erase_if (nodes, [&] (auto& x) { return x.name == n; });
    std::erase_if (wires, [&] (auto& w) { return w.srcNode == n || w.dstNode == n; });
}
void PatchDoc::renameNode (const String& a, const String& b)
{
    if (auto* n = find (a)) n->name = b;
    for (auto& w : wires) { if (w.srcNode == a) w.srcNode = b; if (w.dstNode == a) w.dstNode = b; }
    for (auto& n : nodes) for (auto& [k, v] : n.attribs) if (! k.startsWith ("__") && v == a) v = b;
}
