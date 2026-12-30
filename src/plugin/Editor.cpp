#include "Editor.h"
using namespace juce;

namespace Col
{
    const Colour bg (0xff15181c), grid (0xff1d2126), node (0xff272c33), head (0xff343b45), text (0xffd7dce2), dim (0xff8b95a1), select (0xffffb454), error (0xffff5c57), knob (0xff5fb3f0);
    static Colour port (PortType t) { switch (t) { case PortType::Bool: return Colour (0xffffd34d); case PortType::Int: return Colour (0xff57c26b); case PortType::Frac: return Colour (0xff4d9df0); case PortType::Buffer: return Colour (0xffff6b5e); default: return Colour (0xffd68cf5); } }
}
static constexpr int rowH = 15, headH = 18, knobW = 46, knobH = 50;

//==============================================================================================
struct ParamControl : Component, SettableTooltipClient
{
    ParamDef def; double value; std::function<void (double)> onChange; std::function<void()> onStart, onMenu; std::function<bool()> onAssign; double startValue = 0; int mapped = -1; String key;
    void follow (double v) { if (v != value && ! isMouseButtonDown()) { value = v; repaint(); } }
    ParamControl (const ParamDef& d, double v) : def (d), value (v) { setTooltip (d.name + "  (" + d.type + ")"); }
    bool isToggle() const { return def.type.startsWith ("bool32"); } bool isBits() const { return def.type.startsWith ("bin"); }
    int bits() const { return def.type.substring (3).getIntValue(); }
    bool isRadio() const { return def.type.contains ("radio"); } int radioCount() const { return jlimit (1, 32, def.maxValue > 0 ? def.maxValue : 8); }
    int prefWidth() const { return isBits() ? bits() * 11 + 4 : isRadio() ? radioCount() * 13 + 4 : knobW; } int prefHeight() const { return isBits() || isRadio() || isToggle() ? 28 : knobH; }
    double lo() const { return def.isFrac() ? (def.isSigned() ? -64.0 : 0.0) : (def.maxValue > def.minValue ? def.minValue : 0); } double hi() const { return def.isFrac() ? 64.0 : (def.maxValue > def.minValue ? def.maxValue : 127); }
    void paint (Graphics& g) override
    {
        g.setColour (mapped >= 0 ? Col::select : Col::dim); g.setFont (10.0f); g.drawText (def.name, getLocalBounds().removeFromTop (11), Justification::centred);
        auto r = getLocalBounds().withTrimmedTop (12).toFloat();
        if (isToggle()) { g.setColour (value != 0 ? Col::select : Col::head); g.fillRoundedRectangle (r.withSizeKeepingCentre (22, 12), 3); return; }
        if (isBits()) { for (int i = 0; i < bits(); ++i) { g.setColour ((((int64) value) >> i) & 1 ? Col::select : i % 4 == 0 ? Col::head.brighter (0.2f) : Col::head); g.fillRect (2 + i * 11, 13, 9, 12); } return; }
        if (isRadio()) { for (int i = 0; i < radioCount(); ++i) { g.setColour (i == (int) value ? Col::select : Col::head); g.fillEllipse (2.0f + (float) i * 13, 13, 11, 11); } return; }
        if (! def.isFrac()) { g.setColour (Col::head); g.fillRoundedRectangle (r.withHeight (18).reduced (3, 0), 3); g.setColour (Col::text); g.setFont (12.0f); g.drawText (String ((int64) value), r.withHeight (18), Justification::centred); return; }
        auto c = r.withHeight (26).withSizeKeepingCentre (24, 24); const float a0 = -2.4f, a1 = 2.4f, a = a0 + (a1 - a0) * (float) ((value - lo()) / (hi() - lo())), z = def.isSigned() ? 0.0f : a0;
        Path bgp, fg; bgp.addCentredArc (c.getCentreX(), c.getCentreY(), 11, 11, 0, a0, a1, true); fg.addCentredArc (c.getCentreX(), c.getCentreY(), 11, 11, 0, jmin (z, a), jmax (z, a), true);
        g.setColour (Col::head.brighter (0.15f)); g.strokePath (bgp, PathStrokeType (3)); g.setColour (Col::knob); g.strokePath (fg, PathStrokeType (3));
        g.setColour (Col::text); g.drawLine (Line<float> (c.getCentre(), c.getCentre().getPointOnCircumference (9, a)), 2); g.setFont (9.5f); g.drawText (String (value, 2), getLocalBounds().removeFromBottom (11), Justification::centred);
    }
    void set (double v) { v = isBits() || isToggle() ? v : jlimit (lo(), hi(), v); if (! def.isFrac()) v = std::floor (v); if (v == value) return; value = v; repaint(); if (onChange) onChange (v); }
    void mouseDown (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; } if (onAssign && onAssign()) return; if (onStart) onStart(); startValue = value;
        if (isToggle()) set (def.type.endsWith ("mom") ? 1 : value != 0 ? 0 : 1); else if (isBits()) { const int i = (e.x - 2) / 11; if (i >= 0 && i < bits()) set ((double) (int32) ((uint32) (int64) value ^ (1u << i))); } else if (isRadio()) set ((e.x - 2) / 13);
    }
    void mouseDrag (const MouseEvent& e) override { if (e.mods.isPopupMenu() || isToggle() || isBits() || isRadio()) return; const double range = hi() - lo(); set (startValue - e.getDistanceFromDragStartY() * range / (e.mods.isShiftDown() ? 2000.0 : 180.0)); }
    void mouseUp (const MouseEvent& e) override { if (isToggle() && def.type.endsWith ("mom") && ! e.mods.isPopupMenu()) set (0); }
    void mouseDoubleClick (const MouseEvent&) override { if (! isToggle() && ! isBits() && ! isRadio()) set (def.defaultValue); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override { if (def.isFrac() && e.mods.isCtrlDown()) set (value + w.deltaY * 4); else Component::mouseWheelMove (e, w); }
};

struct DisplayView : Component
{
    DisplayDef def; int32 data[64] {}; int words;
    explicit DisplayView (const DisplayDef& d) : def (d), words (jlimit (1, 64, d.length)) { setInterceptsMouseClicks (false, false); }
    int labelWidth() const { return def.label && ! def.type.contains ("128") ? GlyphArrangement::getStringWidthInt (Font (FontOptions (10.0f)), def.name) + 6 : 0; } int prefWidth() const { return def.type.contains ("128") ? 132 : 60 + labelWidth(); } int prefHeight() const { return def.type.contains ("128") ? 68 : 14; }
    void update (const int32* d) { if (std::memcmp (data, d, sizeof (int32) * (size_t) words) != 0) { std::memcpy (data, d, sizeof (int32) * (size_t) words); repaint(); } }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1); const auto t = def.type; if (const int lw = labelWidth()) { g.setColour (Col::dim); g.setFont (10.0f); g.drawText (def.name, r.removeFromLeft ((float) lw), Justification::centredLeft); } g.setColour (Colour (0xff0d0f12)); g.fillRect (r);
        if (t.contains ("128"))
        {
            Path p; const bool u = t.startsWith ("uint8"); for (int i = 0; i < 128; ++i) { const float v = u ? 1.0f - ((const uint8*) data)[i] / 128.0f : 0.5f - ((const int8*) data)[i] / 128.0f; const Point<float> q (r.getX() + r.getWidth() * (float) i / 127.0f, jlimit (r.getY(), r.getBottom(), r.getY() + r.getHeight() * v)); i ? p.lineTo (q) : p.startNewSubPath (q); }
            g.setColour (Colour (0xff7ee787)); g.strokePath (p, PathStrokeType (1)); return;
        }
        if (t.startsWith ("bool32")) { g.setColour (data[0] ? Col::select : Col::head); g.fillEllipse (r.withSizeKeepingCentre (10, 10)); return; }
        if (t.startsWith ("frac32")) { const float v = (float) data[0] / (float) (1 << 27); g.setColour (Colour (0xff57c26b)); const float c = t.contains ("vu") || ! t.contains (".s.") ? r.getX() : r.getCentreX(); const float w = jlimit (-1.0f, 1.0f, t.contains ("vu") ? std::abs (v) : v) * (c > r.getX() + 1 ? r.getWidth() / 2 : r.getWidth());
            g.fillRect (Rectangle<float> (jmin (c, c + w), r.getY(), std::abs (w), r.getHeight())); if (! t.contains ("vu")) { g.setColour (Col::text); g.setFont (10.0f); g.drawText (String (data[0] / 2097152.0, 2), r, Justification::centred); } return; }
        if (t.startsWith ("int32.bar")) { const int n = t.endsWith ("32") ? 32 : 16; g.setColour (Col::select); g.fillRect (r.getX() + r.getWidth() * (float) data[0] / (float) n, r.getY(), r.getWidth() / (float) n, r.getHeight()); return; }
        g.setColour (Col::text); g.setFont (11.0f); g.drawText (t.contains ("hex") ? String::toHexString (data[0]) : String (data[0]), r, Justification::centred);
    }
};

//==============================================================================================
class NodeView : public Component, public SettableTooltipClient
{
public:
    NodeView (PatchCanvas&, NodeDoc&, ModuleDef::Ptr, std::vector<PortDef> in, std::vector<PortDef> out, bool isSubPatch);
    void paint (Graphics&) override; void resized() override {} void mouseDown (const MouseEvent&) override; void mouseDrag (const MouseEvent&) override; void mouseUp (const MouseEvent&) override; void mouseDoubleClick (const MouseEvent&) override;
    Point<int> portPos (bool inlet, int i) const { return { getX() + (inlet ? 5 : getWidth() - 5), getY() + headH + i * rowH + rowH / 2 }; }
    int portAt (Point<int> p, bool& inlet) const
    {
        const int i = (p.y - headH) / rowH; if (p.y < headH || i < 0) return -1;
        if (p.x < getWidth() / 2 && i < (int) in.size()) { inlet = true; return i; } if (p.x >= getWidth() / 2 && i < (int) out.size()) { inlet = false; return i; } return -1;
    }
    String name, title, error; std::vector<PortDef> in, out; ModuleDef::Ptr def; bool selected = false; NodeDoc::Kind kind; std::vector<std::unique_ptr<DisplayView>> displays; bool isPatcher;
    PatchCanvas& canvas; OwnedArray<Component> controls; bool wiring = false; Point<int> dragStart;
};

class PatchCanvas : public Component
{
public:
    explicit PatchCanvas (PlugxolotiEditor& e) : ed (e), cables (*this) { setSize (4000, 3000); setWantsKeyboardFocus (true); addAndMakeVisible (cables); cables.setBounds (getLocalBounds()); rebuild(); }

    struct Cables : Component
    {
        PatchCanvas& c; explicit Cables (PatchCanvas& x) : c (x) { setInterceptsMouseClicks (false, false); }
        static void draw (Graphics& g, Point<float> a, Point<float> b, Colour col)
        {
            Path p; p.startNewSubPath (a); const float sag = 14.0f + a.getDistanceFrom (b) * 0.16f; p.cubicTo (a.translated (18, sag), b.translated (-18, sag), b);
            g.setColour (Colours::black.withAlpha (0.45f)); g.strokePath (p, PathStrokeType (3.6f)); g.setColour (col.withAlpha (0.92f)); g.strokePath (p, PathStrokeType (2.0f));
        }
        void paint (Graphics& g) override
        {
            for (auto& w : c.ed.view()->wires)
            {
                auto *a = c.nodeView (w.srcNode), *b = c.nodeView (w.dstNode); if (! a || ! b) continue; int o = -1, i = -1;
                for (size_t k = 0; k < a->out.size(); ++k) if (a->out[k].name == w.outlet) o = (int) k; for (size_t k = 0; k < b->in.size(); ++k) if (b->in[k].name == w.inlet) i = (int) k;
                if (o >= 0 && i >= 0) draw (g, a->portPos (false, o).toFloat(), b->portPos (true, i).toFloat(), Col::port (a->out[(size_t) o].type));
            }
            if (c.dragging) draw (g, c.dragFromInlet ? c.dragEnd.toFloat() : c.dragOrigin.toFloat(), c.dragFromInlet ? c.dragOrigin.toFloat() : c.dragEnd.toFloat(), c.dragColour);
            if (! c.lasso.isEmpty()) { g.setColour (Col::select.withAlpha (0.12f)); g.fillRect (c.lasso); g.setColour (Col::select); g.drawRect (c.lasso); }
        }
    };

    NodeView* nodeView (const String& n) const { for (auto* v : views) if (v->name == n && v->kind != NodeDoc::Comment) return v; return nullptr; }

    void rebuild()
    {
        StringArray sel; for (auto* v : views) if (v->selected) sel.add (v->name); views.clear(); auto* d = ed.view(); auto& lib = *ed.proc.shared->lib;
        for (auto& n : d->nodes)
        {
            std::vector<PortDef> in, out; auto def = PlugxolotiProcessor::defOf (n, lib); std::shared_ptr<PatchDoc> sub = n.sub;
            if (! sub && ! def) sub = ed.proc.subDocOf (n, *d);
            if (sub) { for (auto& s : sub->nodes) for (auto* pre : { "patch/inlet ", "patch/outlet " }) if (s.type.startsWith (pre)) { const auto k = s.type.fromFirstOccurrenceOf (pre, false, false); PortDef p { s.name, k == "a" ? PortType::Buffer : k == "b" ? PortType::Bool : k == "i" ? PortType::Int : k == "string" ? PortType::String : PortType::Frac }; (String (pre).contains ("inlet") ? in : out).push_back (p); }
                def = subInterface (*sub, n); }
            else if (def) { in = def->inlets; out = def->outlets; promote (n, def, in, out); }
            auto* v = views.add (new NodeView (*this, n, def, in, out, sub != nullptr)); v->selected = sel.contains (v->name); addAndMakeVisible (v);
        }
        int r = 2400, b = 1600; for (auto* v : views) { r = jmax (r, v->getRight() + 600); b = jmax (b, v->getBottom() + 500); } setSize (r, b); cables.setBounds (getLocalBounds());
        cables.toFront (false); applyErrors(); repaint();
    }
    // Our modules are wider than Axoloti's, so imported patches overlap. Modules only move right, past everything that was left of them
    // on the same height, so the execution order (top to bottom, then left to right) stays the same.
    void untangle()
    {
        auto* d = ed.view(); if (! d || views.size() != (int) d->nodes.size()) return; std::vector<int> order; for (int i = 0; i < views.size(); ++i) if (views[i]->kind != NodeDoc::Comment) order.push_back (i);
        std::stable_sort (order.begin(), order.end(), [&] (int a, int b) { return d->nodes[(size_t) a].x < d->nodes[(size_t) b].x; }); std::vector<Rectangle<int>> placed;
        for (int i : order)
        {
            auto box = views[i]->getBounds(); for (bool again = true; again;) { again = false; for (auto& p : placed) if (box.getY() < p.getBottom() + 4 && p.getY() < box.getBottom() + 4 && box.getX() < p.getRight() + 16) { box.setX (p.getRight() + 16); again = true; } }
            placed.push_back (box); views[i]->setTopLeftPosition (box.getPosition()); d->nodes[(size_t) i].x = box.getX();
        }
        rebuild();
    }
    // Shows the same overload the engine picks (e.g. mixers with audio-rate ports)
    void promote (const NodeDoc& n, ModuleDef::Ptr& def, std::vector<PortDef>& in, std::vector<PortDef>& out)
    {
        auto vars = ed.proc.shared->lib->variants (def->id); if (vars.size() < 2) return; bool audio = false;
        for (auto& w : ed.view()->wires) if (w.dstNode == n.name) if (auto* s = nodeView (w.srcNode)) for (auto& o : s->out) if (o.name == w.outlet && o.type == PortType::Buffer) if (int i = def->findInlet (w.inlet); i >= 0 && def->inlets[(size_t) i].type != PortType::Buffer) audio = true;
        if (! audio) return; for (auto& v : vars) if (v->inlets.size() == def->inlets.size() && std::any_of (v->inlets.begin(), v->inlets.end(), [] (auto& p) { return p.type == PortType::Buffer; })) { def = v; in = v->inlets; out = v->outlets; return; }
    }
    ModuleDef::Ptr subInterface (const PatchDoc& sub, const NodeDoc&)
    {
        auto d = std::make_shared<ModuleDef>(); d->id = "patch/patcher"; d->description = sub.notes;
        for (auto& s : sub.nodes) if (! s.onParent.empty()) if (auto sd = PlugxolotiProcessor::defOf (s, *ed.proc.shared->lib)) for (auto& p : sd->params) if (s.onParent.count (p.name)) { auto q = p; q.name = sd->params.size() == 1 ? s.name : s.name + ":" + p.name; if (s.params.count (p.name)) q.defaultValue = s.params.at (p.name); d->params.push_back (q); }
        if (sub.mode.startsWith ("poly")) { AttribDef a { "poly", "combo" }; for (int i = 1; i <= 16; ++i) { a.menu.add (String (i)); a.cvalues.add (String (i)); } a.defaultValue = "1"; d->attribs.push_back (a); }
        return d;
    }
    void applyErrors()
    {
        const auto pre = ed.prefix(); for (auto* v : views) { v->error.clear(); for (auto& [p, e] : ed.proc.lastReport.errors) if (p == pre + v->name || (v->isPatcher && p.startsWith (pre + v->name + "/"))) v->error = p == pre + v->name ? e : p + ": " + e; v->setTooltip (v->error.isNotEmpty() ? v->error : v->def ? v->def->description : String()); v->repaint(); }
    }
    void edit (std::function<void (PatchDoc&)> f, bool layout = true) { ed.beginEdit(); f (*ed.view()); ed.proc.changed(); if (layout) MessageManager::callAsync ([s = SafePointer<PatchCanvas> (this)] { if (s) s->rebuild(); }); }

    void beginWire (NodeView& v, bool inlet, int i)
    {
        dragNode = v.name; dragFromInlet = inlet; dragPort = inlet ? v.in[(size_t) i].name : v.out[(size_t) i].name; dragOrigin = v.portPos (inlet, i); dragColour = Col::port (inlet ? v.in[(size_t) i].type : v.out[(size_t) i].type); dragEnd = dragOrigin; dragging = true; removed = {};
        if (inlet) for (auto& w : ed.view()->wires) if (w.dstNode == v.name && w.inlet == dragPort) if (auto* s = nodeView (w.srcNode)) for (size_t k = 0; k < s->out.size(); ++k) if (s->out[k].name == w.outlet)
        {   // picking up the plugged end of an existing cable
            removed = w; dragNode = w.srcNode; dragPort = w.outlet; dragFromInlet = false; dragOrigin = s->portPos (false, (int) k); dragColour = Col::port (s->out[k].type); const auto cut = w; edit ([cut] (PatchDoc& d) { std::erase (d.wires, cut); }, false); return;
        }
    }
    void endWire (Point<int> p)
    {
        dragging = false; cables.repaint();
        for (auto* v : views) if (v->getBounds().expanded (6).contains (p))
        {
            bool inlet = false; const int i = v->portAt (p - v->getPosition(), inlet); if (i < 0 || inlet == dragFromInlet) continue;
            WireDoc w = dragFromInlet ? WireDoc { v->name, v->out[(size_t) i].name, dragNode, dragPort } : WireDoc { dragNode, dragPort, v->name, v->in[(size_t) i].name };
            edit ([w] (PatchDoc& d) { d.connect (w); }); return;
        }
        if (removed.srcNode.isNotEmpty()) rebuild();
    }
    void refreshMappings() { for (auto* v : views) for (auto* k : v->controls) if (auto* pc = dynamic_cast<ParamControl*> (k)) { pc->mapped = ed.proc.controlFor (ed.prefix() + v->name, pc->key); pc->repaint(); } }
    void clearSelection() { for (auto* v : views) { v->selected = false; v->repaint(); } }
    void deleteSelected() { StringArray s; for (auto* v : views) if (v->selected) s.add (v->name); if (! s.isEmpty()) edit ([s] (PatchDoc& d) { for (auto& n : s) d.removeNode (n); }); }
    void duplicateSelected()
    {
        StringArray s; for (auto* v : views) if (v->selected && v->kind != NodeDoc::Comment) s.add (v->name); if (s.isEmpty()) return;
        edit ([s] (PatchDoc& d) { std::map<String, String> m; for (auto& n : s) { auto c = *d.find (n); if (c.sub) c.sub = c.sub->clone(); c.name = d.uniqueName (n.upToLastOccurrenceOf ("_", false, false).isNotEmpty() ? n.upToLastOccurrenceOf ("_", false, false) : n); c.x += 28; c.y += 28; m[n] = c.name; d.nodes.push_back (c); }
            const auto ws = d.wires; for (auto w : ws) if (m.count (w.srcNode) && m.count (w.dstNode)) { w.srcNode = m[w.srcNode]; w.dstNode = m[w.dstNode]; d.connect (w); } });
    }
    void paint (Graphics& g) override { g.fillAll (Col::bg); g.setColour (Col::grid); const auto c = g.getClipBounds(); for (int x = c.getX() / 28 * 28; x < c.getRight(); x += 28) g.drawVerticalLine (x, (float) c.getY(), (float) c.getBottom()); for (int y = c.getY() / 28 * 28; y < c.getBottom(); y += 28) g.drawHorizontalLine (y, (float) c.getX(), (float) c.getRight()); }
    void mouseDown (const MouseEvent& e) override { grabKeyboardFocus(); ed.closeBrowser(); if (e.mods.isPopupMenu()) { ed.openBrowser (e.getPosition()); return; } clearSelection(); lassoStart = e.getPosition(); }
    void mouseDrag (const MouseEvent& e) override { if (e.mods.isPopupMenu()) return; lasso = Rectangle<int> (lassoStart, e.getPosition()); for (auto* v : views) { v->selected = lasso.intersects (v->getBounds()); v->repaint(); } cables.repaint(); }
    void mouseUp (const MouseEvent&) override { lasso = {}; cables.repaint(); }
    void mouseDoubleClick (const MouseEvent& e) override { ed.openBrowser (e.getPosition()); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override { if (e.mods.isCommandDown()) { zoom = jlimit (0.4f, 2.0f, zoom * (1.0f + w.deltaY * 0.4f)); setTransform (AffineTransform::scale (zoom)); } else Component::mouseWheelMove (e, w); }
    void tick() { int32 buf[64]; const auto pre = ed.prefix(); for (auto* v : views) for (size_t i = 0; i < v->displays.size(); ++i) if (v->displays[i]) { zeromem (buf, sizeof buf); if (ed.proc.engine.readDisplay (pre + v->name, (int) i, buf, v->displays[i]->words)) v->displays[i]->update (buf); }
        auto* d = ed.view(); for (auto* v : views) for (auto* k : v->controls) if (auto* pc = dynamic_cast<ParamControl*> (k)) if (auto* n = d->find (v->name)) if (auto it = n->params.find (pc->key); it != n->params.end()) pc->follow (it->second); }

    PlugxolotiEditor& ed; OwnedArray<NodeView> views; Cables cables; bool dragging = false, dragFromInlet = false; String dragNode, dragPort; Point<int> dragOrigin, dragEnd, lassoStart; Colour dragColour; WireDoc removed; Rectangle<int> lasso; float zoom = 1.0f;
};

//==============================================================================================
NodeView::NodeView (PatchCanvas& c, NodeDoc& n, ModuleDef::Ptr d, std::vector<PortDef> i, std::vector<PortDef> o, bool sub) : name (n.name), title (n.type), in (std::move (i)), out (std::move (o)), def (d), kind (n.kind), isPatcher (sub), canvas (c)
{
    Font f (FontOptions (11.0f)); auto width = [&f] (const String& s) { return GlyphArrangement::getStringWidthInt (f, s); };
    if (kind == NodeDoc::Comment) { setBounds (n.x, n.y, width (name) + 14, 18); return; }
    int w = jmax (70, width (title) + 14, width (name) + 14), y = headH; const int rows = (int) jmax (in.size(), out.size());
    for (int r = 0; r < rows; ++r) w = jmax (w, 34 + (r < (int) in.size() ? width (in[(size_t) r].name) : 0) + (r < (int) out.size() ? width (out[(size_t) r].name) : 0)); y += rows * rowH + 2;
    const auto path = c.ed.prefix() + name; auto& proc = c.ed.proc;
    if (def)
    {
        int x = 4, lineH = 0, right = 0;
        for (auto& p : def->params)
        {
            auto* pc = new ParamControl (p, n.params.count (p.name) ? n.params.at (p.name) : p.defaultValue); controls.add (pc); addAndMakeVisible (pc); const int pw = pc->prefWidth(); if (x > 4 && x + pw > jmax (w, 200)) { x = 4; y += lineH; lineH = 0; }
            pc->setBounds (x, y, pw, pc->prefHeight()); x += pw; right = jmax (right, x); lineH = jmax (lineH, pc->prefHeight()); pc->key = p.name; pc->mapped = proc.controlFor (path, p.name); pc->onAssign = [&proc, path, pn = p.name] { if (proc.assigning < 0) return false; const int m = proc.assigning; proc.assigning = -1; proc.addTarget (m, path, pn); return true; };
            pc->onStart = [&c] { c.ed.beginEdit(); };
            pc->onChange = [&c, nm = name, path, p] (double v) { if (const int m = c.ed.proc.controlFor (path, p.name); m >= 0) { for (auto& t : c.ed.proc.controls[m].targets) if (t.path == path && t.param == p.name) c.ed.proc.setControl (m, (float) ((v - t.lo) / (t.hi - t.lo))); return; } if (auto* q = c.ed.view()->find (nm)) { q->params[p.name] = v; if (! q->raw) q->attribs["__ptype_" + p.name] = p.type; if (q->sub || ! q->embedded && ! c.ed.proc.shared->lib->find (q->type, q->uuid, q->sha)) c.ed.proc.changed(); else c.ed.proc.setParam (path, p.name, v); } };
            pc->onMenu = [&c, nm = name, path, pn = p.name, tp = p.type]
            {
                PopupMenu m, mm; auto& pr = c.ed.proc; const int cur = pr.controlFor (path, pn);
                if (cur < 0) { m.addItem (1, "Create control (automation, MIDI)"); m.addItem (2, "MIDI learn"); for (auto& [k, ct] : pr.controls) mm.addItem (100 + k, String (k + 1) + ": " + ct.name); m.addSubMenu ("Add to existing control", mm, ! pr.controls.empty()); }
                else { m.addSectionHeader ("Control " + String (cur + 1) + ": " + pr.controls[cur].name); m.addItem (2, pr.controls[cur].midi.type == MidiBinding::None ? String ("MIDI learn") : "MIDI learn (now " + pr.controls[cur].midi.text() + ")"); m.addItem (3, "Disconnect from control"); }
                if (! c.ed.path.isEmpty()) if (auto* q = c.ed.view()->find (nm)) { m.addSeparator(); m.addItem (4, "Show on parent patch", true, q->onParent.count (pn) > 0); }
                m.showMenuAsync ({}, [sp = Component::SafePointer<PatchCanvas> (&c), nm, path, pn, tp, cur] (int res) { if (! sp || res == 0) return; auto& pr = sp->ed.proc; sp->ed.makeLocal();
                    if (res == 4) { sp->edit ([nm, pn] (PatchDoc& dd) { if (auto* q = dd.find (nm)) { if (! q->onParent.erase (pn)) { q->onParent.insert (pn); q->params.emplace (pn, 0.0); } } }); return; }
                    if (res == 3) { pr.removeTarget (path, pn); return; }
                    int k = res >= 100 ? res - 100 : cur; if (k < 0) k = pr.createControl (tp.endsWith ("mom") ? Control::Button : tp.startsWith ("bool") ? Control::Toggle : Control::Knob, nm + " " + pn);
                    if (k < 0) return; if (cur < 0) pr.addTarget (k, path, pn); if (res == 2) pr.learning = k; sp->ed.showControls (true); pr.controlsBroadcast.sendChangeMessage(); });
            };
        }
        w = jmax (w, right + 4); y += lineH;
        for (auto& a : def->attribs)
        {
            const auto cur = n.attribs.count (a.name) ? n.attribs.at (a.name) : a.defaultValue; auto set = [&c, nm = name, a] (const String& v) { if (auto* q = c.ed.view()->find (nm); q && (! q->attribs.count (a.name) || q->attribs[a.name] != v)) c.edit ([&c, nm, a, v] (PatchDoc& dd) { if (auto* z = dd.find (nm)) c.ed.proc.setAttrib (*z, a, v); }, false); };
            auto* lb = new Label ({}, a.name); lb->setFont (FontOptions (10.0f)); lb->setColour (Label::textColourId, Col::dim); lb->setInterceptsMouseClicks (false, false); controls.add (lb); addAndMakeVisible (lb); const int lw = width (a.name) + 8; w = jmax (w, lw + 76); lb->setBounds (0, y, lw, 18);
            if (a.kind == "combo" || a.kind == "objref")
            {
                auto* cb = new ComboBox(); auto items = a.menu; if (a.kind == "objref") for (auto& q : c.ed.view()->nodes) if (q.name != name && q.kind == NodeDoc::Module) if (auto qd = proc.shared->lib->find (q.type, q.uuid, q.sha); qd && qd->declaration.isNotEmpty() && (qd->declaration.contains ("array") || qd->attribs.size() > 0)) items.add (q.name); if (a.kind == "objref" && cur.isNotEmpty()) items.addIfNotAlreadyThere (cur);
                int id = 1; for (auto& s : items) cb->addItem (s.isEmpty() ? " " : s, id++); cb->setText (cur, dontSendNotification); cb->onChange = [cb, set] { set (cb->getText()); }; controls.add (cb); addAndMakeVisible (cb); cb->setBounds (lw, y, 72, 17); cb->setName ("attr");
            }
            else
            {
                auto* te = new TextEditor(); te->setMultiLine (a.kind == "text"); te->setReturnKeyStartsNewLine (a.kind == "text"); te->setFont (FontOptions (11.0f)); te->setText (cur, false); te->onFocusLost = [te, set] { set (te->getText()); }; if (a.kind != "text") te->onReturnKey = te->onFocusLost; controls.add (te); addAndMakeVisible (te); te->setBounds (lw, y, 72, a.kind == "text" ? 36 : 17); te->setName ("attr"); if (a.kind == "text") y += 18;
            }
            y += 19;
        }
        for (auto& p : def->displays) { if (p.length == 0) { displays.push_back (nullptr); continue; } auto v = std::make_unique<DisplayView> (p); w = jmax (w, v->prefWidth() + 8); v->setBounds (4, y, v->prefWidth(), v->prefHeight()); y += v->prefHeight() + 2; addAndMakeVisible (*v); displays.push_back (std::move (v)); }
        for (auto* k : controls) if (k->getName() == "attr") k->setSize (w - k->getX() - 4, k->getHeight()); for (auto& v : displays) if (v) v->setSize (w - 8, v->getHeight());
    }
    setBounds (n.x, n.y, w, y + 4);
}

void NodeView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f); if (kind == NodeDoc::Comment) { g.setColour (selected ? Col::select : Col::dim); g.setFont (12.0f); g.drawText (name, getLocalBounds(), Justification::centredLeft); return; }
    g.setColour (Col::node); g.fillRoundedRectangle (r, 4); g.setColour (error.isNotEmpty() ? Col::error.withAlpha (0.75f) : isPatcher ? Colour (0xff3f5a56) : Col::head); g.fillRoundedRectangle (r.withHeight (headH - 2), 4);
    g.setColour (Col::text); g.setFont (11.0f); g.drawText (title, 6, 0, getWidth() - 10, headH - 2, Justification::centredLeft);
    for (size_t i = 0; i < in.size(); ++i)  { const int y = headH + (int) i * rowH; g.setColour (Col::port (in[i].type));  g.fillEllipse (2, (float) y + 4, 7, 7); g.setColour (Col::text); g.drawText (in[i].name, 12, y, getWidth() - 14, rowH, Justification::centredLeft); }
    for (size_t i = 0; i < out.size(); ++i) { const int y = headH + (int) i * rowH; g.setColour (Col::port (out[i].type)); g.fillEllipse ((float) getWidth() - 9, (float) y + 4, 7, 7); g.setColour (Col::text); g.drawText (out[i].name, 0, y, getWidth() - 12, rowH, Justification::centredRight); }
    g.setColour (selected ? Col::select : Col::head.brighter (0.2f)); g.drawRoundedRectangle (r, 4, selected ? 1.6f : 1.0f);
}
void NodeView::mouseDown (const MouseEvent& e)
{
    canvas.grabKeyboardFocus(); canvas.ed.closeBrowser();
    if (e.mods.isPopupMenu())
    {
        PopupMenu m; if (def && ! isPatcher && kind != NodeDoc::Comment) m.addItem (1, "Edit module code..."); if (isPatcher) m.addItem (2, "Open sub-patch"); if (def && kind != NodeDoc::Comment) m.addItem (6, isPatcher ? "Show code of the modules inside..." : "Show and check full code..."); m.addItem (3, "Rename..."); m.addItem (4, "Duplicate"); m.addItem (5, "Delete"); if (! selected) { canvas.clearSelection(); selected = true; repaint(); }
        m.showMenuAsync ({}, [sp = Component::SafePointer<NodeView> (this)] (int r)
        {
            if (! sp) return; auto& c = sp->canvas; const auto nm = sp->name;
            if (r == 1) c.ed.editModule (nm); else if (r == 2) c.ed.enter (nm); else if (r == 6) c.ed.showCode (nm); else if (r == 4) c.duplicateSelected(); else if (r == 5) c.deleteSelected();
            else if (r == 3) { auto* aw = new AlertWindow ("Rename", {}, MessageBoxIconType::NoIcon); aw->addTextEditor ("n", nm); aw->addButton ("OK", 1, KeyPress (KeyPress::returnKey)); aw->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
                aw->enterModalState (true, ModalCallbackFunction::create ([aw, nm, cs = Component::SafePointer<PatchCanvas> (&c)] (int k) { const auto to = aw->getTextEditorContents ("n").trim().replaceCharacter ('/', '_'); if (k && cs && to.isNotEmpty() && ! cs->ed.view()->find (to)) { cs->edit ([nm, to] (PatchDoc& d) { d.renameNode (nm, to); }); cs->ed.proc.renamePath (cs->ed.prefix() + nm, cs->ed.prefix() + to); } }), true); }
        });
        return;
    }
    bool inlet = false; if (const int i = portAt (e.getPosition(), inlet); i >= 0 && (inlet ? e.x < 40 : e.x > getWidth() - 40)) { wiring = true; canvas.beginWire (*this, inlet, i); return; }
    if (! selected) { if (! e.mods.isShiftDown()) canvas.clearSelection(); selected = true; repaint(); } for (auto* v : canvas.views) v->dragStart = v->getPosition();
}
void NodeView::mouseDrag (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return; if (wiring) { canvas.dragEnd = e.getEventRelativeTo (&canvas).getPosition(); canvas.cables.repaint(); return; }
    const auto off = e.getEventRelativeTo (&canvas).getPosition() - e.getEventRelativeTo (&canvas).getMouseDownPosition(); for (auto* v : canvas.views) if (v->selected) v->setTopLeftPosition (jmax (0, v->dragStart.x + off.x), jmax (0, v->dragStart.y + off.y)); canvas.cables.repaint();
}
void NodeView::mouseUp (const MouseEvent& e)
{
    if (wiring) { wiring = false; canvas.endWire (e.getEventRelativeTo (&canvas).getPosition()); return; } if (e.mods.isPopupMenu() || ! e.mouseWasDraggedSinceMouseDown()) return;
    std::vector<std::pair<int, Point<int>>> moves; for (int i = 0; i < canvas.views.size(); ++i) if (canvas.views[i]->selected) moves.push_back ({ i, canvas.views[i]->getPosition() });
    canvas.edit ([moves] (PatchDoc& d) { for (auto& [i, p] : moves) if (i < (int) d.nodes.size()) { d.nodes[(size_t) i].x = p.x; d.nodes[(size_t) i].y = p.y; } }, false);     // position sets execution order, as in Axoloti
}
void NodeView::mouseDoubleClick (const MouseEvent& e) { if (e.y > headH) return; if (isPatcher) canvas.ed.enter (name); else if (def && kind != NodeDoc::Comment) canvas.ed.editModule (name); }

//==============================================================================================
class ModuleBrowser : public Component, private ListBoxModel, private TextEditor::Listener, private KeyListener
{
public:
    ModuleBrowser (PlugxolotiEditor& e, Point<int> p) : ed (e), pos (p)
    {
        addAndMakeVisible (search); search.setTextToShowWhenEmpty ("Search modules, e.g. osc saw", Col::dim); search.addListener (this); search.addKeyListener (this); addAndMakeVisible (list); list.setModel (this); list.setRowHeight (20); list.setColour (ListBox::backgroundColourId, Col::bg);
        addAndMakeVisible (info); info.setMultiLine (true); info.setReadOnly (true); info.setFont (FontOptions (12.0f)); setSize (430, 420); filter();
    }
    void focus() { search.grabKeyboardFocus(); }
private:
    void filter()
    {
        items.clear(); auto words = StringArray::fromTokens (search.getText().toLowerCase(), " ", ""); words.removeEmptyStrings(); String last; std::vector<std::pair<int, String>> v;
        auto add = [&] (const String& id) { const auto l = id.toLowerCase(); for (auto& w : words) if (! l.contains (w)) return; const auto leaf = l.fromLastOccurrenceOf ("/", false, false); int s = 100 + l.length(); if (words.size() && leaf == words[words.size() - 1]) s -= 80; else if (words.size() && leaf.startsWith (words[words.size() - 1])) s -= 40; if (StringArray::fromTokens (l, "/", "").size() > 2) s += 30; v.push_back ({ s, id }); };
        for (auto& [id, d] : ed.proc.shared->lib->all()) { if (id == last) continue; last = id; if (! ed.proc.shared->lib->hidden (id)) add (id); } for (auto& [id, f] : ed.proc.shared->lib->allSubPatches()) add (id); add ("patch/patcher"); add ("patch/new module"); if (words.isEmpty()) std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.second < b.second; }); else std::sort (v.begin(), v.end());
        for (auto& i : v) items.add (i.second); list.updateContent(); list.selectRow (0); list.repaint();
    }
    void insert()
    {
        const int r = list.getSelectedRow(); if (r < 0 || r >= items.size()) return; const auto id = items[r]; const auto p = pos;
        ed.beginEdit(); auto* d = ed.view(); NodeDoc n; n.type = id; n.x = p.x; n.y = p.y; n.name = d->uniqueName (id.fromLastOccurrenceOf ("/", false, false).retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789").isEmpty() ? "obj" : id.fromLastOccurrenceOf ("/", false, false).replaceCharacter (' ', '_')); bool code = false;
        if (id == "patch/patcher") { n.kind = NodeDoc::Patcher; n.sub = std::make_shared<PatchDoc>(); n.sub->mode = "polyphonic"; n.attribs["poly"] = "8"; n.attribs["__akind_poly"] = "combo"; n.name = d->uniqueName ("patcher"); }
        else if (id == "patch/new module") { auto m = std::make_shared<ModuleDef>(); m->id = "embedded/my module"; m->uuid = Uuid().toDashedString(); m->description = "New module"; m->inlets = { { "in", PortType::Buffer } }; m->outlets = { { "out", PortType::Buffer } }; m->params = { { "gain", "frac32.u.map.gain", 32.0 } }; m->srate = "outlet_out = ___SMMUL(inlet_in, param_gain) << 1;\n"; n.kind = NodeDoc::Embedded; n.type = "patch/object"; n.embedded = m; n.name = d->uniqueName ("module"); code = true; ed.proc.approveOwn (n); }
        else if (auto def = ed.proc.shared->lib->find (id)) { n.uuid = def->uuid; for (auto& a : def->attribs) n.attribs["__akind_" + a.name] = a.kind; if (CodeReview::isShipped (*def)) ed.proc.approveOwn (n); /* the user puts it there: no question about the network */ }
        const auto nm = n.name; d->nodes.push_back (std::move (n)); ed.proc.changed(); auto& e = ed; MessageManager::callAsync ([s = Component::SafePointer<PlugxolotiEditor> (&e), nm, code] { if (s) { s->closeBrowser(); s->proc.documentChanged.sendSynchronousChangeMessage(); if (code) s->editModule (nm); } });
    }
    int getNumRows() override { return items.size(); } void listBoxItemDoubleClicked (int, const MouseEvent&) override { insert(); } void returnKeyPressed (int) override { insert(); }
    void paintListBoxItem (int r, Graphics& g, int w, int h, bool sel) override { if (sel) g.fillAll (Col::head); g.setColour (sel ? Col::select : Col::text); g.setFont (13.0f); g.drawText (items[r], 8, 0, w - 8, h, Justification::centredLeft); }
    void selectedRowsChanged (int r) override { if (r >= 0 && r < items.size()) if (auto d = ed.proc.shared->lib->find (items[r])) { info.setText (d->description + (d->author.isNotEmpty() ? "\n(" + d->author + ")" : String())); return; } info.setText (r >= 0 && items[r] == "patch/new module" ? "Write your own module in C. It compiles in milliseconds, while the patch keeps playing." : r >= 0 && items[r] == "patch/patcher" ? "Empty polyphonic sub-patch (8 voices). Double-click its title to open it." : "Sub-patch"); }
    void textEditorTextChanged (TextEditor&) override { filter(); } void textEditorReturnKeyPressed (TextEditor&) override { insert(); } void textEditorEscapeKeyPressed (TextEditor&) override { auto& e = ed; MessageManager::callAsync ([s = Component::SafePointer<PlugxolotiEditor> (&e)] { if (s) s->closeBrowser(); }); }
    bool keyPressed (const KeyPress& k, Component*) override { if (k == KeyPress::downKey) { list.selectRow (jmin (items.size() - 1, list.getSelectedRow() + 1)); return true; } if (k == KeyPress::upKey) { list.selectRow (jmax (0, list.getSelectedRow() - 1)); return true; } return false; }
    void paint (Graphics& g) override { g.fillAll (Col::node); g.setColour (Col::select); g.drawRect (getLocalBounds()); } void resized() override { auto r = getLocalBounds().reduced (6); search.setBounds (r.removeFromTop (26)); info.setBounds (r.removeFromBottom (70)); list.setBounds (r.reduced (0, 4)); }
    PlugxolotiEditor& ed; Point<int> pos; TextEditor search, info; ListBox list; StringArray items;
};

//==============================================================================================
// Edits one module. Applying recompiles only this module; everything else keeps running.
class CodePanel : public Component
{
public:
    CodePanel (PlugxolotiEditor& e, String node, const ModuleDef& d) : ed (e), name (std::move (node)), def (d)
    {
        const String texts[] { interfaceText (d), d.declaration, d.init, d.krate, d.srate, d.midi }; const char* names[] { "Interface", "State", "Init", "Block (k-rate)", "Sample (s-rate)", "MIDI" };
        for (int i = 0; i < 6; ++i) { docs.add (new CodeDocument())->replaceAllContent (texts[i]); auto* c = new CodeEditorComponent (*docs[i], i == 0 ? nullptr : &tok); c->setFont (FontOptions (Font::getDefaultMonospacedFontName(), 13.0f, Font::plain)); c->setColour (CodeEditorComponent::backgroundColourId, Colour (0xff101317)); c->setColour (CodeEditorComponent::defaultTextColourId, Col::text); c->setColour (CodeEditorComponent::lineNumberBackgroundId, Col::bg); if (i > 0) c->setColourScheme (scheme()); tabs.addTab (names[i], Col::node, c, true); }
        tabs.setCurrentTabIndex (d.srate.trim().isNotEmpty() && d.krate.trim().isEmpty() ? 4 : 3); addAndMakeVisible (tabs); for (auto* b : { &apply, &save, &close }) addAndMakeVisible (b); addAndMakeVisible (msg); msg.setMultiLine (true); msg.setReadOnly (true); msg.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 12.0f, Font::plain));
        apply.onClick = [this] { doApply(); }; close.onClick = [this] { auto& x = ed; MessageManager::callAsync ([s = Component::SafePointer<PlugxolotiEditor> (&x)] { if (s) s->closeCode(); }); }; save.onClick = [this] { saveToLibrary(); }; addAndMakeVisible (full); full.onClick = [this] { ed.showCode (name); };
        msg.setText ("Editing a private copy of this module inside the patch. Ctrl+Enter applies.");
    }
    void showResult() { if (! waiting) return; waiting = false; auto& r = ed.proc.lastReport; auto it = r.errors.find (ed.prefix() + name); msg.setColour (TextEditor::textColourId, it == r.errors.end() ? Colour (0xff7ee787) : Col::error); msg.setText (it == r.errors.end() ? "Compiled. " + String (r.compiled) + " module(s) in " + String (r.ms, 1) + " ms, " + String (r.reused) + " untouched." : it->second); }
    bool keyPressed (const KeyPress& k) override { if (k == KeyPress (KeyPress::returnKey, ModifierKeys::commandModifier, 0)) { doApply(); return true; } return false; }
    const String name;
private:
    static CodeEditorComponent::ColourScheme scheme() { CodeEditorComponent::ColourScheme s; s.set ("Error", Col::error); s.set ("Comment", Colour (0xff6c7986)); s.set ("Keyword", Colour (0xffff7ab2)); s.set ("Operator", Col::text); s.set ("Identifier", Col::text); s.set ("Integer", Colour (0xffd9c97c)); s.set ("Float", Colour (0xffd9c97c)); s.set ("String", Colour (0xffff8170)); s.set ("Bracket", Col::text); s.set ("Punctuation", Col::text); s.set ("Preprocessor Text", Colour (0xffffa14f)); return s; }
    static String quote (const String& s) { return s.containsAnyOf (" \t") || s.isEmpty() ? s.quoted() : s; }
    static String interfaceText (const ModuleDef& d)
    {
        static const char* t[] { "bool", "int", "frac", "audio", "string" }; String s = "# in/out <bool|int|frac|audio|string> <name>\n# param <type> <name> [default] [min max]   e.g. param frac32.s.map.pitch cutoff 20\n# display <type> <name>\n";
        for (auto& p : d.inlets) s << "in " << t[(int) p.type] << " " << quote (p.name) << "\n"; for (auto& p : d.outlets) s << "out " << t[(int) p.type] << " " << quote (p.name) << "\n";
        for (auto& p : d.params) { s << "param " << p.type << " " << quote (p.name) << " " << p.defaultValue; if (! p.isFrac()) s << " " << p.minValue << " " << p.maxValue; s << "\n"; } for (auto& p : d.displays) s << "display " << p.type << " " << quote (p.name) << "\n"; return s;
    }
    String parseInterface (ModuleDef& d)
    {
        d.inlets.clear(); d.outlets.clear(); d.params.clear(); d.displays.clear(); int ln = 0;
        for (auto& l : StringArray::fromLines (docs[0]->getAllContent()))
        {
            ++ln; if (l.trim().isEmpty() || l.trimStart().startsWithChar ('#')) continue; StringArray t; t.addTokens (l.trim(), " \t", "\""); t.removeEmptyStrings(); for (auto& x : t) x = x.unquoted(); if (t.size() < 3) return "Interface line " + String (ln) + ": expected <kind> <type> <name>";
            if (t[0] == "in" || t[0] == "out") { const StringArray ty { "bool", "int", "frac", "audio", "string" }; const int i = ty.indexOf (t[1]); if (i < 0) return "Interface line " + String (ln) + ": unknown port type '" + t[1] + "'"; (t[0] == "in" ? d.inlets : d.outlets).push_back ({ t[2], (PortType) i }); }
            else if (t[0] == "param") d.params.push_back ({ t[2], t[1], t[3].getDoubleValue(), t[4].getIntValue(), t[5].getIntValue() }); else if (t[0] == "display") d.displays.push_back ({ t[2], t[1], t[1] == "int8array128.xy" ? 64 : t[1].contains ("128") ? 32 : 1 }); else return "Interface line " + String (ln) + ": unknown keyword '" + t[0] + "'";
        }
        return {};
    }
    void doApply()
    {
        auto d = std::make_shared<ModuleDef> (def); if (auto e = parseInterface (*d); e.isNotEmpty()) { msg.setColour (TextEditor::textColourId, Col::error); msg.setText (e); return; }
        d->declaration = docs[1]->getAllContent(); d->init = docs[2]->getAllContent(); d->krate = docs[3]->getAllContent(); d->srate = docs[4]->getAllContent(); d->midi = docs[5]->getAllContent(); if (! d->id.startsWith ("embedded/")) d->id = "embedded/" + d->id.fromLastOccurrenceOf ("/", false, false);
        ed.beginEdit(); if (auto* n = ed.view()->find (name)) { const bool own = ed.proc.allowed (*n); d->verified = false; CodeGen::makePortable (*d); n->embedded = d; if (own) ed.proc.approveOwn (*n); if (n->kind != NodeDoc::Embedded) { n->kind = NodeDoc::Embedded; n->type = "patch/object"; n->uuid = d->uuid; n->sha.clear(); if (n->raw) { auto r = std::make_shared<XmlElement> (*n->raw); r->setTagName ("patchobj"); r->removeAttribute ("sha"); n->raw = r; } } }
        def = *d; waiting = true; msg.setColour (TextEditor::textColourId, Col::dim); msg.setText (ed.proc.isStopped() ? "Saved in the patch. It compiles when you press Start." : "Compiling..."); ed.proc.changed(); ed.proc.documentChanged.sendChangeMessage();
    }
    static NodeDoc n0 (CodePanel& c) { if (auto* n = c.ed.view()->find (c.name)) return *n; NodeDoc q; q.embedded = std::make_shared<ModuleDef> (c.def); return q; }
    void saveToLibrary()
    {
        doApply(); auto* aw = new AlertWindow ("Save module to your library", "Folder/name, for example: my/filter", MessageBoxIconType::NoIcon); aw->addTextEditor ("n", "my/" + def.id.fromLastOccurrenceOf ("/", false, false)); aw->addButton ("Save", 1, KeyPress (KeyPress::returnKey)); aw->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        aw->enterModalState (true, ModalCallbackFunction::create ([aw, s = Component::SafePointer<CodePanel> (this)] (int k)
        {
            const auto id = aw->getTextEditorContents ("n").trim(); if (! k || ! s || id.isEmpty() || id.contains ("..")) return; PatchDoc tmp; NodeDoc n; n.kind = NodeDoc::Embedded; n.name = "x"; auto d = std::make_shared<ModuleDef> (s->def); const bool own = s->ed.proc.allowed (n0 (*s)); d->id = id; d->verified = false; d->root = Folders::modules(); d->uuid = Uuid().toDashedString(); n.embedded = d; tmp.nodes.push_back (n); auto x = tmp.toXml(); auto* o = x->getChildByName ("patchobj")->getChildByName ("object");
            XmlElement root ("objdefs"); auto* c = new XmlElement (*o); c->setTagName ("obj.normal"); root.addChildElement (c); auto f = Folders::modules().getChildFile (id + ".axo"); f.getParentDirectory().createDirectory(); if (f.existsAsFile()) { s->msg.setText ("A module with that name already exists: " + f.getFullPathName()); return; }
            if (root.writeTo (f)) { d->file = f; auto l = std::make_shared<Library> (*s->ed.proc.shared->lib); l->replace (d); s->ed.proc.shared->use (l, false); /* a copy: patches may be building with the old one */ if (own) { NodeDoc q; q.name = id; q.embedded = d; s->ed.proc.approveOwn (q); } s->msg.setText ("Saved " + f.getFullPathName()); } else s->msg.setText ("Could not write " + f.getFullPathName());
        }), true);
    }
    void paint (Graphics& g) override { g.fillAll (Col::node); g.setColour (Col::text); g.setFont (14.0f); g.drawText (name + "   (" + def.id + ")", 8, 0, getWidth() - 16, 24, Justification::centredLeft); }
    void resized() override { auto r = getLocalBounds().reduced (4); r.removeFromTop (22); auto b = r.removeFromBottom (26); close.setBounds (b.removeFromRight (70)); save.setBounds (b.removeFromRight (130).reduced (4, 0)); apply.setBounds (b.removeFromLeft (150)); full.setBounds (b.removeFromLeft (90).withTrimmedLeft (4)); msg.setBounds (r.removeFromBottom (72).reduced (0, 3)); tabs.setBounds (r); }
    PlugxolotiEditor& ed; ModuleDef def; CPlusPlusCodeTokeniser tok; OwnedArray<CodeDocument> docs; TabbedComponent tabs { TabbedButtonBar::TabsAtTop }; TextButton apply { "Apply (Ctrl+Enter)" }, save { "Save to library" }, close { "Close" }, full { "Full code" }; TextEditor msg; bool waiting = false;
    friend class ReviewPanel; friend class PlugxolotiEditor;
};

//==============================================================================================
// Shows the complete code of modules, with the places worth a look. Also the prompt for code that came with a patch.
class ReviewPanel : public Component, private ListBoxModel
{
public:
    ReviewPanel (PlugxolotiEditor& e, std::vector<CodeReview> r, bool ask) : asking (ask), ed (e), items (std::move (r))
    {
        for (auto* c : std::initializer_list<Component*> { &head, &list, &status, &found, &code, &bare, &one, &all, &undo, &close }) addAndMakeVisible (c);
        const bool net = ! items.empty() && std::all_of (items.begin(), items.end(), [] (auto& q) { return q.network; });
        head.setText (ask && net ? "This patch wants to use the network. The modules listed here are switched off, the rest of the patch is playing.\nSound is sent without encryption. Only approve addresses of your own computers or of people you know."
                          : ask ? "This patch brings its own program code. The modules listed here are switched off, the rest of the patch is playing.\nApproved code can do anything on this computer that your " + String (JUCEApplicationBase::isStandaloneApp() ? "user account" : "DAW") + " can do. Only approve code from sources you trust."
                          : String ("The complete code of each module, as it is compiled. Read only.\nTo change a module, right-click it and choose \"Edit module code\"."), dontSendNotification);
        head.setFont (FontOptions (13.0f)); head.setJustificationType (Justification::centredLeft); head.setMinimumHorizontalScale (1.0f); status.setFont (FontOptions (12.5f)); status.setMinimumHorizontalScale (0.8f);
        findings.owner = this; list.setModel (this); list.setRowHeight (36); list.setColour (ListBox::backgroundColourId, Col::bg); found.setModel (&findings); found.setRowHeight (18); found.setColour (ListBox::backgroundColourId, Col::bg);
        code.setReadOnly (true); code.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 13.0f, Font::plain)); code.setColour (CodeEditorComponent::backgroundColourId, Colour (0xff101317)); code.setColour (CodeEditorComponent::defaultTextColourId, Col::text); code.setColour (CodeEditorComponent::lineNumberBackgroundId, Col::bg); code.setColour (CodeEditorComponent::highlightColourId, Col::select.withAlpha (0.3f)); code.setColourScheme (CodePanel::scheme());
        for (auto* b : { &one, &all, &undo, &close }) b->setWantsKeyboardFocus (false); one.setColour (TextButton::buttonColourId, Colour (0xff2f6b46)); all.setColour (TextButton::buttonColourId, Colour (0xff2f6b46)); close.setButtonText (ask ? "Leave them off" : "Close");
        bare.onClick = [this] { load(); }; one.onClick = [this] { approve (false); }; all.onClick = [this] { approve (true); }; undo.onClick = [this] { if (auto* q = now()) { ed.proc.shared->trust.withdraw (q->hash); ed.proc.askedCode.addIfNotAlreadyThere (q->hash); ed.proc.changed(); refresh(); } };
        close.onClick = [this] { MessageManager::callAsync ([s = Component::SafePointer<PlugxolotiEditor> (&ed)] { if (s) s->closeReview(); }); };
        list.updateContent(); list.selectRow (0); refresh();
    }
    void paint (Graphics& g) override { g.fillAll (Col::node); g.setColour (asking ? Col::select : Col::head.brighter (0.2f)); g.drawRect (getLocalBounds()); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (8); head.setBounds (r.removeFromTop (40)); r.removeFromTop (4); auto b = r.removeFromBottom (28); r.removeFromBottom (6); close.setBounds (b.removeFromRight (120)); b.removeFromRight (6);
        for (auto* x : { &one, &all, &undo }) if (x->isVisible()) { x->setBounds (b.removeFromLeft (170)); b.removeFromLeft (6); } bare.setBounds (b.removeFromLeft (150));
        list.setBounds (r.removeFromLeft (jmin (270, r.getWidth() / 3))); r.removeFromLeft (6); status.setBounds (r.removeFromTop (20)); if (found.isVisible()) { found.setBounds (r.removeFromTop (jmin (110, 18 * findings.getNumRows() + 4))); r.removeFromTop (4); } code.setBounds (r);
    }
    const bool asking; int count() const { return (int) items.size(); }
private:
    struct Findings : ListBoxModel
    {
        ReviewPanel* owner = nullptr; int getNumRows() override { auto* q = owner->now(); return q ? (int) q->findings.size() : 0; }
        void paintListBoxItem (int r, Graphics& g, int w, int h, bool sel) override { auto* q = owner->now(); if (! q || r >= (int) q->findings.size()) return; auto& f = q->findings[(size_t) r]; if (sel) g.fillAll (Col::head); g.setFont (12.5f); g.setColour (f.serious ? Col::error : Col::select); g.drawText ("line " + String (f.line), 6, 0, 70, h, Justification::centredLeft); g.setColour (Col::text); g.drawText (f.what, 78, 0, w - 80, h, Justification::centredLeft); }
        void selectedRowsChanged (int r) override { if (auto* q = owner->now(); q && r >= 0 && r < (int) q->findings.size()) owner->jump (q->findings[(size_t) r].line); }
    } findings;
    CodeReview* now() { const int r = list.getSelectedRow(); return r >= 0 && r < (int) items.size() ? &items[(size_t) r] : nullptr; }
    bool approved (const CodeReview& q) const { return ed.proc.shared->trust.approved (q.hash); }
    void jump (int line) { code.scrollToLine (jmax (0, line - 4)); code.selectRegion (CodeDocument::Position (doc, line - 1, 0), CodeDocument::Position (doc, line, 0)); }
    void load() { auto* q = now(); doc.replaceAllContent (q ? (bare.getToggleState() ? q->bare : q->text) : String()); code.scrollToLine (0); }
    void refresh()
    {
        auto* q = now(); int open = 0; for (auto& i : items) open += ! i.verified && ! approved (i); const bool ok = q && approved (*q), off = q && ! q->verified && ! ok; int serious = 0; if (q) for (auto& f : q->findings) serious += f.serious;
        one.setVisible (off); all.setVisible (open > 1); all.setButtonText ("Approve all " + String (open) + " modules"); undo.setVisible (q && ! q->verified && ok);
        status.setText (! q ? String() : (q->verified ? "Verified: this code is part of the installed library.  " : ok ? "You approved this code.  " : "Not approved, not running.  ") + (q->findings.empty() ? "No known risky patterns found, which is no proof that it is safe." : String (q->findings.size()) + (serious ? " places to check, " + String (serious) + " of them important (red). Click to jump:" : " places to check. Click to jump:")), dontSendNotification);
        status.setColour (Label::textColourId, off ? Col::select : Col::text); found.setVisible (q && ! q->findings.empty()); found.deselectAllRows(); found.updateContent(); list.repaint(); resized();
    }
    void approve (bool every)
    {
        for (auto& i : items) if (! i.verified && (every || &i == now())) ed.proc.shared->trust.approve (i.hash, i.title); ed.proc.changed(); bool left = false; for (auto& i : items) left |= ! i.verified && ! approved (i);
        if (asking && ! left) { close.onClick(); return; } if (asking) for (int k = 0; k < (int) items.size(); ++k) if (! approved (items[(size_t) k])) { list.selectRow (k); break; } refresh();
    }
    int getNumRows() override { return (int) items.size(); } void selectedRowsChanged (int) override { load(); refresh(); }
    void paintListBoxItem (int r, Graphics& g, int w, int h, bool sel) override
    {
        if (r >= (int) items.size()) return; auto& i = items[(size_t) r]; if (sel) g.fillAll (Col::head); const bool ok = i.verified || approved (i); int serious = 0; for (auto& f : i.findings) serious += f.serious;
        g.setColour (Col::text); g.setFont (13.0f); g.drawText (i.title + (i.paths.size() > 1 ? "  x" + String (i.paths.size()) : String()), 8, 2, w - 12, 17, Justification::centredLeft);
        g.setFont (11.5f); g.setColour (ok ? Colour (0xff7ee787) : serious ? Col::error : Col::select); g.drawText (i.verified ? "from the installed library" : ok ? "approved by you" : "off" + (i.findings.empty() ? String() : ", " + String (i.findings.size()) + " places to check"), 8, 18, w - 12, 15, Justification::centredLeft);
    }
    PlugxolotiEditor& ed; std::vector<CodeReview> items; CodeDocument doc; CPlusPlusCodeTokeniser tok; Label head, status; ListBox list, found; CodeEditorComponent code { doc, &tok }; ToggleButton bare { "Hide comments" }; TextButton one { "Approve this module" }, all, undo { "Withdraw approval" }, close;
};

//==============================================================================================
// Knobs, sliders, buttons and a keyboard: play them with the mouse, a learned MIDI controller or DAW automation.
class ControlView : public Component, public SettableTooltipClient
{
public:
    ControlView (PlugxolotiEditor& e, int i) : ed (e), index (i) { setSize (64, 96); refresh(); }
    void refresh() { auto& c = ed.proc.controls[index]; String t = "Control " + String (index + 1) + ": " + c.name; for (auto& x : c.targets) t << "\n-> " << x.path << " : " << x.param; if (c.midi.type != MidiBinding::None) t << "\nMIDI " << c.midi.text(); setTooltip (t); repaint(); }
    void tick() { const float v = ed.proc.macros[index]->get(); const bool l = ed.proc.learning == index, a = ed.proc.assigning == index; if (v != shown || l != learn || a != assign || l || a) { shown = v; learn = l; assign = a; repaint(); } }
    void paint (Graphics& g) override
    {
        auto it = ed.proc.controls.find (index); if (it == ed.proc.controls.end()) return; auto& c = it->second; const float v = ed.proc.macros[index]->get(); auto r = getLocalBounds().toFloat().reduced (2);
        const bool blink = (Time::getMillisecondCounter() / 250) & 1; g.setColour (Col::node); g.fillRoundedRectangle (r, 5); g.setColour ((learn || assign) && blink ? Col::select : Col::head.brighter (0.2f)); g.drawRoundedRectangle (r, 5, learn || assign ? 2.0f : 1.0f);
        g.setFont (10.5f); g.setColour (c.targets.empty() ? Col::dim : Col::text); g.drawFittedText (c.name, 4, 3, getWidth() - 8, 13, Justification::centred, 1);
        g.setColour (learn ? Col::select : Col::dim); g.setFont (9.5f); g.drawText (learn ? "move a control" : assign ? "click a knob" : c.midi.type != MidiBinding::None ? c.midi.text() : "#" + String (index + 1), 2, getHeight() - 15, getWidth() - 4, 12, Justification::centred);
        auto b = Rectangle<float> (4, 18, (float) getWidth() - 8, (float) getHeight() - 36);
        if (c.kind == Control::Knob)
        {
            const auto o = b.withSizeKeepingCentre (42, 42); const auto m = o.getCentre(); Path p, q; p.addCentredArc (m.x, m.y, 19, 19, 0, -2.4f, 2.4f, true); q.addCentredArc (m.x, m.y, 19, 19, 0, -2.4f, -2.4f + 4.8f * v, true);
            g.setColour (Col::head); g.fillEllipse (o.reduced (7)); g.strokePath (p, PathStrokeType (4)); g.setColour (Col::knob); g.strokePath (q, PathStrokeType (4)); g.setColour (Col::text); g.drawLine (Line<float> (m.getPointOnCircumference (4, -2.4f + 4.8f * v), m.getPointOnCircumference (13, -2.4f + 4.8f * v)), 2.4f);
        }
        else if (c.kind == Control::Slider) { auto t = b.withSizeKeepingCentre (8, b.getHeight()); g.setColour (Col::head); g.fillRoundedRectangle (t, 4); g.setColour (Col::knob); g.fillRoundedRectangle (t.withTop (t.getBottom() - t.getHeight() * v), 4); g.setColour (Col::text); g.fillRoundedRectangle (Rectangle<float> (26, 7).withCentre ({ t.getCentreX(), t.getBottom() - t.getHeight() * v }), 2); }
        else { auto t = b.withSizeKeepingCentre (c.kind == Control::Button ? 38.0f : 34.0f, c.kind == Control::Button ? 38.0f : 20.0f); g.setColour (v > 0.5f ? Col::select : Col::head); g.fillRoundedRectangle (t, c.kind == Control::Button ? 6.0f : 10.0f); if (c.kind == Control::Toggle) { g.setColour (Col::text); g.fillEllipse (t.withWidth (20).translated (v > 0.5f ? 14.0f : 0.0f, 0).reduced (3)); } }
    }
    void mouseDown (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { menu(); return; } auto& c = ed.proc.controls[index]; auto* p = ed.proc.macros[index]; start = p->get(); p->beginChangeGesture(); down = true;
        if (c.kind == Control::Button) ed.proc.setControl (index, 1, false); else if (c.kind == Control::Toggle) ed.proc.setControl (index, start > 0.5f ? 0.0f : 1.0f, false);
    }
    void mouseDrag (const MouseEvent& e) override { if (! down) return; auto& c = ed.proc.controls[index]; if (c.kind <= Control::Slider) ed.proc.setControl (index, start - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : c.kind == Control::Slider ? 60.0f : 150.0f), false); }
    void mouseUp (const MouseEvent&) override { if (! down) return; down = false; if (ed.proc.controls[index].kind == Control::Button) ed.proc.setControl (index, 0, false); ed.proc.macros[index]->endChangeGesture(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { if (ed.proc.controls[index].kind <= Control::Slider) ed.proc.setControl (index, ed.proc.macros[index]->get() + w.deltaY * 0.15f); }
    const int index;
private:
    void menu()
    {
        auto& c = ed.proc.controls[index]; PopupMenu m, k, t; m.addItem (1, "MIDI learn"); m.addItem (2, "Forget MIDI (" + c.midi.text() + ")", c.midi.type != MidiBinding::None); m.addItem (3, "Send value back to MIDI controller", true, c.feedback); m.addSeparator(); m.addItem (4, "Assign: click a module knob..."); m.addItem (5, "Range...", ! c.targets.empty());
        for (size_t i = 0; i < c.targets.size(); ++i) t.addItem (100 + (int) i, c.targets[i].path + " : " + c.targets[i].param); m.addSubMenu ("Remove target", t, ! c.targets.empty()); m.addSeparator(); const char* names[] { "Knob", "Slider", "Button", "Toggle" }; for (int i = 0; i < 4; ++i) k.addItem (20 + i, names[i], true, c.kind == i); m.addSubMenu ("Type", k); m.addItem (6, "Rename..."); m.addItem (7, "Delete control");
        m.showMenuAsync ({}, [s = SafePointer<ControlView> (this)] (int r)
        {
            if (! s || r == 0) return; auto& pr = s->ed.proc; const int i = s->index; if (! pr.controls.count (i)) return; auto& c = pr.controls[i];
            if (r == 1) { pr.learning = i; return; } if (r == 4) { pr.assigning = i; return; } if (r == 2) c.midi = {}; if (r == 3) c.feedback = ! c.feedback; if (r >= 20 && r < 24) c.kind = (Control::Kind) (r - 20); if (r >= 100 && r - 100 < (int) c.targets.size()) c.targets.erase (c.targets.begin() + (r - 100)); if (r == 7) pr.controls.erase (i);
            if (r == 5 || r == 6)
            {
                auto* aw = new AlertWindow (r == 5 ? "Range" : "Rename control", {}, MessageBoxIconType::NoIcon); if (r == 5) { aw->addTextEditor ("a", String (c.targets[0].lo), "Lowest value"); aw->addTextEditor ("b", String (c.targets[0].hi), "Highest value"); } else aw->addTextEditor ("a", c.name);
                aw->addButton ("OK", 1, KeyPress (KeyPress::returnKey)); aw->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
                aw->enterModalState (true, ModalCallbackFunction::create ([aw, r, i, e = SafePointer<PlugxolotiEditor> (&s->ed)] (int ok) { if (! ok || ! e || ! e->proc.controls.count (i)) return; auto& cc = e->proc.controls[i]; if (r == 6) cc.name = aw->getTextEditorContents ("a").trim(); else { const double a = aw->getTextEditorContents ("a").getDoubleValue(), b = aw->getTextEditorContents ("b").getDoubleValue(); if (a != b) for (auto& t : cc.targets) { t.lo = a; t.hi = b; } } e->proc.controlsChanged(); }), true); return;
            }
            pr.controlsChanged();
        });
    }
    PlugxolotiEditor& ed; float start = 0, shown = -1; bool down = false, learn = false, assign = false;
};

// A pin of the board, shown as what the patch uses it for: knob (analog in), button (digital in) or lamp (digital out).
class PinView : public Component, public SettableTooltipClient
{
public:
    PinView (PlugxolotiEditor& e, int p, PinRole r) : ed (e), pin (p), role (r) { setSize (52, 96); const char* n[] { "", "analog input: knob or CV", "digital input: button. Shift-click holds it down", "digital output: lamp" }; setTooltip (PlugxolotiProcessor::pinName (p) + ", " + n[(int) r] + (r == PinRole::Lamp ? "" : "\nRight-click: automation, MIDI learn")); }
    void tick() { const float v = role == PinRole::Lamp ? (ed.proc.lamp (pin) ? 1.0f : 0.0f) : ed.proc.pinValue (pin); if (v != shown) { shown = v; repaint(); } }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2); g.setColour (Col::node.darker (0.25f)); g.fillRoundedRectangle (r, 5); g.setColour (Col::head); g.drawRoundedRectangle (r, 5, 1); g.setFont (10.5f); g.setColour (Col::text); g.drawText (PlugxolotiProcessor::pinName (pin), 2, 3, getWidth() - 4, 13, Justification::centred);
        g.setFont (9.5f); g.setColour (Col::dim); g.drawText (role == PinRole::Analog ? "analog in" : role == PinRole::Button ? "button" : "lamp", 2, getHeight() - 15, getWidth() - 4, 12, Justification::centred); const float v = jlimit (0.0f, 1.0f, shown); const auto m = r.getCentre();
        if (role == PinRole::Analog) { Path p, q; p.addCentredArc (m.x, m.y, 16, 16, 0, -2.4f, 2.4f, true); q.addCentredArc (m.x, m.y, 16, 16, 0, -2.4f, -2.4f + 4.8f * v, true); g.setColour (Col::head); g.strokePath (p, PathStrokeType (4)); g.setColour (Col::knob); g.strokePath (q, PathStrokeType (4)); g.setColour (Col::text); g.drawLine (Line<float> (m.getPointOnCircumference (3, -2.4f + 4.8f * v), m.getPointOnCircumference (11, -2.4f + 4.8f * v)), 2.2f); }
        else if (role == PinRole::Button) { g.setColour (v > 0.5f ? Col::select : Col::head); g.fillRoundedRectangle (Rectangle<float> (30, 30).withCentre (m), 6); }
        else { g.setColour (v > 0.5f ? Colour (0xffff5d5d) : Col::head); g.fillEllipse (Rectangle<float> (20, 20).withCentre (m)); }
    }
    void mouseDown (const MouseEvent& e) override
    {
        if (role == PinRole::Lamp) return; auto& pr = ed.proc;
        if (e.mods.isPopupMenu())
        {
            PopupMenu m; m.addItem (1, "Create control (automation, MIDI)"); m.addItem (2, "MIDI learn"); if (role == PinRole::Button) m.addItem (3, "Create toggle control");
            m.showMenuAsync ({}, [&pr, p = pin, r = role] (int res) { if (res == 0) return; const auto n = PlugxolotiProcessor::pinName (p); const int k = pr.createControl (r == PinRole::Analog ? Control::Knob : res == 3 ? Control::Toggle : Control::Button, n); if (k < 0) return; pr.addTarget (k, "pin", n); if (res == 2) pr.learning = k; }); return;
        }
        start = pr.pinValue (pin); if (role == PinRole::Button) pr.setPin (pin, e.mods.isShiftDown() && start > 0.5f ? 0.0f : 1.0f);
    }
    void mouseDrag (const MouseEvent& e) override { if (role == PinRole::Analog && ! e.mods.isPopupMenu()) ed.proc.setPin (pin, start - (float) e.getDistanceFromDragStartY() / 150.0f); }
    void mouseUp (const MouseEvent& e) override { if (role == PinRole::Button && ! e.mods.isPopupMenu() && ! e.mods.isShiftDown()) ed.proc.setPin (pin, 0); }
private:
    PlugxolotiEditor& ed; const int pin; const PinRole role; float start = 0, shown = -1;
};

// The OLED display of the patch, pixel for pixel. Drag it anywhere, pull the corner to resize, right-click for colours.
class OledView : public Component, public SettableTooltipClient
{
public:
    OledView (PlugxolotiEditor& e, int i) : ed (e), index (i) { setTooltip ("Display of this patch. Drag to move, drag the corner to resize, right-click for colours."); setOpaque (false); fit(); }
    void tick()
    {
        auto& chip = ed.proc.engine.hardware().oled[index]; auto& s = ed.proc.screens[index]; const bool show = ed.proc.hasDisplay && chip.isOn() && ! s.hidden && ! ed.proc.isStopped(); if (show != isVisible()) { setVisible (show); if (show) { fit(); toFront (false); } }
        if (const auto v = chip.version(); show && v != seen) { seen = v; const int h = frame.height; chip.read (frame); if (h != frame.height) fit(); repaint(); }
    }
    void fit()
    {
        auto& s = ed.proc.screens[index]; setSize (128 * s.scale + 2 * bezel, frame.height * s.scale + 2 * bezel); const auto area = ed.canvasArea(); if (area.isEmpty()) return;
        const int x = s.x < 0 ? area.getWidth() - getWidth() - 22 : s.x, y = s.x < 0 ? 8 + index * (getHeight() + 8) : s.y; setTopLeftPosition (area.getX() + jlimit (0, jmax (0, area.getWidth() - getWidth()), x), area.getY() + jlimit (0, jmax (0, area.getHeight() - getHeight()), y));
    }
    void paint (Graphics& g) override
    {
        g.setColour (Colour (0xff050607)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 7); g.setColour (Col::head.brighter (0.25f)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 7, 1);
        const int s = ed.proc.screens[index].scale, h = frame.height; const float level = 0.6f + 0.4f * (float) frame.contrast / 255.0f; Image img (Image::ARGB, 128, h, true); { Image::BitmapData d (img, Image::BitmapData::writeOnly); for (int y = 0; y < h; ++y) { const auto c = colourAt (y).withMultipliedBrightness (level); for (int x = 0; x < 128; ++x) if (frame.on && (frame.allOn || ((frame.rows[y >> 3][x] >> (y & 7) & 1) != 0) != frame.inverted)) d.setPixelColour (x, y, c); } }
        g.setImageResamplingQuality (Graphics::lowResamplingQuality); g.drawImage (img, bezel, bezel, 128 * s, h * s, 0, 0, 128, h);
        if (s >= 3) { g.setColour (Colour (0xff050607).withAlpha (0.55f)); for (int x = 1; x < 128; ++x) g.fillRect (bezel + x * s - 1, bezel, 1, h * s); for (int y = 1; y < h; ++y) g.fillRect (bezel, bezel + y * s - 1, 128 * s, 1); }
        g.setColour (Col::dim); const float w = (float) getWidth(), z = (float) getHeight(); for (float k : { 4.0f, 8.0f }) g.drawLine (w - k - 2, z - 3, w - 3, z - k - 2, 1);
    }
    void mouseDown (const MouseEvent& e) override
    {
        toFront (false); sizing = e.x > getWidth() - 16 && e.y > getHeight() - 16; from = getPosition(); startScale = ed.proc.screens[index].scale; if (! e.mods.isPopupMenu()) return;
        PopupMenu m, z; const char* c[] { "Yellow and blue", "White", "Blue", "Amber", "Green" }; auto& s = ed.proc.screens[index]; for (int i = 0; i < 5; ++i) m.addItem (1 + i, c[i], true, s.colour == i); for (int i = 1; i <= 10; ++i) z.addItem (20 + i, String (i) + "x", true, s.scale == i); m.addSeparator(); m.addSubMenu ("Size", z); m.addItem (10, "Hide (the Screen button shows it again)");
        m.showMenuAsync ({}, [p = SafePointer<OledView> (this)] (int r) { if (! p || r == 0) return; auto& q = p->ed.proc.screens[p->index]; if (r <= 5) q.colour = r - 1; else if (r == 10) q.hidden = true; else q.scale = r - 20; p->fit(); p->repaint(); });
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return; auto& s = ed.proc.screens[index]; const auto off = e.getEventRelativeTo (getParentComponent()).getOffsetFromDragStart(); const auto area = ed.canvasArea();
        if (sizing) { s.scale = jlimit (1, 10, roundToInt ((float) (128 * startScale + off.x) / 128.0f)); if (s.x < 0) { s.x = from.x - area.getX(); s.y = from.y - area.getY(); } } else { s.x = jmax (0, from.x + off.x - area.getX()); s.y = jmax (0, from.y + off.y - area.getY()); } fit(); repaint();
    }
    void mouseMove (const MouseEvent& e) override { setMouseCursor (e.x > getWidth() - 16 && e.y > getHeight() - 16 ? MouseCursor::BottomRightCornerResizeCursor : MouseCursor::DraggingHandCursor); }
private:
    Colour colourAt (int y) const { switch (ed.proc.screens[index].colour) { case 0: return y < 16 && frame.height > 32 ? Colour (0xffffd23c) : Colour (0xff4fc3ff); case 1: return Colour (0xfff2f7ff); case 2: return Colour (0xff4f9dff); case 3: return Colour (0xffffa733); default: return Colour (0xff6bff8a); } }
    static constexpr int bezel = 10; PlugxolotiEditor& ed; int index; VirtualOled::Frame frame; uint32_t seen = 0; bool sizing = false; Point<int> from; int startScale = 3;
};

class ControlPanel : public Component
{
public:
    explicit ControlPanel (PlugxolotiEditor& e) : ed (e), keys (e.proc.keyboard, MidiKeyboardComponent::horizontalKeyboard)
    {
        const char* names[] { "+ Knob", "+ Slider", "+ Button", "+ Toggle" };
        for (int i = 0; i < 4; ++i) { auto* b = add.add (new TextButton (names[i])); b->onClick = [this, i] { ed.proc.createControl ((Control::Kind) i, {}); }; addAndMakeVisible (b); b->setWantsKeyboardFocus (false); }
        midi.onClick = [this] { midiMenu(); }; midi.setWantsKeyboardFocus (false); addAndMakeVisible (midi); addAndMakeVisible (view); view.setViewedComponent (&row, false); view.setScrollBarsShown (false, true); addAndMakeVisible (keys); keys.setAvailableRange (24, 108); keys.setLowestVisibleKey (36); keys.setKeyWidth (15); keys.setMidiChannelsToDisplay (0xffff & ~(1 << 9));      // not the drum pads
        keys.setWantsKeyboardFocus (false); rebuild();
    }
    void rebuild() { items.clear(); int x = 4; for (auto& [i, c] : ed.proc.controls) { auto* v = items.add (new ControlView (ed, i)); row.addAndMakeVisible (v); v->setTopLeftPosition (x, 2); x += v->getWidth() + 4; }
        pinViews.clear(); for (auto& [p, role] : ed.proc.pins) if (ed.proc.controlFor ("pin", PlugxolotiProcessor::pinName (p)) < 0) { auto* v = pinViews.add (new PinView (ed, p, role)); row.addAndMakeVisible (v); v->setTopLeftPosition (x, 2); x += v->getWidth() + 4; } row.setSize (jmax (x, 10), 100); repaint(); }
    void tick() { for (auto* v : items) v->tick(); for (auto* v : pinViews) v->tick(); const int a = ed.proc.midiActivity.load(); if ((a > 0) != lit) { lit = a > 0; repaint (light); } if (a > 0) ed.proc.midiActivity = a - 1; }
    void paint (Graphics& g) override { g.fillAll (Col::bg.darker (0.3f)); g.setColour (lit ? Colour (0xff7ee787) : Col::head); g.fillEllipse (light.toFloat()); if (ed.proc.controls.empty() && pinViews.isEmpty()) { g.setColour (Col::dim); g.setFont (13.0f); g.drawText ("Add a control here, or right-click any module knob: Create control / MIDI learn. Each control can be automated from your DAW.", view.getBounds().reduced (12), Justification::centredLeft, true); } }
    void resized() override { auto r = getLocalBounds().reduced (4); keys.setBounds (r.removeFromBottom (54)); keys.setKeyWidth (jmax (12.0f, (float) keys.getWidth() / 50.0f)); r.removeFromBottom (3); auto l = r.removeFromLeft (76); for (auto* b : add) b->setBounds (l.removeFromTop (20).withTrimmedBottom (2)); midi.setBounds (l.removeFromTop (22)); light = midi.getBounds().removeFromRight (8).withSizeKeepingCentre (6, 6).translated (11, 0); r.removeFromLeft (12); view.setBounds (r); }
    static constexpr int height = 172;
private:
    void midiMenu()
    {
        PopupMenu m, in, out; const auto ins = MidiInput::getAvailableDevices(); const auto outs = MidiOutput::getAvailableDevices(); auto& p = ed.proc; in.addItem (1, "None (use the MIDI from the DAW / app)", true, p.midiInId.isEmpty()); out.addItem (2, "None (use the DAW / app MIDI output)", true, p.midiOutId.isEmpty());
        for (int i = 0; i < ins.size(); ++i) in.addItem (100 + i, ins[i].name, true, ins[i].identifier == p.midiInId); for (int i = 0; i < outs.size(); ++i) out.addItem (500 + i, outs[i].name, true, outs[i].identifier == p.midiOutId); m.addSubMenu ("Open MIDI input directly", in); m.addSubMenu ("Open MIDI output directly", out);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (midi), [s = SafePointer<ControlPanel> (this), ins, outs] (int r) { if (! s || r == 0) return; auto& pr = s->ed.proc; const auto err = r == 1 ? pr.openMidiInput ({}) : r == 2 ? pr.openMidiOutput ({}) : r >= 500 ? pr.openMidiOutput (outs[r - 500].identifier) : pr.openMidiInput (ins[r - 100].identifier); if (err.isNotEmpty()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "MIDI", err); });
    }
    PlugxolotiEditor& ed; OwnedArray<TextButton> add; TextButton midi { "MIDI..." }; Component row; Viewport view; OwnedArray<ControlView> items; OwnedArray<PinView> pinViews; MidiKeyboardComponent keys; Rectangle<int> light; bool lit = false;
};

//==============================================================================================
PlugxolotiEditor::PlugxolotiEditor (PlugxolotiProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    lnf.setColourScheme (LookAndFeel_V4::getDarkColourScheme()); lnf.setColour (TextButton::buttonColourId, Col::head); lnf.setColour (ComboBox::backgroundColourId, Col::bg); setLookAndFeel (&lnf);
    for (auto* b : { &bNew, &bOpen, &bSave, &bUndo, &bRedo, &bAdd, &bLibrary, &bUp, &bControls, &bStop, &bBlocked, &bScreen }) { addAndMakeVisible (b); b->setWantsKeyboardFocus (false); } addAndMakeVisible (lStatus); addAndMakeVisible (lPath); lStatus.setJustificationType (Justification::centredRight); lStatus.setFont (FontOptions (12.0f)); addAndMakeVisible (viewport);
    controls = std::make_unique<ControlPanel> (*this); addAndMakeVisible (*controls); bControls.onClick = [this] { showControls (! controls->isVisible()); }; proc.controlsBroadcast.addChangeListener (this);
    bStop.setTooltip ("Silence everything at once and unload all modules (Ctrl + full stop). Start begins the patch afresh."); bStop.onClick = [this] { proc.setStopped (! proc.isStopped()); }; bBlocked.setColour (TextButton::buttonColourId, Colour (0xff7a5520)); bBlocked.onClick = [this] { openReview (proc.lastReport.blocked, true); };
    bScreen.setTooltip ("Show or hide the display of this patch"); bScreen.onClick = [this] { const bool any = std::any_of (std::begin (proc.screens), std::end (proc.screens), [] (auto& s) { return s.hidden; }); for (auto& s : proc.screens) s.hidden = ! any; }; for (int i = 0; i < 2; ++i) addChildComponent (oleds.add (new OledView (*this, i)));
    bLibrary.setTooltip ("Your modules, patches and samples; repair of the bundled ones"); bLibrary.onClick = [this] { libraryMenu(); };
    canvas = std::make_unique<PatchCanvas> (*this); viewport.setViewedComponent (canvas.get(), false); viewport.setWantsKeyboardFocus (false);
    bNew.onClick = [this] { path.clear(); proc.setDocument (std::make_shared<PatchDoc>(), {}); }; bOpen.onClick = [this] { openFile(); }; bSave.onClick = [this] { saveFile (ModifierKeys::currentModifiers.isShiftDown()); }; bUndo.onClick = [this] { proc.undo(); }; bRedo.onClick = [this] { proc.redo(); }; bUp.onClick = [this] { leave(); }; bAdd.onClick = [this] { openBrowser (viewport.getViewPosition() + Point<int> (120, 100)); };
    proc.documentChanged.addChangeListener (this); proc.buildFinished.addChangeListener (this); setWantsKeyboardFocus (true); setResizable (true, true); setResizeLimits (700, 400, 3200, 2000); setSize (1100, 700); startTimerHz (30); updateStatus(); askAboutCode();
    if (auto& p0 = proc.shared->problem; p0.isNotEmpty()) { AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Plugxoloti", p0 + "\n\nCheck the free space, then use Library > Repair."); p0.clear(); }
}
PlugxolotiEditor::~PlugxolotiEditor() { proc.documentChanged.removeChangeListener (this); proc.buildFinished.removeChangeListener (this); proc.controlsBroadcast.removeChangeListener (this); controls = nullptr; viewport.setViewedComponent (nullptr, false); browser = nullptr; code = nullptr; review = nullptr; oleds.clear(); canvas = nullptr; setLookAndFeel (nullptr); }

// The patch on screen. Sub-patches that live in a file (the library's, or .axs files next to the patch) are shown from a cached copy
// until something in them is changed; makeLocal() then puts a private copy into the patch.
PatchDoc* PlugxolotiEditor::view()
{
    auto* d = proc.doc.get(); fromFile = fromLibrary = false; String key;
    for (int i = 0; i < path.size(); ++i)
    {
        auto* n = d->find (path[i]); key << path[i] << "/"; auto s = n ? n->sub : nullptr;
        if (n && ! s) { fromLibrary |= proc.isVerifiedSub (*n, *d); auto& o = opened[key]; if (! o.second || o.first != n->type) o = { n->type, proc.subDocOf (*n, *d) }; s = o.second; fromFile = s != nullptr; }
        if (! s) { path.removeRange (i, path.size()); break; } d = s.get();
    }
    return d;
}
void PlugxolotiEditor::makeLocal()
{
    view(); if (! fromFile) return; auto* d = proc.doc.get(); String key; bool verified = false;
    for (auto& p : StringArray (path))
    {
        auto* n = d->find (p); key << p << "/"; if (! n) return;
        if (! n->sub)
        {
            verified |= proc.isVerifiedSub (*n, *d); auto it = opened.find (key); if (it == opened.end() || ! it->second.second) return; n->sub = it->second.second->clone();
            std::function<void (PatchDoc&)> portable = [&] (PatchDoc& x) { for (auto& q : x.nodes) { if (q.embedded) { auto e = std::make_shared<ModuleDef> (*q.embedded); CodeGen::makePortable (*e); q.embedded = e; } if (q.sub) portable (*q.sub); } }; portable (*n->sub);
            if (verified) proc.approveAllIn (*n->sub);      // the same code, just stored in the patch now
            n->kind = NodeDoc::Patcher; n->type = "patch/patcher"; n->uuid.clear(); n->sha.clear(); if (n->raw) { auto x = std::make_shared<XmlElement> (*n->raw); x->setTagName ("patcher"); x->removeAttribute ("uuid"); x->removeAttribute ("sha"); n->raw = x; }
        }
        d = n->sub.get();
    }
    updateStatus();
}
void PlugxolotiEditor::openPatch (std::shared_ptr<PatchDoc> d, const File& f) { path.clear(); opened.clear(); proc.askedCode.clear(); review = nullptr; tidy = true; proc.setDocument (d, f); }
void PlugxolotiEditor::beginEdit() { proc.beginEdit(); makeLocal(); }
void PlugxolotiEditor::showCode (const String& name)
{
    std::vector<CodeReview> v; auto* d = view(); auto* node = d->find (name); if (! node) return;
    std::function<void (const NodeDoc&, const PatchDoc&, const String&, bool)> add = [&] (const NodeDoc& n, const PatchDoc& owner, const String& at, bool verified)
    {
        if (n.kind == NodeDoc::Comment) return; if (auto s = proc.subDocOf (n, owner)) { verified |= proc.isVerifiedSub (n, owner); for (auto& c : s->nodes) add (c, *s, at + "/" + c.name, verified); return; }
        auto def = PlugxolotiProcessor::defOf (n, *proc.shared->lib); if (! def) return; if (! n.embedded) if (auto i = proc.engine.instancesAt (at); ! i.empty() && i[0]->def->id == def->id) def = i[0]->def;     // the variant that is running
        auto r = CodeReview::make (*def, n.attribs, at); r.verified |= verified && (n.embedded || CodeReview::isShipped (*def)); for (auto& q : v) if (q.hash == r.hash) { q.paths.add (at); return; } v.push_back (std::move (r));
    };
    add (*node, *d, prefix() + name, fromLibrary); if (! v.empty()) openReview (std::move (v), false);
}
void PlugxolotiEditor::openReview (std::vector<CodeReview> r, bool asking) { if (r.empty()) return; closeBrowser(); review = std::make_unique<ReviewPanel> (*this, std::move (r), asking); addAndMakeVisible (*review); review->toFront (false); resized(); }
int PlugxolotiEditor::reviewCount() const { return review ? review->count() : 0; }
bool PlugxolotiEditor::isAsking() const { return review && review->asking; }
void PlugxolotiEditor::applyCode() { if (code) code->doApply(); }
void PlugxolotiEditor::closeReview() { review = nullptr; resized(); }
void PlugxolotiEditor::askAboutCode()     // opens by itself once for code not seen before; afterwards the banner stays
{
    if (proc.isStopped()) return; bool fresh = false; for (auto& b : proc.lastReport.blocked) fresh |= proc.askedCode.addIfNotAlreadyThere (b.hash); if (fresh) openReview (proc.lastReport.blocked, true); else if (review && review->asking && proc.lastReport.blocked.empty()) closeReview(); else resized();
}
void PlugxolotiEditor::enter (const String& n) { closeCode(); path.add (n); tidy = true; proc.documentChanged.sendChangeMessage(); }
void PlugxolotiEditor::leave() { closeCode(); path.remove (path.size() - 1); proc.documentChanged.sendChangeMessage(); }
void PlugxolotiEditor::openBrowser (Point<int> p) { browser = std::make_unique<ModuleBrowser> (*this, p); addAndMakeVisible (*browser); auto at = getLocalPoint (canvas.get(), p); browser->setTopLeftPosition (jlimit (0, jmax (0, getWidth() - browser->getWidth()), at.x), jlimit (34, jmax (34, getHeight() - browser->getHeight()), at.y)); browser->focus(); }
void PlugxolotiEditor::closeBrowser() { browser = nullptr; }
void PlugxolotiEditor::editModule (const String& n) { auto* d = view()->find (n); if (! d) return; auto def = PlugxolotiProcessor::defOf (*d, *proc.shared->lib); if (! def) return; code = std::make_unique<CodePanel> (*this, n, *def); addAndMakeVisible (*code); resized(); }
void PlugxolotiEditor::closeCode() { code = nullptr; resized(); }
void PlugxolotiEditor::changeListenerCallback (ChangeBroadcaster* b)
{
    if (b == &proc.controlsBroadcast) { controls->rebuild(); canvas->refreshMappings(); return; }
    if (b == &proc.documentChanged) { if (code && ! view()->find (code->name)) closeCode(); canvas->rebuild(); if (tidy && (proc.file != File() || fromFile)) canvas->untangle(); tidy = false; } else { canvas->applyErrors(); if (code) code->showResult(); askAboutCode(); } updateStatus();
}
void PlugxolotiEditor::updateStatus()
{
    auto& r = proc.lastReport; lPath.setText ((proc.file == File() ? String ("untitled") : proc.file.getFileName()) + (path.isEmpty() ? String() : "  >  " + path.joinIntoString ("  >  ")) + (fromFile ? "   (from the library: changes make a private copy)" : ""), dontSendNotification); bUp.setVisible (! path.isEmpty());
    const bool off = proc.isStopped(); bStop.setButtonText (off ? "Start" : "Stop"); bStop.setColour (TextButton::buttonColourId, off ? Colour (0xff2f6b46) : Colour (0xffa83232));
    const int n = (int) r.blocked.size(); bBlocked.setButtonText (String (n) + (n == 1 ? " module is" : " modules are") + " switched off because " + (n == 1 ? "its" : "their") + " code is not verified. Click to read and approve."); if (bBlocked.isVisible() != (n > 0 && ! review) || bScreen.isVisible() != proc.hasDisplay) resized();
    if (proc.shared->isBusy()) { lStatus.setText ("Checking the library...", dontSendNotification); lStatus.setColour (Label::textColourId, Col::select); return; }
    if (off) { lStatus.setText ("STOPPED: no sound, no module is running", dontSendNotification); lStatus.setColour (Label::textColourId, Col::select); return; }
    lStatus.setText (String (r.compiled) + " compiled, " + String (r.reused) + " reused, " + String (r.ms, 1) + " ms" + (r.errors.empty() ? String() : "   " + String (r.errors.size()) + " error(s)") + "   CPU " + String (proc.cpu.load() * 100.0f, 1) + "%", dontSendNotification); lStatus.setColour (Label::textColourId, r.errors.empty() ? Col::dim : Col::error);
}
int PlugxolotiEditor::countOverlaps() { int n = 0; for (int i = 0; i < canvas->views.size(); ++i) for (int k = 0; k < i; ++k) if (canvas->views[i]->kind != NodeDoc::Comment && canvas->views[k]->kind != NodeDoc::Comment && canvas->views[i]->getBounds().intersects (canvas->views[k]->getBounds())) ++n; return n; }
void PlugxolotiEditor::showControls (bool on) { controls->setVisible (on); resized(); }
Rectangle<int> PlugxolotiEditor::canvasArea() const { return viewport.getBounds(); }
void PlugxolotiEditor::timerCallback() { canvas->tick(); controls->tick(); for (auto* o : oleds) o->tick(); static int n = 0; if (++n % 15 == 0) updateStatus(); }
void PlugxolotiEditor::openFile()
{
    chooser = std::make_unique<FileChooser> ("Open Axoloti patch", proc.file.existsAsFile() ? proc.file : SharedLibrary::patches(), "*.axp;*.axh;*.axs");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { auto f = c.getResult(); if (f == File()) return; if (auto d = PatchDoc::load (f)) openPatch (d, f); else AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Open", "This file is not a readable patch."); });
}
void PlugxolotiEditor::saveFile (bool as)
{
    auto write = [this] (const File& f) { proc.doc->folder = f.getParentDirectory(); if (proc.doc->toXml()->writeTo (f)) { proc.file = f; proc.saveControlsBeside (f); } else AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Save", "Could not write " + f.getFullPathName()); updateStatus(); };
    const bool inLibrary = proc.file.isAChildOf (SharedLibrary::patches()); if (! as && ! inLibrary && proc.file != File()) { write (proc.file); return; }     // never overwrite the bundled demos
    chooser = std::make_unique<FileChooser> ("Save patch", inLibrary || proc.file == File() ? Folders::patches().getChildFile (proc.file == File() ? String ("untitled.axp") : proc.file.getFileName()) : proc.file, "*.axp");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [write] (const FileChooser& c) { if (auto f = c.getResult(); f != File()) { f.getParentDirectory().createDirectory(); write (f.withFileExtension ("axp")); } });
}
void PlugxolotiEditor::libraryMenu()
{
    PopupMenu m; m.addItem (1, "Open the Plugxoloti folder (modules, patches, SD card)"); m.addItem (2, "Load new and changed modules", ! proc.shared->isBusy()); m.addSeparator(); m.addItem (3, "Repair the bundled modules and patches", ! proc.shared->isBusy() && ! Bundle::get().isEmpty());
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (bLibrary), [s = SafePointer<PlugxolotiEditor> (this)] (int r) { if (! s || r == 0) return; if (r == 1) Folders::home().startAsProcess(); else s->refreshLibrary (r == 2 ? SharedLibrary::Refresh::modulesOnly : SharedLibrary::Refresh::repair); });
}
String PlugxolotiEditor::describe (const Bundle::Report& r, SharedLibrary::Refresh what)
{
    String t; auto files = [] (int n) { return String (n) + (n == 1 ? " file" : " files"); }; auto list = [] (const StringArray& a) { String s; for (int i = 0; i < jmin (12, a.size()); ++i) s << "    " << a[i] << "\n"; if (a.size() > 12) s << "    and " << (a.size() - 12) << " more\n"; return s; };
    if (what == SharedLibrary::Refresh::replaceChanged) t << files (r.changed.size()) << " put back to the original. Your versions are in\n" << r.backup.getFullPathName() << "\n";
    else if (r.added + r.updated + r.changed.size() + r.failed.size() == 0) return "All " + files ((int) Bundle::get().entries().size()) + " are complete and unchanged.";
    if (r.added) t << files (r.added) << (r.added == 1 ? " was" : " were") << " missing and restored.\n"; if (r.updated && what == SharedLibrary::Refresh::repair) t << files (r.updated) << (r.updated == 1 ? " was" : " were") << " from an older version and renewed.\n";
    if (! r.failed.isEmpty()) t << "\n" << files (r.failed.size()) << " could not be read or written:\n" << list (r.failed);
    if (! r.changed.isEmpty() && what == SharedLibrary::Refresh::repair) t << "\nWarning: " << files (r.changed.size()) << (r.changed.size() == 1 ? " differs from the original and was kept as it is:\n" : " differ from the original and were kept as they are:\n") << list (r.changed) << "\nYou can put the originals back. Your versions are then moved to the folder library-changed, not deleted.\n";
    return t.trim();
}
void PlugxolotiEditor::refreshLibrary (SharedLibrary::Refresh what)
{
    proc.shared->refresh (what, [s = SafePointer<PlugxolotiEditor> (this), what] (const Bundle::Report& r)
    {
        if (! s) return; s->updateStatus(); if (what == SharedLibrary::Refresh::modulesOnly) return; const bool choice = what == SharedLibrary::Refresh::repair && ! r.changed.isEmpty();
        auto* w = new AlertWindow ("Bundled modules and patches", describe (r, what), choice || ! r.failed.isEmpty() ? MessageBoxIconType::WarningIcon : MessageBoxIconType::InfoIcon, s.getComponent());
        w->addButton (choice ? "Keep my versions" : "OK", 0, KeyPress (KeyPress::escapeKey), KeyPress (KeyPress::returnKey)); if (choice) w->addButton ("Put the originals back", 1);
        w->enterModalState (true, ModalCallbackFunction::create ([s] (int k) { if (k == 1 && s) s->refreshLibrary (SharedLibrary::Refresh::replaceChanged); }), true);
    });
    updateStatus();
}
bool PlugxolotiEditor::keyPressed (const KeyPress& k)
{
    const auto cmd = ModifierKeys::commandModifier; if (k == KeyPress ('.', cmd, 0)) { proc.setStopped (! proc.isStopped()); return true; } if (k == KeyPress ('z', cmd, 0)) return proc.undo(); if (k == KeyPress ('y', cmd, 0)) return proc.redo(); if (k == KeyPress ('s', cmd, 0)) { saveFile (false); return true; } if (k == KeyPress ('d', cmd, 0)) { canvas->duplicateSelected(); return true; }
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { canvas->deleteSelected(); return true; } if (k == KeyPress::escapeKey && browser) { closeBrowser(); return true; } if (k == KeyPress ('n')) { openBrowser (canvas->getMouseXYRelative()); return true; } return false;
}
void PlugxolotiEditor::paint (Graphics& g) { g.fillAll (Col::node); }
void PlugxolotiEditor::resized()
{
    auto r = getLocalBounds(); auto t = r.removeFromTop (32).reduced (4); bStop.setBounds (t.removeFromLeft (56)); t.removeFromLeft (8); for (auto* b : { &bNew, &bOpen, &bSave, &bUndo, &bRedo }) { b->setBounds (t.removeFromLeft (52)); t.removeFromLeft (3); } bAdd.setBounds (t.removeFromLeft (82)); t.removeFromLeft (3); bLibrary.setBounds (t.removeFromLeft (62)); t.removeFromLeft (6); bControls.setBounds (t.removeFromLeft (70)); t.removeFromLeft (3); bScreen.setVisible (proc.hasDisplay); if (proc.hasDisplay) { bScreen.setBounds (t.removeFromLeft (60)); t.removeFromLeft (3); } bUp.setBounds (t.removeFromLeft (52)); lStatus.setBounds (t.removeFromRight (jmin (360, t.getWidth() / 2))); lPath.setBounds (t);
    if (review) review->setBounds (r); bBlocked.setVisible (! review && ! proc.lastReport.blocked.empty()); if (bBlocked.isVisible()) bBlocked.setBounds (r.removeFromTop (24).reduced (4, 1));
    if (controls->isVisible()) controls->setBounds (r.removeFromBottom (ControlPanel::height));
    if (code) code->setBounds (r.removeFromRight (jmin (560, r.getWidth() / 2))); viewport.setBounds (r); for (auto* o : oleds) o->fit();
}
