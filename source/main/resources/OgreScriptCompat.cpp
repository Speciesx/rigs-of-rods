/*
    This source file is part of Rigs of Rods
    Copyright 2005-2012 Pierre-Michel Ricordel
    Copyright 2007-2012 Thomas Fischer
    Copyright 2013-2026 Petr Ohlidal

    For more information, see http://www.rigsofrods.org/

    Rigs of Rods is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 3, as
    published by the Free Software Foundation.

    Rigs of Rods is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Rigs of Rods. If not, see <http://www.gnu.org/licenses/>.
*/

/// @file OgreScriptCompat.cpp
/// @author Rafael Galvan, 2026 (from Zentro's ogre_14_RTSS_2026 branch, commit 1504ff768)

#include "OgreScriptCompat.h"

using namespace RoR;

bool RoR::ApplyOgre111ScriptCompat(std::string& text, std::vector<std::string>& messages)
{
    // One pass over the characters, with the states taken from Ogre::ScriptLexer::_tokensize()
    // (same logic in 14.5, quirks included), so that what counts as a bracket, comment, or quote
    // here is exactly what counts there.
    // Braces count only outside comments and quotes (READY/WORD states): '{' +1, '}' -1. A '}' at depth 0 is replaced by a
    // space and logged; length and line numbers stay same, so OGRE's own logs still point to the right line
    // -----------------------------------------------------------------------------------------
    enum class State { READY, COMMENT, MULTICOMMENT, WORD, QUOTE, POSSIBLECOMMENT };

    State state = State::READY;
    char c = 0, lastc = 0;
    int line = 1;
    int brace_layer = 0;
    bool modified = false;

    for (size_t i = 0; i < text.size(); i++)
    {
        lastc = c;
        c = text[i];

        if (state == State::READY || state == State::WORD)
        {
            if (c == '{')
            {
                brace_layer++;
            }
            else if (c == '}')
            {
                if (brace_layer == 0)
                {
                    text[i] = c = ' ';
                    modified = true;
                    messages.push_back("line " + std::to_string(line) + ": '}' without matching '{' ignored");
                }
                else
                {
                    brace_layer--;
                }
            }
        }

        const bool newline = (c == '\n' || c == '\r');
        const bool space = (c == ' ' || c == '\t');

        switch (state)
        {
        case State::READY:
            if (c == '/' && lastc == '/')
                state = State::COMMENT;
            else if (c == '*' && lastc == '/')
                state = State::MULTICOMMENT;
            else if (c == '"')
                state = State::QUOTE;
            else if (!newline && !space)
                state = (c == '/') ? State::POSSIBLECOMMENT : State::WORD;
            break;

        case State::COMMENT:
            if (newline)
                state = State::READY;
            break;

        case State::MULTICOMMENT:
            if (c == '/' && lastc == '*')
                state = State::READY;
            break;

        case State::POSSIBLECOMMENT:
            if (c == '/' && lastc == '/')
            {
                state = State::COMMENT;
                break;
            }
            else if (c == '*' && lastc == '/')
            {
                state = State::MULTICOMMENT;
                break;
            }
            state = State::WORD;
            // fall through
        case State::WORD:
            if (newline || space || c == '{' || c == '}' || c == ':')
                state = State::READY;
            break;

        case State::QUOTE:
            if (c == '"' && lastc != '\\')
                state = State::READY;
            break;
        }

        if (c == '\r' || (c == '\n' && lastc != '\r'))
            line++;
    }
    return modified;
}
