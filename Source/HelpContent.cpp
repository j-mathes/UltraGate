// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "HelpContent.h"

namespace ug::help
{
namespace
{
/** "12. words" gives the number and the words. */
bool numberedStep (const juce::String& text, int& number, juce::String& words)
{
    int digits = 0;
    while (digits < text.length() && text[digits] >= '0' && text[digits] <= '9')
        ++digits;

    if (digits == 0 || ! text.substring (digits).startsWith (". "))
        return false;

    number = text.substring (0, digits).getIntValue();
    words = text.substring (digits + 2).trim();
    return true;
}
} // namespace

std::vector<Block> parse (const juce::String& markup)
{
    std::vector<Block> blocks;
    juce::String paragraph;
    bool afterTipLine = false;

    const auto flush = [&]
    {
        if (paragraph.isNotEmpty())
            blocks.push_back ({ Block::Type::paragraph, paragraph, 0 });

        paragraph = {};
    };

    for (const auto& raw : juce::StringArray::fromLines (markup))
    {
        const auto line = raw.trimEnd();
        const auto text = line.trimStart();

        if (text.isEmpty())
        {
            flush();
            afterTipLine = false;
            continue;
        }

        // an indented line carries on the bullet, numbered step or tip before it
        if (line.startsWith ("  ") && paragraph.isEmpty() && ! blocks.empty()
            && blocks.back().type != Block::Type::paragraph && blocks.back().type != Block::Type::heading)
        {
            blocks.back().text << " " << text;
            continue;
        }

        int number = 0;
        juce::String words;

        if (text.startsWith ("![") && text.contains ("](") && text.endsWithChar (')'))
        {
            flush();
            const int split = text.indexOf ("](");
            Block picture;
            picture.type = Block::Type::image;
            picture.text = text.substring (2, split).trim();
            picture.image = text.substring (split + 2, text.length() - 1).trim();
            blocks.push_back (picture);
            afterTipLine = false;
            continue;
        }

        if (text.startsWith ("> "))
        {
            flush();

            if (afterTipLine && ! blocks.empty() && blocks.back().type == Block::Type::tip)
                blocks.back().text << " " << text.substring (2).trim();
            else
                blocks.push_back ({ Block::Type::tip, text.substring (2).trim(), 0 });

            afterTipLine = true;
            continue;
        }

        afterTipLine = false;

        if (text.startsWith ("## "))
        {
            flush();
            blocks.push_back ({ Block::Type::heading, text.substring (3).trim(), 0 });
        }
        else if (text.startsWith ("- "))
        {
            flush();
            blocks.push_back ({ Block::Type::bullet, text.substring (2).trim(), 0 });
        }
        else if (numberedStep (text, number, words))
        {
            flush();
            blocks.push_back ({ Block::Type::numbered, words, number });
        }
        else
        {
            paragraph << (paragraph.isEmpty() ? "" : " ") << text;
        }
    }

    flush();
    return blocks;
}

juce::String plain (const juce::String& markedUp)
{
    return markedUp.replace ("**", "").replace ("`", "");
}

juce::String plain (const Page& page)
{
    juce::String text = page.title;

    for (const auto& block : page.blocks)
        text << "\n" << (block.type == Block::Type::image ? "[picture] " : juce::String()) << plain (block.text);

    return text;
}

namespace
{
Document build (const juce::String& name, const std::vector<detail::RawPage>& raw)
{
    Document doc;
    doc.name = name;

    for (const auto& r : raw)
        doc.pages.push_back ({ r.id, r.section, r.title, parse (juce::String::fromUTF8 (r.body)) });

    return doc;
}
} // namespace

const Document& document (Kind kind)
{
    static const Document guide = build ("GUIDE", detail::guidePages());
    static const Document tutorial = build ("TUTORIAL", detail::tutorialPages());
    return kind == Kind::guide ? guide : tutorial;
}

int findPage (Kind kind, const juce::String& id)
{
    const auto& pages = document (kind).pages;

    for (size_t i = 0; i < pages.size(); ++i)
        if (pages[i].id == id)
            return static_cast<int> (i);

    return -1;
}
} // namespace ug::help
