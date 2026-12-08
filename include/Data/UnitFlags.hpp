/*
 * Copyright (C) 2026 Arno Saxena
 *
 * Atlantis Majordomo
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * File: UnitFlags.hpp
 */

#pragma once

// Storage for unit flags, initialized from visible report information.
struct UnitFlags
{
  enum class Reveal
  {
    Unset,      // State not yet known.
    NoArgument, // Revelation is off.
    Unit,
    Faction,
  };

  enum class Spoils
  {
    Unset,
    None,
    Walk,
    Ride,
    Fly,
    Swim,
    Sail,
    All, // SPOILS without an argument also selects All.
  };

  enum class Consume
  {
    Unset,      // State not yet known.
    NoArgument, // Food consumption is off.
    Unit,
    Faction,
  };

  bool avoid { false };
  bool behind { false };
  bool guard { false };
  bool hold { false };
  bool noaid { false };
  bool nocross { false };
  bool share { false };
  Reveal reveal { Reveal::Unset };
  Spoils spoils { Spoils::Unset };
  Consume consume { Consume::Unset };
};
