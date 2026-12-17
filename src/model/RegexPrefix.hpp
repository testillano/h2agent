/*
 ___________________________________________
|    _     ___                        _     |
|   | |   |__ \                      | |    |
|   | |__    ) |__ _  __ _  ___ _ __ | |_   |
|   | '_ \  / // _` |/ _` |/ _ \ '_ \| __|  |  HTTP/2 AGENT FOR MOCK TESTING
|   | | | |/ /| (_| | (_| |  __/ | | | |_   |  Version 0.0.z
|   |_| |_|____\__,_|\__, |\___|_| |_|\__|  |  https://github.com/testillano/h2agent
|                     __/ |                 |
|                    |___/                  |
|___________________________________________|

Licensed under the MIT License <http://opensource.org/licenses/MIT>.
SPDX-License-Identifier: MIT
Copyright (c) 2021 Eduardo Ramos

Permission is hereby  granted, free of charge, to any  person obtaining a copy
of this software and associated  documentation files (the "Software"), to deal
in the Software  without restriction, including without  limitation the rights
to  use, copy,  modify, merge,  publish, distribute,  sublicense, and/or  sell
copies  of  the Software,  and  to  permit persons  to  whom  the Software  is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE  IS PROVIDED "AS  IS", WITHOUT WARRANTY  OF ANY KIND,  EXPRESS OR
IMPLIED,  INCLUDING BUT  NOT  LIMITED TO  THE  WARRANTIES OF  MERCHANTABILITY,
FITNESS FOR  A PARTICULAR PURPOSE AND  NONINFRINGEMENT. IN NO EVENT  SHALL THE
AUTHORS  OR COPYRIGHT  HOLDERS  BE  LIABLE FOR  ANY  CLAIM,  DAMAGES OR  OTHER
LIABILITY, WHETHER IN AN ACTION OF  CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE  OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#pragma once

#include <cctype>
#include <string>
#include <vector>

namespace h2agent
{
namespace model
{
namespace regexprefix
{

/** Metacharacters of the ECMAScript grammar: anything else is a literal character. */
inline bool isMeta(char c) {
    static const std::string metacharacters = ".[](){}*+?|^$\\";
    return metacharacters.find(c) != std::string::npos;
}

inline bool isQuantifier(char c) {
    return c == '*' || c == '+' || c == '?' || c == '{';
}

/**
 * Position of the ')' closing the '(' at 'open' (npos when unbalanced), and
 * whether that group has an alternation '|' at its own level. Escapes and
 * [...] classes are skipped.
 */
inline std::size_t closeOf(const std::string &p, std::size_t open, bool &hasAlternation) {
    hasAlternation = false;
    int depth = 0;
    for (std::size_t i = open; i < p.size(); ++i) {
        const char c = p[i];
        if (c == '\\') {
            ++i;
            continue;
        }
        if (c == '[') {
            ++i;
            if (i < p.size() && p[i] == '^') ++i;
            if (i < p.size() && p[i] == ']') ++i;
            while (i < p.size() && p[i] != ']') {
                if (p[i] == '\\') ++i;
                ++i;
            }
            continue;
        }
        if (c == '(') ++depth;
        else if (c == ')') {
            if (--depth == 0) return i;
        }
        else if (c == '|' && depth == 1) hasAlternation = true;
    }
    return std::string::npos;
}

}

/**
 * Literal prefix of a regular expression (ECMAScript grammar), matched against
 * a whole string (std::regex_match): every string the pattern matches starts
 * with it, so a string not starting with it cannot match and the regex engine
 * may be skipped.
 *
 * Conservative by design: any construct not understood ends the prefix (a
 * shorter prefix only costs speed; a longer one would change results), and an
 * empty prefix is always correct. Understood:
 *
 * - plain characters, and escaped non-alphanumeric ones (\/ \. \? ...); a
 *   class or assertion escape (\d \w \b \x \u \1 ...) ends the prefix;
 * - a quantifier (* + ? {) after a character drops that character and ends;
 * - a group '(' or '(?:' at the start of what remains: entered when it has no
 *   quantifier and no alternation at its own level, followed after its ')';
 * - a positive lookahead '(?=' at the start of what remains: its body prefix is
 *   also necessary there; it consumes nothing, so nothing after it is added;
 * - alternation at the top level gives an empty prefix; a negative lookahead,
 *   a lookbehind or any other metacharacter ends the prefix.
 *
 * @param pattern Regular expression
 *
 * @return Literal prefix, maybe empty
 */
inline std::string regexLiteralPrefix(const std::string &pattern) {
    using namespace regexprefix;

    // Alternation at the top level (or an unbalanced pattern): no common prefix.
    bool alternation = false;
    const std::string wrapped = "(" + pattern + ")";
    if (closeOf(wrapped, 0, alternation) != wrapped.size() - 1 || alternation) return "";

    const std::string &p = pattern;
    const auto quantified = [&p](std::size_t at) {
        return at < p.size() && isQuantifier(p[at]);
    };

    std::string prefix;
    std::vector<std::size_t> entered; // closing ')' of the groups entered
    std::size_t i = 0;
    while (i < p.size()) {
        const char c = p[i];
        if (!isMeta(c)) {
            if (quantified(i + 1)) return prefix;
            prefix += c;
            ++i;
            continue;
        }
        if (c == '\\') {
            if (i + 1 >= p.size()) return prefix;
            const char e = p[i + 1];
            if (std::isalnum(static_cast<unsigned char>(e))) return prefix;
            if (quantified(i + 2)) return prefix;
            prefix += e;
            i += 2;
            continue;
        }
        if (c == '(') {
            std::size_t body = i + 1;
            bool groupAlternation = false;
            const std::size_t close = closeOf(p, i, groupAlternation);
            if (close == std::string::npos || quantified(close + 1)) return prefix;
            if (p.compare(body, 2, "?=") == 0) {
                return prefix + regexLiteralPrefix(p.substr(body + 2, close - body - 2));
            }
            if (p.compare(body, 2, "?:") == 0) body += 2;
            else if (body < p.size() && p[body] == '?') return prefix;
            if (groupAlternation) return prefix;
            entered.push_back(close);
            i = body;
            continue;
        }
        if (c == ')' && !entered.empty() && entered.back() == i) {
            entered.pop_back();
            ++i;
            continue;
        }
        return prefix;
    }
    return prefix;
}

}
}
