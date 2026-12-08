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
 * File: StringUtils.cpp
 */
 
#include "Function/StringUtils.hpp"

#include "Data/Faction.hpp"
#include "Data/UnitFlags.hpp"

#include <algorithm>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <cwctype>
namespace StringUtils
{
    std::wstring trimBom(std::wstring value)
    {
        if (!value.empty() && value.front() == 0xFEFF)
            value.erase(value.begin());
        return value;
    }

    std::wstring trimWhitespace(const std::wstring& value)
    {
        const auto isNotSpace = [](wchar_t c) {
            return !std::iswspace(c);
        };

        auto first = std::find_if(value.begin(), value.end(), isNotSpace);
        if (first == value.end())
            return L"";

        auto last = std::find_if(value.rbegin(), value.rend(), isNotSpace).base();

        return std::wstring(first, last);
    }

    std::wstring trimSpaceTabOrCR(const std::wstring& value)
    {
        const size_t firstNonWhitespace = value.find_first_not_of(L" \t\r");
        const size_t lastNonWhitespace = value.find_last_not_of(L" \t\r");
        if (firstNonWhitespace == std::wstring::npos)
        {
            return L"";
        }

        return value.substr(firstNonWhitespace, lastNonWhitespace - firstNonWhitespace + 1);
    }

    std::vector<std::wstring> splitByComma(const std::wstring& text)
    {
        std::vector<std::wstring> parts;
        std::wstring current;

        for (wchar_t ch : text)
        {
            if (ch == L',')
            {
                std::wstring part = trimWhitespace(current);
                if (!part.empty())
                    parts.push_back(std::move(part));
                current.clear();
            }
            else
            {
                current.push_back(ch);
            }
        }

        std::wstring tail = trimWhitespace(current);
        if (!tail.empty())
            parts.push_back(std::move(tail));

        return parts;
    }

    std::wstring joinLines(const std::vector<std::wstring>& lines, const std::wstring& separator)
    {
        std::wstring text;
        for (std::size_t index = 0; index < lines.size(); ++index)
        {
            if (index != 0)
                text += separator;
            text += lines[index];
        }
        return text;
    }

    std::vector<UnitFlagDisplayEntry> getUnitFlagDisplayEntries(const UnitFlags& flags,
                                                                const UnitFlags& reportedFlags)
    {
        std::vector<UnitFlagDisplayEntry> entries;
        const auto appendBoolean = [&entries](const wchar_t* text, bool current, bool reported)
        {
            if (current || reported)
            {
                entries.push_back({ text, current != reported, !current && reported });
            }
        };
        appendBoolean(L"on guard", flags.guard, reportedFlags.guard);
        appendBoolean(L"avoiding", flags.avoid, reportedFlags.avoid);
        appendBoolean(L"behind", flags.behind, reportedFlags.behind);
        appendBoolean(L"holding", flags.hold, reportedFlags.hold);
        appendBoolean(L"receiving no aid", flags.noaid, reportedFlags.noaid);
        appendBoolean(L"won't cross water", flags.nocross, reportedFlags.nocross);
        appendBoolean(L"sharing", flags.share, reportedFlags.share);
        switch (flags.reveal)
        {
        case UnitFlags::Reveal::Unit:
            entries.push_back({ L"revealing unit", flags.reveal != reportedFlags.reveal });
            break;
        case UnitFlags::Reveal::Faction:
            entries.push_back({ L"revealing faction", flags.reveal != reportedFlags.reveal });
            break;
        default: break;
        }
        switch (flags.consume)
        {
        case UnitFlags::Consume::Unit:
            entries.push_back({ L"consuming unit's food", flags.consume != reportedFlags.consume });
            break;
        case UnitFlags::Consume::Faction:
            entries.push_back({ L"consuming faction's food", flags.consume != reportedFlags.consume });
            break;
        default: break;
        }
        switch (flags.spoils)
        {
        case UnitFlags::Spoils::None:
            entries.push_back({ L"weightless battle spoils", flags.spoils != reportedFlags.spoils });
            break;
        case UnitFlags::Spoils::Walk:
            entries.push_back({ L"walking battle spoils", flags.spoils != reportedFlags.spoils });
            break;
        case UnitFlags::Spoils::Ride:
            entries.push_back({ L"riding battle spoils", flags.spoils != reportedFlags.spoils });
            break;
        case UnitFlags::Spoils::Fly:
            entries.push_back({ L"flying battle spoils", flags.spoils != reportedFlags.spoils });
            break;
        case UnitFlags::Spoils::Swim:
            entries.push_back({ L"swimming battle spoils", flags.spoils != reportedFlags.spoils });
            break;
        case UnitFlags::Spoils::Sail:
            entries.push_back({ L"sailing battle spoils", flags.spoils != reportedFlags.spoils });
            break;
        default: break;
        }
        return entries;
    }

    std::wstring formatUnitFlags(const UnitFlags& flags)
    {
        std::vector<std::wstring> values;
        for (const UnitFlagDisplayEntry& entry : getUnitFlagDisplayEntries(flags, flags))
        {
            values.push_back(entry.text);
        }
        return joinLines(values, L", ");
    }

    std::wstring toLower(std::wstring value)
    {
        for (auto& ch : value)
        {
            ch = static_cast<wchar_t>(std::towlower(ch));
        }
        return value;
    }

    std::vector<std::wstring> splitLines(const std::wstring& text)
    {
        std::vector<std::wstring> lines;
        std::wstringstream stream(text);
        std::wstring line;
        while (std::getline(stream, line))
        {
            if (!line.empty() && line.back() == L'\r')
            {
                line.pop_back();
            }

            const std::size_t first = line.find_first_not_of(L" \t");
            if (first == std::wstring::npos)
            {
                continue;
            }

            const std::size_t last = line.find_last_not_of(L" \t");
            lines.push_back(line.substr(first, last - first + 1));
        }
        return lines;
    }

    std::wstring toUpper(std::wstring value)
    {
        for (auto& ch : value)
        {
            ch = static_cast<wchar_t>(std::towupper(ch));
        }
        return value;
    }

    std::wstring normalizeToken(std::wstring value)
    {
        value = trimWhitespace(std::move(value));
        while (!value.empty() && !std::iswalnum(static_cast<wint_t>(value.front())))
        {
            value.erase(value.begin());
        }
        while (!value.empty() && !std::iswalnum(static_cast<wint_t>(value.back())))
        {
            value.pop_back();
        }
        return toUpper(std::move(value));
    }

    std::wstring formatFactionListLabel(const Faction& faction)
    {
        std::wstring label;
        if (faction.isMainFaction())
        {
            label = L"* ";
        }

        if (!faction.getName().empty())
        {
            label += faction.getName() + L" (" + std::to_wstring(faction.getFactionNumber()) + L")";
        }
        else
        {
            label += std::to_wstring(faction.getFactionNumber());
        }

        return label;
    }

    int parseIntSafe(const std::wstring& text)
    {
        try
        {
            return std::stoi(trimWhitespace(text));
        }
        catch (...)
        {
            return 0;
        }
    }

    bool tryParseLeadingInteger(const std::wstring& text, long long& value)
    {
        const std::wstring trimmed = trimWhitespace(text);
        if (trimmed.empty())
        {
            return false;
        }

        std::size_t startIndex = 0;
        while (startIndex < trimmed.size() && !std::iswdigit(static_cast<wint_t>(trimmed[startIndex]))
               && trimmed[startIndex] != L'+' && trimmed[startIndex] != L'-')
        {
            ++startIndex;
        }
        if (startIndex >= trimmed.size())
        {
            return false;
        }

        std::size_t parsedLength = 0;
        try
        {
            value = std::stoll(trimmed.substr(startIndex), &parsedLength);
        }
        catch (...)
        {
            return false;
        }

        return parsedLength > 0;
    }

    std::wstring formatRgbColor(const std::array<int, 3>& rgb)
    {
        return std::to_wstring(rgb[0]) + L", " + std::to_wstring(rgb[1]) + L", " + std::to_wstring(rgb[2]);
    }

    bool tryParseRgbColor(const std::wstring& text, std::array<int, 3>& rgb)
    {
        const std::vector<std::wstring> tokens = splitByComma(text);
        if (tokens.size() != 3)
        {
            return false;
        }

        for (std::size_t index = 0; index < rgb.size(); ++index)
        {
            try
            {
                const int value = std::stoi(tokens[index]);
                if (value < 0 || value > 255)
                {
                    return false;
                }
                rgb[index] = value;
            }
            catch (const std::exception&)
            {
                return false;
            }
        }

        return true;
    }

    // Add an CRLF to the new string for each single LF. 
    // Just add the LF, if there is already an CR before it.
    std::wstring toCRLF(const std::wstring& input)
    {
        std::wstring result;
        result.reserve(input.size());

        for (size_t i = 0; i < input.size(); ++i)
        {
            if (input[i] == L'\n')
            {
                if (i > 0 && input[i - 1] == L'\r')
                {
                    result += L'\n';
                }
                else
                {
                    result += L"\r\n";
                }
            }
            else
            {
                result += input[i];
            }
        }
        return result;
    }

    std::wstring formatStringIntMap(const std::map<std::wstring, int>& data)
    {
        std::wstring result;
        bool first = true;
        for (const auto& [token, amount] : data)
        {
            if (!first)
            {
                result += L"\r\n";
            }
            result += token + L":" + std::to_wstring(amount);
            first = false;
        }
        return result;
    }

    std::map<std::wstring, int> parseStringIntMap(const std::wstring& text)
    {
        std::map<std::wstring, int> result;

        std::wstringstream stream(text);
        std::wstring line;
        while (std::getline(stream, line))
        {
            if (!line.empty() && line.back() == L'\r')
            {
                line.pop_back();
            }

            line = trimWhitespace(line);
            if (line.empty())
            {
                continue;
            }

            const std::size_t separatorPos = line.find(L':');
            if (separatorPos == std::wstring::npos)
            {
                continue;
            }

            const std::wstring token = trimWhitespace(line.substr(0, separatorPos));
            const std::wstring amountText = trimWhitespace(line.substr(separatorPos + 1));
            if (token.empty())
            {
                continue;
            }

            try
            {
                const int amount = std::stoi(amountText);
                result[token] = amount;
            }
            catch (...)
            {
                continue;
            }
        }

        return result;
    }
}