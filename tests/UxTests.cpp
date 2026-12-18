// Serge Animal TKB v2 — G2u UX suite (satk_uxtests). JUCE-linked, headless.
// Requires a logged-in GUI session and JUCE_MODAL_LOOPS_PERMITTED=1
// (documented constraint, GAUNTLET rev B).
//   U01 — corner drag zooms (amendment 2026-11-03b): below the screen cap the
//         window is exactly the panel at that zoom (no blank space); past the
//         cap the window stays capped and the panel scrolls; range 0.5x-2.4x;
//         the persisted value IS the actual zoom.
//   U02 — the visible ZOOM control sets preset scales through that same
//         persisted zoom; zoom + cables + params survive a full plugin state
//         round-trip and a fresh editor opens at the restored zoom.
//   U03 — every interactive widget (knob, jack, button, toggle, TKB pad,
//         menu) returns a tooltip >= 15 chars; a shared TooltipWindow is
//         installed.
//   U04 — headless editor -> PNG snapshot smoke test.
//   U06 — VCV Rack-style cable gestures (pick up / re-patch / delete / stack,
//         most-recent-first).
//   U05 — factory programs: count/names, setCurrentProgram applies knobs +
//         cables, the editor PRESET menu follows and drives the program.
// Exit code = number of failures.
#include "../src/plugin/PluginProcessor.h"
#include "../src/ui/MainView.h"
#include "../src/plugin/Presets.h"
#include <cstdio>

static int passed = 0, failed = 0;
static void CHECK (bool ok, const char* name, double a = 0, double b = 0)
{
    if (ok) { ++passed; std::printf ("  PASS  %-58s", name); }
    else    { ++failed; std::printf ("  FAIL  %-58s", name); }
    if (std::abs (a) > 0.0 || std::abs (b) > 0.0) std::printf ("  [%.6g / %.6g]", a, b);
    std::printf ("\n");
}
static void GROUP (const char* g) { std::printf ("\n== %s ==\n", g); }

static void pump (int times = 4, int ms = 30)
{
    for (int i = 0; i < times; ++i)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
}

// walk the component tree collecting our interactive widget types
struct WidgetCensus
{
    int knobs = 0, jacks = 0, toggles = 0, buttons = 0, pads = 0, menus = 0, textButtons = 0;
    int badTooltips = 0;
    juce::StringArray offenders;

    void visit (juce::Component* c)
    {
        juce::String tip;
        bool interactive = false;
        if      (auto* w1 = dynamic_cast<satkui::KnobW*> (c))     { ++knobs;   tip = w1->getTooltip(); interactive = true; }
        else if (auto* w2 = dynamic_cast<satkui::JackW*> (c))     { ++jacks;   tip = w2->getTooltip(); interactive = true; }
        else if (auto* w3 = dynamic_cast<satkui::ToggleW*> (c))   { ++toggles; tip = w3->getTooltip(); interactive = true; }
        else if (auto* w4 = dynamic_cast<satkui::ButtonW*> (c))   { ++buttons; tip = w4->getTooltip(); interactive = true; }
        else if (auto* w5 = dynamic_cast<satkui::TouchPadW*> (c)) { ++pads;    tip = w5->getTooltip(); interactive = true; }
        else if (auto* w6 = dynamic_cast<juce::ComboBox*> (c))    { ++menus;   tip = w6->getTooltip(); interactive = true; }
        else if (auto* w8 = dynamic_cast<satkui::SelectorW*> (c)) { ++menus;   tip = w8->getTooltip(); interactive = true; }
        else if (auto* w7 = dynamic_cast<juce::TextButton*> (c))  { ++textButtons; tip = w7->getTooltip(); interactive = true; }

        if (interactive && tip.trim().length() < 15)
        {
            ++badTooltips;
            if (offenders.size() < 8) offenders.add (c->getName() + " [" + tip + "]");
        }
        for (auto* child : c->getChildren())
            visit (child);
    }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::printf ("Serge Animal TKB v2 — UX suite (G2u)\n");

    SatkProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
    auto* ed = dynamic_cast<satkui::SatkEditor*> (edBase.get());
    if (ed == nullptr)
    {
        std::printf ("FATAL: editor is not a SatkEditor\n");
        return 1;
    }
    pump(); // flush async ParameterAttachment initial updates

    const int W = ed->view.logicalW, H = ed->view.logicalH;
    std::printf ("editor logical size: %dx%d\n", W, H);

    // ---------------------------------------------------------------- U01 --
    GROUP ("U01 corner-drag zoom, screen cap, scroll past the cap");
    {
        auto* con = dynamic_cast<satkui::PanelConstrainer*> (ed->getConstrainer());
        CHECK (con != nullptr, "editor uses the panel zoom constrainer");
        const int HH = satkui::HEADER_H;
        const auto cap = ed->windowCap();
        std::printf ("  window cap: %dx%d\n", cap.x, cap.y);
        auto drag = [&] (int w, int h)
        {
            juce::Rectangle<int> b (0, 0, w, h);
            con->checkBounds (b, ed->getBounds(), {}, false, false, true, true);
            ed->setSize (b.getWidth(), b.getHeight());
            pump (1);
        };
        // below the cap: window == panel x zoom
        const float zSmall = juce::jmin (0.6f, ((float) cap.y - (float) HH) / (float) H * 0.9f);
        drag ((int) std::lround ((float) W * zSmall), 10);
        CHECK (std::abs (ed->getZoom() - zSmall) < 0.01f
               && ed->getHeight() == (int) std::lround ((float) H * ed->getZoom()) + HH
               && ! ed->viewport.getVerticalScrollBar().isVisible(),
               "below the cap: window is the panel at the zoom (no blank space, no scroll)",
               ed->getZoom(), zSmall);
        CHECK (std::abs (proc.getEditorScale() - ed->getZoom()) < 1e-4f, "corner drag writes the persisted zoom",
               proc.getEditorScale());

        // drag far past the cap: zoom keeps rising, window stays capped, panel scrolls
        drag (W * 2, H * 2);
        CHECK (ed->getWidth() <= cap.x && ed->getHeight() <= cap.y,
               "past the cap: window never exceeds the screen cap", ed->getWidth(), ed->getHeight());
        CHECK (ed->getZoom() > ((float) cap.y - (float) HH) / (float) H + 0.05f
               && ed->viewport.getVerticalScrollBar().isVisible(),
               "past the cap: zoom keeps rising and the panel scrolls", ed->getZoom());

        // and back down: scrollbars go away, window follows the zoom again
        drag ((int) std::lround ((float) W * zSmall), 10);
        CHECK (! ed->viewport.getVerticalScrollBar().isVisible()
               && std::abs (ed->getZoom() - zSmall) < 0.01f,
               "shrinking below the cap restores proportional window", ed->getZoom());
    }

    // ---------------------------------------------------------------- U02 --
    GROUP ("U02 zoom control + full plugin state round-trip");
    {
        ed->zoomBox.setSelectedId (150, juce::sendNotificationSync);
        pump (2);
        CHECK (std::abs (proc.getEditorScale() - 1.5f) < 0.01f,
               "ZOOM 150% writes persisted zoom 1.5", proc.getEditorScale());
        {
            const auto wh = ed->constrainer.windowFor (1.5f);
            CHECK (ed->getWidth() == wh.x && ed->getHeight() == wh.y,
                   "editor window follows the zoom step (capped to the screen)", ed->getWidth(), wh.x);
        }

        ed->zoomBox.setSelectedId (75, juce::sendNotificationSync);
        pump (2);
        CHECK (std::abs (proc.getEditorScale() - 0.75f) < 0.01f,
               "ZOOM 75% writes persisted zoom 0.75", proc.getEditorScale());

        // author a distinctive state: zoom 1.25, extra cable, param tweak
        ed->setScaleStep (1.25f);
        const int ringIdx = proc.sys.engine.indexOf (proc.sys.ring);
        const int vcfqIdx = proc.sys.engine.indexOf (proc.sys.vcfq);
        const bool cableAdded = proc.addCable (ringIdx, satk::RING::jOut, vcfqIdx, satk::VCFQ::jAgc);
        CHECK (cableAdded, "UI cable-add path accepts a new cable");
        auto* freqParam = proc.apvts.getParameter ("nto_0");
        freqParam->setValueNotifyingHost (0.777f);
        pump (2);

        juce::MemoryBlock state;
        proc.getStateInformation (state);

        SatkProcessor proc2;
        proc2.prepareToPlay (48000.0, 512);
        proc2.setStateInformation (state.getData(), (int) state.getSize());

        CHECK (std::abs (proc2.getEditorScale() - 1.25f) < 0.01f,
               "editor zoom survives get/setStateInformation", proc2.getEditorScale());

        auto cables2 = proc2.cableSnapshot();
        bool extraFound = false;
        for (auto& c : cables2)
            if (satk::Cable { ringIdx, satk::RING::jOut, vcfqIdx, satk::VCFQ::jAgc } == c)
                extraFound = true;
        CHECK (cables2.size() == 9 && extraFound,
               "cables survive the round-trip (8 defaults + 1 added)", (double) cables2.size());

        const float restored = proc2.apvts.getParameter ("nto_0")->getValue();
        CHECK (std::abs (restored - 0.777f) < 1e-4f,
               "params survive the round-trip (nto_0)", restored);

        // a fresh editor on the restored processor opens at the restored zoom + size
        std::unique_ptr<juce::AudioProcessorEditor> ed2b (proc2.createEditor());
        auto* ed2 = dynamic_cast<satkui::SatkEditor*> (ed2b.get());
        pump (2);
        CHECK (ed2 != nullptr && std::abs (ed2->getZoom() - 1.25f) < 0.01f,
               "fresh editor opens at the restored zoom", ed2 ? ed2->getZoom() : 0.0, 1.25);
    }

    // ---------------------------------------------------------------- U05 --
    GROUP ("U05 factory programs (phase 5 presets)");
    {
        CHECK (proc.getNumPrograms() == 7, "7 factory programs", proc.getNumPrograms());
        CHECK (proc.getProgramName (0) == "Default Voice" && proc.getProgramName (6).isNotEmpty(),
               "program names (0 = Default Voice)");
        proc.setCurrentProgram (4); // Ring Fold Drone
        pump (12, 30); // the editor polls the program at 5 Hz
        const auto& pr4 = satk::presets::all()[4];
        CHECK (proc.getCurrentProgram() == 4 && proc.cableSnapshot().size() == pr4.cables.size(),
               "setCurrentProgram applies the preset's full cable set", (double) proc.cableSnapshot().size(),
               (double) pr4.cables.size());
        // expected value comes from the preset data itself (survives re-trims)
        float want = -1.0f;
        for (const auto& c : pr4.ctls)
            if (juce::String (c.mod) == "vca1" && c.ctl == satk::VCA::cLevel) want = c.value;
        const float vca1Lvl = proc.apvts.getRawParameterValue ("vca1_0")->load();
        CHECK (want >= 0.0f && std::abs (vca1Lvl - want) < 1e-4f,
               "setCurrentProgram applies the preset's knob values", vca1Lvl, want);
        CHECK (ed->presetBox.getSelectedId() == 5, "editor PRESET menu follows the current program",
               ed->presetBox.getSelectedId());
        ed->presetBox.setSelectedId (1, juce::sendNotificationSync); // back to Default Voice via the menu
        pump (2);
        CHECK (proc.getCurrentProgram() == 0 && proc.cableSnapshot().size() == 8
               && std::abs (proc.apvts.getRawParameterValue ("vca1_0")->load() - 0.0f) < 1e-4f,
               "PRESET menu loads Default Voice (8 cables, defaults restored)", (double) proc.cableSnapshot().size());
    }

    // ---------------------------------------------------------------- U06 --
    GROUP ("U06 VCV Rack-style cable gestures");
    {
        auto& v = ed->view;
        auto& eng = proc.sys.engine;
        auto findJ = [&] (satk::Module* m, int jack) -> satkui::JackW*
        {
            for (auto* mc : v.mods) for (auto* j : mc->jacks) if (&j->mod == m && j->jack == jack) return j;
            return nullptr;
        };
        auto at = [] (satkui::JackW* j) { return j->localPointToGlobal (j->getLocalBounds().getCentre()).toFloat(); };
        const auto empty = v.localPointToGlobal (juce::Point<int> (4, 4)).toFloat(); // rail corner, no jack
        auto has = [&] (satk::Module* a, int ja, satk::Module* b, int jb)
        {
            const satk::Cable c { eng.indexOf (a), ja, eng.indexOf (b), jb };
            for (auto& x : proc.cableSnapshot()) if (x == c) return true;
            return false;
        };
        auto reset = [&] { proc.setCurrentProgram (0); pump (1); };
        auto drag = [&] (satkui::JackW* from, juce::Point<float> to, bool cmd)
        {
            v.jackDragStart (from, cmd ? juce::ModifierKeys (juce::ModifierKeys::commandModifier) : juce::ModifierKeys());
            v.jackDragMove (to);
            v.jackDragEnd (to);
        };
        auto* s = &proc.sys;
        auto* vca1In = findJ (s->vca1, satk::VCA::jIn);
        auto* vca2In = findJ (s->vca2, satk::VCA::jIn);
        auto* ntoSin = findJ (s->nto,  satk::NTO::jSine);
        auto* ntoVar = findJ (s->nto,  satk::NTO::jVar);
        auto* ringX  = findJ (s->ring, satk::RING::jX);

        reset();
        v.jackDragStart (vca1In, {});
        const size_t during = proc.cableSnapshot().size();
        v.jackDragEnd (empty);
        CHECK (during == 7 && proc.cableSnapshot().size() == 7 && ! has (s->vcfq, satk::VCFQ::jLp, s->vca1, satk::VCA::jIn),
               "drag an occupied input to empty panel removes its cable", (double) proc.cableSnapshot().size());

        reset(); drag (vca1In, at (vca2In), false);
        CHECK (proc.cableSnapshot().size() == 8 && has (s->vcfq, satk::VCFQ::jLp, s->vca2, satk::VCA::jIn)
               && ! has (s->vcfq, satk::VCFQ::jLp, s->vca1, satk::VCA::jIn),
               "drag an occupied input onto another input re-patches it");

        reset(); drag (vca1In, at (vca1In), false);
        CHECK (proc.cableSnapshot().size() == 8 && has (s->vcfq, satk::VCFQ::jLp, s->vca1, satk::VCA::jIn),
               "picking a cable up and dropping it back is a no-op");

        reset(); drag (vca1In, at (ntoSin), false); // input end onto an output: invalid -> restored
        CHECK (proc.cableSnapshot().size() == 8 && has (s->vcfq, satk::VCFQ::jLp, s->vca1, satk::VCA::jIn),
               "an invalid drop restores the picked-up cable");

        reset(); drag (ntoVar, at (ringX), false);
        CHECK (proc.cableSnapshot().size() == 9 && has (s->nto, satk::NTO::jVar, s->ring, satk::RING::jX)
               && has (s->nto, satk::NTO::jVar, s->vcm, satk::VCM::jMidIn1),
               "drag from an output always adds a new cable (fan-out)");

        reset(); drag (ntoVar, at (ntoSin), true);
        CHECK (proc.cableSnapshot().size() == 8 && has (s->nto, satk::NTO::jSine, s->vcm, satk::VCM::jMidIn1)
               && ! has (s->nto, satk::NTO::jVar, s->vcm, satk::VCM::jMidIn1),
               "Cmd-drag an occupied output moves its cable's output end");

        reset(); drag (vca1In, at (ntoSin), true);
        CHECK (proc.cableSnapshot().size() == 9 && has (s->nto, satk::NTO::jSine, s->vca1, satk::VCA::jIn)
               && has (s->vcfq, satk::VCFQ::jLp, s->vca1, satk::VCA::jIn),
               "Cmd-drag an occupied input stacks a new cable on it");

        reset();
        proc.addCable (eng.indexOf (s->nto), satk::NTO::jSine, eng.indexOf (s->vca1), satk::VCA::jIn); // newest
        drag (vca1In, empty, false);
        CHECK (! has (s->nto, satk::NTO::jSine, s->vca1, satk::VCA::jIn) && has (s->vcfq, satk::VCFQ::jLp, s->vca1, satk::VCA::jIn),
               "stacked cables come off most-recent-first");
        drag (vca1In, empty, false);
        CHECK (! has (s->vcfq, satk::VCFQ::jLp, s->vca1, satk::VCA::jIn) && proc.cableSnapshot().size() == 7,
               "... and the next drag removes the next one");
        reset();
    }

    // ---------------------------------------------------------------- U03 --
    GROUP ("U03 tooltips on every interactive widget + shared TooltipWindow");
    {
        WidgetCensus census;
        census.visit (ed);
        std::printf ("  widgets: %d knobs, %d jacks, %d toggles, %d pads, %d menus, %d text buttons\n",
                     census.knobs, census.jacks, census.toggles, census.pads,
                     census.menus, census.textButtons);
        for (auto& o : census.offenders) std::printf ("    offender: %s\n", o.toRawUTF8());

        CHECK (census.jacks == 113, "all 113 frozen jacks present as widgets", census.jacks);
        CHECK (census.pads == 16, "16 TKB touch pads present", census.pads);
        CHECK (census.knobs >= 100, "knob widgets present (incl. 64 TKB rows)", census.knobs);
        CHECK (census.toggles >= 6, "toggle widgets present", census.toggles);
        CHECK (census.menus >= 4, "menu/selector widgets present (LENGTH, MONITOR, ZOOM, PRESET)", census.menus);
        CHECK (census.textButtons >= 1, "CLEAR button present", census.textButtons);
        CHECK (census.badTooltips == 0,
               "every interactive widget has a tooltip >= 15 chars", census.badTooltips);
        CHECK (ed->tooltipWindow() != nullptr && ed->tooltipWindow()->getParentComponent() == ed,
               "shared TooltipWindow installed on the editor");
    }

    // ---------------------------------------------------------------- U04 --
    GROUP ("U04 headless editor snapshot smoke");
    {
        ed->setScaleStep (1.0f);
        pump (3);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        CHECK (img.isValid() && img.getWidth() >= W - 2 && img.getHeight() >= H + satkui::HEADER_H - 2,
               "createComponentSnapshot renders the full editor",
               img.getWidth(), img.getHeight());
        // not all cream: the snapshot must contain panel + header + jack pixels
        int distinct = 0;
        juce::SortedSet<int> seen;
        for (int y = 0; y < img.getHeight(); y += 37)
            for (int x = 0; x < img.getWidth(); x += 37)
                seen.add ((int) (img.getPixelAt (x, y).getARGB() & 0xffffff));
        distinct = seen.size();
        CHECK (distinct >= 8, "snapshot has real panel content (distinct colors)", distinct);
    }

    std::printf ("\n%d passed, %d failed\n", passed, failed);
    return failed;
}
