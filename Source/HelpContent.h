// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace ug::help
{
/** The in-app help: two paged documents, the GUIDE (what everything is for, in the order you meet it) and the TUTORIAL (lessons to follow with the plug-in open). The
    text is plain data (HelpGuide.cpp, HelpTutorial.cpp) written in a tiny markup, so a page can be changed without touching the viewer (HelpViewer.h):

        a line of text           a paragraph (lines that follow one another are one paragraph; a blank line ends it)
        ## Words                 a sub-heading
        - Words                  a bullet (a line that starts with two spaces carries on the bullet)
        1. Words                 a numbered step (the number is kept)
        > Words                  a tip, drawn in a box
        ![Words](name)           a picture (name is a file in resources/help, see HelpImages.h) with a caption under it, on a line of its own
        **Words**                bold, inside any of the above (names of controls are written in bold)
        `Words`                  code: a file name or a text to type

    TUTORIAL.md stays the long reference; this is the short, friendly route through the plug-in. */
enum class Kind { guide = 0, tutorial = 1 };

struct Block
{
    enum class Type { paragraph, heading, bullet, numbered, tip, image };

    Type type = Type::paragraph;
    juce::String text;   // with the ** markers still in it (the caption of a picture)
    int number = 0;      // numbered steps only
    juce::String image;  // pictures only: the name
};

struct Page
{
    juce::String id;        // the topic: what a control's help link and F1 name (guide pages), or "lesson-..." (tutorial)
    juce::String section;   // the heading the page is listed under in the contents
    juce::String title;
    std::vector<Block> blocks;
};

struct Document
{
    juce::String name;
    std::vector<Page> pages;
};

/** The two documents (built once). */
const Document& document (Kind kind);

/** The index of the page with this id, or -1. */
int findPage (Kind kind, const juce::String& id);

/** Markup to blocks. */
std::vector<Block> parse (const juce::String& markup);

/** The text of a block or a page without the ** markers, for the tests and for screen readers. */
juce::String plain (const juce::String& markedUp);
juce::String plain (const Page& page);

namespace detail
{
struct RawPage
{
    const char* id;
    const char* section;
    const char* title;
    const char* body;
};

std::vector<RawPage> guidePages();
std::vector<RawPage> tutorialPages();
} // namespace detail
} // namespace ug::help
