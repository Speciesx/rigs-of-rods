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

/// @file OgreScriptCompat.h
/// @author Rafael Galvan, 2026 (adapted for the OGRE 14 SkyX/Hydrax branch)
/// @brief Compatibility for OGRE scripts (materials, particles, overlays...) written for OGRE 1.x.
/// See https://github.com/CuriousMike56/rigs-of-rods-ogre14/pull/1#issuecomment-5841428761

#pragma once

#include <string>
#include <vector>

namespace RoR {

/// Old OGRE versions ignored a '}' without matching '{' (common in mod material scripts);
/// OGRE 14's ScriptLexer stops reading the script there, so everything after it is lost.
/// Replaces such stray '}' (outside comments and quotes) with a space - length and line numbers stay the same.
/// @param text Modified only if something needed it.
/// @param messages What was repaired, with line numbers, for the log.
/// @return true if `text` was modified.
bool ApplyOgre111ScriptCompat(std::string& text, std::vector<std::string>& messages);

} // namespace RoR
