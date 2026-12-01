// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "DebugReport.h"

#include <algorithm>
#include <cmath>

#include "Animator.h"
#include "Macros.h"
#include "ParameterSpec.h"
#include "PatternLayout.h"
#include "ProjectInfo.h"
namespace ug::report
{
namespace
{
using juce::var;

// ---- HTML ------------------------------------------------------------------------------------------------------------------------------------
juce::String esc (const juce::String& text)
{
    return text.replace ("&", "&amp;").replace ("<", "&lt;").replace (">", "&gt;").replace ("\"", "&quot;").replace ("'", "&#39;");
}

juce::String text (const var& v)
{
    if (v.isBool())
        return static_cast<bool> (v) ? "yes" : "no";

    if (v.isDouble())
        return juce::String (static_cast<double> (v), 4).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");

    return v.toString();
}

juce::String badge (const juce::String& label, const char* kind) { return "<span class=\"badge " + juce::String (kind) + "\">" + esc (label) + "</span>"; }

juce::String bar (double value)
{
    return "<span class=\"bar\"><i style=\"width:" + juce::String (juce::jlimit (0.0, 1.0, value) * 100.0, 1) + "%\"></i></span>";
}

/** `<tr><th>key</th><td>value</td></tr>`; `value` is HTML. */
juce::String row (const juce::String& key, const juce::String& valueHtml)
{
    return "<tr><th>" + esc (key) + "</th><td>" + valueHtml + "</td></tr>\n";
}

juce::String kv (const var& object, std::initializer_list<std::pair<const char*, const char*>> keys)
{
    juce::String html = "<table class=\"kv\">\n";

    for (const auto& [key, label] : keys)
        html << row (label, esc (text (object[juce::Identifier (key)])));

    return html + "</table>\n";
}

juce::String heading (const char* id, const juce::String& title, const juce::String& note = {})
{
    return "<section id=\"" + juce::String (id) + "\">\n<h2>" + esc (title) + "</h2>\n" + (note.isNotEmpty() ? "<p class=\"note\">" + esc (note) + "</p>\n" : juce::String());
}

juce::String card (const juce::String& label, const juce::String& valueHtml, const juce::String& subHtml = {})
{
    return "<div class=\"card\"><div class=\"label\">" + esc (label) + "</div><div class=\"value\">" + valueHtml + "</div><div class=\"sub\">" + subHtml + "</div></div>\n";
}

const char* const kStyle = R"css(
:root{--bg:#1a1d24;--card:#242832;--line:#323846;--text:#eef1f6;--dim:#9aa3b5;--accent:#3ddc84;--soft:#c9f27a;--notice:#ff8a5c;--violet:#b48cff;--red:#ff5a5f;--cell:#2b303c}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:14px/1.45 "Segoe UI",system-ui,sans-serif}
main{max-width:1100px;margin:0 auto;padding:24px 20px 60px}
h1{margin:0;font-size:26px;letter-spacing:.5px}h1 b{color:var(--accent)}h1 small{color:var(--dim);font-weight:400;font-size:15px;margin-left:8px}
h2{margin:34px 0 10px;font-size:17px;color:var(--soft);border-bottom:1px solid var(--line);padding-bottom:6px}
h3{margin:18px 0 6px;font-size:14px;color:var(--accent)}
p.sub,p.note{color:var(--dim);margin:4px 0 10px}
nav{margin:14px 0 0;display:flex;flex-wrap:wrap;gap:6px 14px}nav a{color:var(--accent);text-decoration:none;font-size:13px}nav a:hover{text-decoration:underline}
.cards{display:grid;grid-template-columns:repeat(auto-fill,minmax(200px,1fr));gap:10px;margin-top:18px}
.card{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:10px 12px}
.card .label{color:var(--dim);font-size:11px;text-transform:uppercase;letter-spacing:.8px}.card .value{font-size:17px;font-weight:600;margin-top:2px;word-break:break-word}.card .sub{color:var(--dim);font-size:12px;min-height:16px}
table{border-collapse:collapse;width:100%;background:var(--card);border:1px solid var(--line);border-radius:8px;overflow:hidden}
th,td{padding:5px 10px;text-align:left;border-bottom:1px solid var(--line);vertical-align:top}
tr:last-child th,tr:last-child td{border-bottom:0}thead th{background:#2b303c;color:var(--dim);font-size:12px;text-transform:uppercase;letter-spacing:.6px}
table.kv th{width:230px;color:var(--dim);font-weight:400}table.params{table-layout:fixed}
td.num,th.num{text-align:right;font-variant-numeric:tabular-nums}
code,pre{font-family:Consolas,"Cascadia Mono",monospace;font-size:12.5px}
.badge{display:inline-block;padding:1px 8px;border-radius:10px;font-size:12px;font-weight:600;margin-left:6px;vertical-align:middle}
.badge.ok{background:#173a28;color:var(--accent)}.badge.warn{background:#4a2a1c;color:var(--notice)}.badge.bad{background:#4a1c1e;color:var(--red)}.badge.violet{background:#33274d;color:var(--violet)}.badge.dim{background:var(--cell);color:var(--dim)}
.bar{display:inline-block;width:110px;height:7px;background:var(--cell);border-radius:4px;vertical-align:middle;overflow:hidden}.bar i{display:block;height:100%;background:var(--accent)}
tr.changed td,tr.changed th{background:rgba(255,138,92,.10)}tr.changed .bar i{background:var(--notice)}
.mark{color:var(--notice);font-weight:700}
.grid{display:flex;gap:2px;margin:3px 0 12px;flex-wrap:wrap}.grid span{width:26px;height:22px;border-radius:4px;background:var(--cell);border:1px solid var(--line);font-size:10px;color:var(--dim);text-align:center;line-height:20px}
.grid span.on{background:var(--accent);color:#10131a;border-color:var(--accent)}.grid span.on.tie{border-bottom:4px solid var(--soft);line-height:16px}.grid span.beyond{opacity:.35}
td.heat{text-align:center;font-variant-numeric:tabular-nums}
details{margin-top:10px}summary{cursor:pointer;color:var(--accent)}pre{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:12px;overflow:auto;max-height:560px;white-space:pre-wrap;word-break:break-word}
footer{margin-top:40px;color:var(--dim);font-size:12px;border-top:1px solid var(--line);padding-top:12px}
@media print{body{background:#fff;color:#000}.card,table,pre{background:#fff;border-color:#bbb}h2{color:#000}.bar i{background:#555}details{display:block}}
)css";

juce::String parameterTable (const var& list, const juce::String& group, const juce::SortedSet<int>& changed)
{
    juce::String html = "<h3>" + esc (group) + "</h3>\n<table class=\"params\">\n<colgroup><col style=\"width:30%\"><col style=\"width:17%\"><col style=\"width:15%\"><col style=\"width:9%\"><col></colgroup>\n"
                        "<thead><tr><th>Setting</th><th class=\"num\">Value</th><th></th><th class=\"num\">0 to 1</th><th>Notes</th></tr></thead>\n<tbody>\n";
    bool any = false;

    for (const auto& p : *list.getArray())
    {
        if (p["group"].toString() != group)
            continue;

        any = true;
        const bool isChanged = changed.contains (static_cast<int> (p["index"]));
        juce::String notes;

        if (isChanged)
            notes << "<span class=\"mark\">differs from the preset</span> ";

        if (p.hasProperty ("macro"))
            notes << badge ("macro " + text (p["macro"]) + " moves it to " + p["effectiveText"].toString(), "violet");

        html << "<tr" << (isChanged ? " class=\"changed\"" : "") << "><th>" << esc (p["name"].toString()) << " <code>" << esc (p["id"].toString()) << "</code></th><td class=\"num\">"
             << esc (p["text"].toString()) << "</td><td>" << bar (static_cast<double> (p["value"])) << "</td><td class=\"num\">" << text (p["value"]) << "</td><td>" << notes << "</td></tr>\n";
    }

    return any ? html + "</tbody>\n</table>\n" : juce::String();
}

juce::String patternGrid (const var& pattern, int length)
{
    const auto steps = pattern["steps"].toString(), ties = pattern["ties"].toString();
    juce::String html = "<h3>Pattern " + text (pattern["number"]) + "  <span class=\"note\">" + text (pattern["stepsOn"]) + " steps on, " + text (pattern["tied"]) + " tied</span></h3>\n<div class=\"grid\">";

    for (int n = 0; n < steps.length(); ++n)
    {
        const bool on = steps[n] == '1', tie = on && ties[n] == '1';
        html << "<span class=\"" << (on ? "on" : "") << (tie ? " tie" : "") << (n >= length ? " beyond" : "") << "\">" << (n + 1) << "</span>";
    }

    return html + "</div>\n";
}

juce::String macroCell (double value)
{
    return "<td class=\"heat\" style=\"background:rgba(180,140,255," + juce::String (0.08 + 0.55 * juce::jlimit (0.0, 1.0, value), 2) + ")\">" + text (value) + "</td>";
}

// ---- the sections of the page: each makes its own part of the HTML, in the order toHtml puts them together ----
juce::String htmlTop (const juce::var& r)
{
    const auto& plugin = r["plugin"];
    const auto& system = r["system"];
    const auto& timing = r["timing"];
    const auto& preset = r["preset"];
    const auto& animatorSection = r["animator"];
    const auto& host = system["host"];
    const auto& audio = system["audio"];

    const bool modified = static_cast<bool> (preset["modified"]), loaded = static_cast<bool> (preset["loaded"]);
    const auto presetName = preset["name"].toString();

    juce::String h;
    h << "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
      << "<title>UltraGate report: " << esc (presetName) << " (" << esc (r["generatedAt"].toString()) << ")</title>\n<style>" << kStyle << "</style>\n</head>\n<body>\n<main>\n";

    h << "<h1><b>Ultra</b>Gate<small>" << esc (plugin["version"].toString()) << " debug report</small></h1>\n"
      << "<p class=\"sub\">Made " << esc (r["generatedAt"].toString()) << ". It describes this instance of the plug-in at that moment. It holds no license key, user name, computer name or file path "
         "(only the preset's place in the presets folder), so it can be shared.</p>\n";

    h << "<nav><a href=\"#preset\">Preset</a><a href=\"#settings\">Options</a><a href=\"#patterns\">Patterns</a><a href=\"#parameters\">Parameters</a><a href=\"#macros\">Macros</a>"
         "<a href=\"#morph\">Morph</a><a href=\"#animator\">Animator</a><a href=\"#library\">Library</a><a href=\"#undo\">Undo</a><a href=\"#system\">System</a><a href=\"#json\">JSON</a></nav>\n";

    // ---- the cards at the top ----
    const auto tempo = static_cast<bool> (timing["valid"]) ? text (timing["tempo"]) + " BPM  " + text (timing["numerator"]) + "/" + text (timing["denominator"]) : juce::String ("no block played yet");
    h << "<div class=\"cards\">\n"
      << card ("Preset", esc (presetName) + (modified ? badge ("modified", "warn") : (loaded ? badge ("as saved", "ok") : badge ("Init", "dim"))),
               loaded ? esc (preset["bank"].toString()) + (static_cast<bool> (preset["legacy"]) ? " " + badge ("original format", "warn") : juce::String()) : "no preset is loaded")
      << card ("Plug-in", esc (plugin["version"].toString()), esc (plugin["format"].toString() + ", " + plugin["build"].toString() + ", " + text (plugin["parameters"]) + " parameters"))
      << card ("Host", esc (host["description"].toString()), esc (static_cast<bool> (audio["ownTransport"]) ? "using its own transport" : "host transport"))
      << card ("Audio", esc (text (audio["sampleRate"]) + " Hz"), esc (text (audio["blockSize"]) + " samples a block"))
      << card ("Timing", esc (tempo), esc (static_cast<bool> (timing["playing"]) ? "playing, bar " + text (timing["bar"]) : juce::String ("stopped")))
      << card ("Animate", esc (static_cast<bool> (animatorSection["on"]) ? "animator on" : "animator off"),
               esc (static_cast<bool> (r["morph"]["enabled"]) ? "morph on, " + animatorSection["pathName"].toString() : juce::String ("morph off")))
      << "</div>\n";
    return h;
}

juce::String htmlPreset (const juce::var& r)
{
    const auto& preset = r["preset"];
    const bool modified = static_cast<bool> (preset["modified"]), loaded = static_cast<bool> (preset["loaded"]);
    const auto presetName = preset["name"].toString();

    juce::String h;
    h << heading ("preset", "Active preset") << "<table class=\"kv\">\n"
      << row ("Name", esc (presetName) + (modified ? badge ("modified", "warn") : juce::String()))
      << row ("Bank", esc (preset["bank"].toString())) << row ("Id", "<code>" + esc (preset["id"].toString()) + "</code>");

    if (static_cast<bool> (preset["fileFound"]))
    {
        const auto& meta = preset["metadata"];
        juce::String tags;
        for (const auto& tag : *meta["tags"].getArray())
            tags << badge (tag.toString(), "dim");

        h << row ("File", "<code>" + esc (preset["file"].toString()) + "</code>  <span class=\"note\">in the presets folder, number " + text (preset["positionInBank"]) + " of its bank</span>")
          << row ("Author", esc (meta["author"].toString())) << row ("Category", esc (meta["category"].toString())) << row ("Tags", tags)
          << row ("Description", esc (meta["description"].toString())) << row ("Created / modified", esc (meta["createdAt"].toString() + "  /  " + meta["modifiedAt"].toString()))
          << row ("File format", esc ("version " + text (preset["formatVersion"])));

        if (preset.hasProperty ("hostLimitNote"))
            h << row ("Host programs", badge (preset["hostLimitNote"].toString(), "warn"));
    }
    else if (loaded)
    {
        h << row ("File", badge ("the preset's file was not found", "bad"));
    }

    h << row ("Host program", esc (text (preset["program"]["hostProgram"]) + " of " + text (preset["program"]["hostPrograms"]) + " (program bank: " + preset["program"]["bank"].toString() + ")"))
      << "</table>\n";

    const auto& differences = *preset["differences"].getArray();
    h << "<h3>Compared with " << esc (preset["comparedWith"].toString()) << "</h3>\n";

    if (differences.isEmpty() && ! static_cast<bool> (preset["macroLayer"]["differs"]))
    {
        h << "<p>Nothing differs" << (loaded ? ": every setting is as the preset has it." : ": the settings are the defaults.") << "</p>\n";
    }
    else
    {
        h << "<p class=\"note\">" << differences.size() << " setting" << (differences.size() == 1 ? "" : "s") << " differ"
          << (static_cast<bool> (preset["macroLayer"]["differs"]) ? ", and the macro names, assignments, morph or animator settings differ too (" + text (preset["macroLayer"]["presetAssignments"])
                                                                      + " assignments in the preset, " + text (preset["macroLayer"]["currentAssignments"]) + " now)"
                                                                    : juce::String()) << ".</p>\n";

        if (! differences.isEmpty())
        {
            h << "<table>\n<thead><tr><th>Setting</th><th class=\"num\">Preset</th><th class=\"num\">Now</th></tr></thead>\n<tbody>\n";

            for (const auto& d : differences)
                h << "<tr><th>" << esc (d["name"].toString()) << " <code>" << esc (d["id"].toString()) << "</code></th><td class=\"num\">" << esc (d["presetText"].toString())
                  << "</td><td class=\"num\"><b>" << esc (d["currentText"].toString()) << "</b></td></tr>\n";

            h << "</tbody>\n</table>\n";
        }
    }
    h << "</section>\n";
    return h;
}

juce::String htmlOptions (const juce::var& r)
{
    juce::String h;
    const auto& options = r["options"];
    h << heading ("settings", "Options", "PER SESSION options belong to this instance and are saved with the session; PER USER options are the same in every instance on this computer.")
      << "<h3>Per session</h3>\n" << kv (options["session"], { { "smoothProgramChanges", "Smooth program changes" }, { "glideTimeMs", "Glide time (ms)" }, { "restartPatternOnChange", "Restart pattern on change" },
                                                                 { "keepMyPatterns", "Keep my patterns" }, { "oversampleDrive", "Oversample drive (2x)" }, { "softClipOutput", "Soft clip output" } })
      << "<h3>Per user</h3>\n" << kv (options["user"], { { "highContrast", "High contrast" }, { "beatDividers", "Beat dividers" }, { "timingPanelOpen", "Timing panel open" }, { "favourites", "Favourite presets" } })
      << "<h3>Meters</h3>\n" << kv (options["user"]["meters"], { { "peaks", "Peaks" }, { "releaseDbPerSecond", "Release (dB/s)" }, { "peakHoldMs", "Hold (ms)" }, { "vu", "VU" }, { "resolutionMs", "Resolution (ms)" },
                                                                 { "inertiaMs", "Inertia (ms)" }, { "scale", "Scale" }, { "targetLufs", "Target (LUFS)" }, { "toleranceLu", "Tolerance (LU)" },
                                                                 { "showMaximum", "Show maximum" }, { "showRange", "Show range" }, { "showHistogram", "Show curve" } })
      << "<h3>Standalone transport</h3>\n" << kv (options["user"]["standaloneTransport"], { { "tempo", "Tempo" }, { "numerator", "Beats per bar" }, { "denominator", "Beat note" }, { "tapTaps", "Taps averaged" } })
      << "<h3>Randomizer and generator</h3>\n" << kv (options["user"]["randomizer"], { { "modules", "Modules" }, { "changeTypes", "Change types" }, { "amount", "Amount" }, { "reach", "Reach" }, { "styles", "Styles" },
                                                                                    { "combine", "Combine" }, { "patterns", "Patterns" }, { "selectedPatternOnly", "Selected pattern only" },
                                                                                    { "density", "Density (-1: from the style)" }, { "accent", "Accent" }, { "ties", "Ties (-1: from the style)" },
                                                                                    { "euclidean", "Euclidean" }, { "learn", "Learn from my library" } })
      << "<h3>Mutate and GENERATE BANK</h3>\n" << kv (options["user"]["generator"], { { "mode", "Mode" }, { "method", "Mutate method" }, { "scope", "Mutate scope" }, { "generateBankPrefix", "GENERATE BANK prefix" }, { "generateBankCount", "GENERATE BANK count" } })
      << "<h3>Window</h3>\n" << kv (options["editor"], { { "width", "Width (0: never set)" }, { "height", "Height" } })
      << "</section>\n";
    return h;
}

juce::String htmlPatterns (const juce::var& r)
{
    juce::String h;
    const auto& timing = r["timing"];
    const auto& patterns = r["patterns"];
    h << heading ("patterns", "Patterns and timing") << kv (patterns, { { "selected", "Selected pattern" }, { "mode", "Pattern mode" }, { "midiSwitching", "MIDI pattern switching" }, { "autoSwitching", "Automatic switching" },
                                                                       { "stepSize", "Step size" }, { "stepFeel", "Step feel" }, { "lengthMode", "Length mode" }, { "freeLength", "FREE length (steps)" }, { "barFit", "Bar fit" } })
      << "<h3>Now</h3>\n" << kv (timing["layout"], { { "steps", "Steps in the pattern" }, { "stepQuarters", "Step length (quarter notes)" }, { "cycleQuarters", "What repeats (quarter notes)" }, { "followsBar", "Length follows the bar (AUTO)" },
                                                      { "exactFit", "Steps fill the cycle exactly" }, { "lastStepShortened", "Last step shortened" }, { "remainder", "Silent remainder" }, { "capped", "Capped at 32 steps" } })
      << "<h3>Playing</h3>\n" << kv (timing, { { "currentStep", "Step playing" }, { "livePattern", "Pattern playing" }, { "positionJumps", "Position jumps seen" } })
      << "<p class=\"note\">Filled cells are steps; a pale underline is a tie; faded cells are past the pattern's length.</p>\n";

    const int length = static_cast<int> (timing["layout"]["steps"]);
    for (const auto& pattern : *patterns["patterns"].getArray())
        h << patternGrid (pattern, length);
    h << "</section>\n";
    return h;
}

juce::String htmlParameters (const juce::var& r)
{
    juce::SortedSet<int> changed;
    for (const auto& d : *r["preset"]["differences"].getArray())
        changed.add (static_cast<int> (d["index"]));

    juce::String h;
    h << heading ("parameters", "Parameters", "Every setting with the value it has now (0 to 1 is what the host and the preset file hold). Rows with a coral background differ from the preset; a violet note says a macro is moving the control.");
    for (const auto& group : *r["parameterGroups"].getArray())
        h << parameterTable (r["parameters"], group.toString(), changed);
    h << "<p class=\"note\">The pattern cells (" << (kNumPatterns * kPatternBlock) << ") are shown above; the unused legacy pattern parameters and the reserved ones are in the JSON's rawValues only.</p>\n</section>\n";
        return h;
    }

    juce::String htmlMacros (const juce::var& r)
    {
        juce::String h;
    const auto& macrosSection = r["macros"];
    h << heading ("macros", "Macros", "The dial is the macro's own parameter; the value is what the controls follow (the morph's blend when the morph drives it).")
      << "<table>\n<thead><tr><th>#</th><th>Name</th><th class=\"num\">Dial</th><th class=\"num\">Value</th><th>Driven by the morph</th><th class=\"num\">Controls</th></tr></thead>\n<tbody>\n";

    for (const auto& m : *macrosSection["macros"].getArray())
        h << "<tr><td>" << text (m["number"]) << "</td><th>" << esc (m["name"].toString()) << "</th><td class=\"num\">" << text (m["dial"]) << "</td><td class=\"num\">" << text (m["value"]) << "</td><td>"
          << (static_cast<bool> (m["drivenByMorph"]) ? badge ("morph", "violet") : juce::String ("no")) << "</td><td class=\"num\">" << text (m["controls"]) << "</td></tr>\n";

    h << "</tbody>\n</table>\n<h3>Assignments</h3>\n";

    if (macrosSection["assignments"].getArray()->isEmpty())
    {
        h << "<p>No control is assigned to a macro.</p>\n";
    }
    else
    {
        h << "<table>\n<thead><tr><th>Control</th><th>Macro</th><th class=\"num\">Range</th><th class=\"num\">Set to</th><th class=\"num\">Now</th></tr></thead>\n<tbody>\n";

        for (const auto& a : *macrosSection["assignments"].getArray())
            h << "<tr><th>" << esc (a["name"].toString()) << " <code>" << esc (a["param"].toString()) << "</code></th><td>" << text (a["macro"]) << " " << esc (a["macroName"].toString())
              << "</td><td class=\"num\">" << juce::String (static_cast<double> (a["amount"]) * 100.0, 0) << " %</td><td class=\"num\">" << esc (a["storedText"].toString())
              << "</td><td class=\"num\"><b>" << esc (a["effectiveText"].toString()) << "</b></td></tr>\n";

        h << "</tbody>\n</table>\n";
    }
    h << "</section>\n";
    return h;
}

juce::String htmlMorph (const juce::var& r)
{
    juce::String h;
    const auto& macrosSection = r["macros"];
    const auto& morphSection = r["morph"];
    h << heading ("morph", "Morph pad") << "<p>" << (static_cast<bool> (morphSection["enabled"]) ? badge ("on", "ok") : badge ("off", "dim"))
      << " The puck is at X " << text (morphSection["puck"]["x"]) << ", Y " << text (morphSection["puck"]["y"]) << " (the parameters Morph X and Y: " << text (morphSection["puckParameters"]["x"]) << ", "
      << text (morphSection["puckParameters"]["y"]) << "; the animator moves it while it is on).</p>\n"
      << "<table>\n<thead><tr><th>Macro</th><th class=\"num\">1 top left</th><th class=\"num\">2 top right</th><th class=\"num\">3 bottom left</th><th class=\"num\">4 bottom right</th><th>Driven</th></tr></thead>\n<tbody>\n";

    const auto& snapshots = *morphSection["snapshots"].getArray();
    const auto& driven = *morphSection["macrosDriven"].getArray();

    for (int m = 0; m < kNumMacros; ++m)
    {
        h << "<tr><th>" << (m + 1) << " " << esc ((*macrosSection["macros"].getArray())[m]["name"].toString()) << "</th>";

        for (int c = 0; c < kNumCorners; ++c)
            h << macroCell (static_cast<double> ((*snapshots[c].getArray())[m]));

        h << "<td>" << (static_cast<bool> (driven[m]) ? "yes" : "no") << "</td></tr>\n";
    }

    h << "<tr><th>Weight at the puck</th>";
    for (const auto& w : *morphSection["weights"].getArray())
        h << "<td class=\"heat\">" << juce::String (static_cast<double> (w) * 100.0, 0) << " %</td>";
    h << "<td></td></tr>\n</tbody>\n</table>\n</section>\n";
    return h;
}

juce::String htmlAnimator (const juce::var& r)
{
    juce::String h;
    const auto& animatorSection = r["animator"];
    h << heading ("animator", "Animator")
      << "<table class=\"kv\">\n" << row ("State", static_cast<bool> (animatorSection["on"]) ? badge ("on", "ok") : badge ("off", "dim"))
      << row ("Path", esc (text (animatorSection["path"]) + " " + animatorSection["pathName"].toString() + (static_cast<bool> (animatorSection["reverse"]) ? " (reversed)" : "")))
      << row ("A trip takes", esc (animatorSection["trip"].toString() + (static_cast<bool> (animatorSection["sync"]) ? "  (synced to the bar)" : "  (free)"))) << row ("Mode", esc (animatorSection["mode"].toString()))
      << row ("Where it is on the path", esc (text (animatorSection["phase"]))) << row ("Puck", esc ("X " + text (animatorSection["puck"]["x"]) + ", Y " + text (animatorSection["puck"]["y"]))) << "</table>\n"
      << "<h3>Shape</h3>\n" << kv (animatorSection["shape"], { { "size", "Size" }, { "stretch", "Stretch" }, { "rotate", "Rotate (degrees)" }, { "moveX", "Move X" }, { "moveY", "Move Y" },
                                                              { "start", "Start" }, { "flip", "Flipped" }, { "locked", "Locked" } })
      << "</section>\n";
    return h;
}

juce::String htmlLibrary (const juce::var& r)
{
    juce::String h;
    const auto& library = r["library"];
    h << heading ("library", "Preset library", "The presets folder is " + library["folder"].toString() + ".")
      << "<table>\n<thead><tr><th>Bank</th><th class=\"num\">Presets</th><th class=\"num\">Original format</th></tr></thead>\n<tbody>\n";

    for (const auto& b : *library["banks"].getArray())
        h << "<tr><th>" << esc (b["name"].toString()) << "</th><td class=\"num\">" << text (b["presets"]) << "</td><td class=\"num\">" << text (b["originalFormat"]) << "</td></tr>\n";

    h << "</tbody>\n</table>\n<p class=\"note\">" << text (library["bankCount"]) << " banks, " << text (library["presetCount"]) << " presets.</p>\n</section>\n";
       return h;
}

juce::String htmlUndo (const juce::var& r)
{
       juce::String h;
    const auto& undo = r["undo"];
    h << heading ("undo", "Undo history") << "<p>" << text (undo["undoSteps"]) << (static_cast<int> (undo["undoSteps"]) == 1 ? " step" : " steps") << " to undo, " << text (undo["redoSteps"]) << " to redo. Newest first:</p>\n";

    if (undo["recent"].getArray()->isEmpty())
    {
        h << "<p class=\"note\">Nothing has been done yet.</p>\n";
    }
    else
    {
        h << "<ol>\n";
        for (const auto& name : *undo["recent"].getArray())
            h << "<li>" << esc (name.toString()) << "</li>\n";
        h << "</ol>\n";
    }
    h << "</section>\n";
    return h;
}

juce::String htmlSystem (const juce::var& r)
{
    juce::String h;
    const auto& plugin = r["plugin"];
    const auto& system = r["system"];
    const auto& host = system["host"];
    const auto& audio = system["audio"];
    h << heading ("system", "Plug-in, system and host") << "<table class=\"kv\">\n"
      << row ("Plug-in", esc ("UltraGate " + plugin["version"].toString() + ", " + plugin["format"].toString() + ", " + plugin["build"].toString() + " build"))
      << row ("Parameters", esc (text (plugin["parameters"]) + " (preset file format " + text (plugin["presetFormat"]) + ")"))
      << row ("License check", esc (static_cast<bool> (plugin["license"]["checkCompiledIn"]) ? (static_cast<bool> (plugin["license"]["activated"]) ? "built in, activated" : "built in, NOT activated (audio passes through)") : "not built in"))
      << row ("Host", esc (host["description"].toString())) << row ("Sample rate / block", esc (text (audio["sampleRate"]) + " Hz, " + text (audio["blockSize"]) + " samples"))
      << row ("Channels", esc (text (audio["inputChannels"]) + " in, " + text (audio["outputChannels"]) + " out"))
      << row ("Operating system", esc (system["os"].toString() + (static_cast<bool> (system["os64Bit"]) ? " (64-bit)" : ""))) << row ("Processor", esc (system["cpu"].toString() + ", " + text (system["cores"]) + " cores"))
      << row ("Memory", esc (text (system["memoryMB"]) + " MB")) << row ("Language", esc (system["language"].toString())) << row ("JUCE", esc (system["juce"].toString())) << "</table>\n</section>\n";
    return h;
}

juce::String htmlJsonAndFooter (const juce::var& r, const juce::String& jsonText)
{
    juce::String h;
    const auto& plugin = r["plugin"];
    h << heading ("json", "The same data as JSON") << "<details>\n<summary>Show the JSON (" << jsonText.length() << " characters)</summary>\n<pre>" << esc (jsonText) << "</pre>\n</details>\n</section>\n";

    h << "<footer>UltraGate " << esc (plugin["version"].toString()) << " debug report, format " << kReportVersion << ". Made by SETTINGS, HELP, SAVE DEBUG REPORT; the JSON file next to this page holds the same data. To report a problem, attach both files to an issue at " << esc (project::kIssuesUrl) << ".</footer>\n</main>\n</body>\n</html>\n";
    return h;
}
} // namespace

juce::String toHtml (const juce::var& r, const juce::String& jsonText)
{
    return htmlTop (r) + htmlPreset (r) + htmlOptions (r) + htmlPatterns (r) + htmlParameters (r) + htmlMacros (r) + htmlMorph (r) + htmlAnimator (r)
         + htmlLibrary (r) + htmlUndo (r) + htmlSystem (r) + htmlJsonAndFooter (r, jsonText);
}
} // namespace ug::report
