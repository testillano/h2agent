#include <RegexPrefix.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <random>
#include <regex>
#include <string>
#include <utility>
#include <vector>

using h2agent::model::regexLiteralPrefix;

// Pattern -> expected literal prefix (the longest one the extractor is meant to find).
TEST(RegexPrefix, Table)
{
    const std::vector<std::pair<std::string, std::string>> table = {
        // literals and escapes
        {"", ""},
        {"abc", "abc"},
        {"initial#GET#/app/v1/foo", "initial#GET#/app/v1/foo"},
        {"a\\/b\\.c\\?d\\-e\\#f\\\\g", "a/b.c?d-e#f\\g"},
        {"ab\\d", "ab"}, {"ab\\w", "ab"}, {"ab\\b", "ab"}, {"ab\\x41", "ab"}, {"ab\\u0041", "ab"}, {"(a)\\1", "a"},
        // quantifier after the last literal drops it
        {"abc*", "ab"}, {"abc?", "ab"}, {"abc+", "ab"}, {"abc{0,2}", "ab"}, {"abc{2}", "ab"}, {"abc*?", "ab"},
        {"ab\\.?", "ab"},
        // other metacharacters end the prefix
        {"ab.c", "ab"}, {"ab[0-9]c", "ab"}, {"ab^c", "ab"}, {"ab$", "ab"}, {"ab]c", "ab"}, {"ab}c", "ab"},
        {".*", ""}, {"initial#GET#.*", "initial#GET#"},
        // alternation
        {"ab|cd", ""}, {"(?:ab)|cd", ""}, {"(?:ab|cd)x", ""}, {"x(ab|cd)", "x"}, {"x(?:a(?:b|c))", "xa"},
        {"x[a|b]y", "x"}, {"x\\|y", "x|y"},
        // groups at the start of what remains
        {"(?:ab)c", "abc"}, {"(ab)c", "abc"}, {"(?:(?:ab)c)d", "abcd"}, {"x(?:ab)(?:cd)", "xabcd"},
        {"(?:ab)?c", ""}, {"(ab)*", ""}, {"(?:ab){2}c", ""}, {"x(?:a[0-9])b", "xa"}, {"(?:a\\)b)c", "a)bc"},
        {"(?:/api/v1/accounts/id-666014(.*)/settings)(?:\\?.*)?", "/api/v1/accounts/id-666014"},
        // lookahead: positive adds its body prefix and ends; negative, lookbehind, named: end
        {"(?=ab)", "ab"}, {"x(?=ab).*", "xab"}, {"(?=a(?:bc))d", "abc"}, {"(?=ab|cd)x", ""}, {"(?=ab)?c", ""},
        {"(?!ab)c", ""}, {"x(?<=ab)", "x"}, {"(?=/u/id-66602.*$)(?=.*[?&]region=x).*", "/u/id-66602"},
        // unbalanced: nothing known
        {"ab(c", ""}, {"ab)c", ""}, {"ab\\", ""},
        // inState with metacharacters: the prefix ends there
        {"init.*#GET#/x", "init"}, {"[a-z]+#GET#/x", ""},
    };
    for (const auto &row : table) {
        SCOPED_TRACE(row.first);
        EXPECT_EQ(regexLiteralPrefix(row.first), row.second);
    }
}

namespace {

// Corpus shaped like real provisions keys (inState#method#uri): literal uris, a
// generated form with capture groups, id ranges with classes, query parameter
// lookaheads, generic and catch-all ones.
const std::vector<std::string> Patterns = {
    "initial#POST#/api/v1/subscriptions",
    "initial#PUT#.*",
    "initial#DELETE#.*/api/v1/subscriptions/id-[0-9]+.*",
    "initial#GET#(?:/api/v1/accounts/id-901700(.*)/profile)(?:\\?.*)?",
    "initial#GET#(?:/api/v1/accounts/id-901[0-1]0210(.*)/profile)(?:\\?.*)?",
    "initial#GET#(?:/api/v1/accounts/id-902[0-1][0-1]101(.*)/settings)(?:\\?.*)?",
    "initial#GET#(?:/api/v1/accounts/(.*)/profile)(?:\\?.*)?",
    "initial#GET#/api/v1/accounts/id-903122.*",
    "initial#GET#(?=/api/v1/accounts/id-90402.*$)(?=.*[?&]region=eu\\.west(?:&|$)).*",
    "initial#GET#(?=(?:/api/v1/accounts/id-904[0-1]002(.*)/settings)(?:\\?.*)?$)(?=.*[?&]tier=1(?:&|$)).*",
    "initial#GET#/app/v1/(foo|bar)/[0-9]+",
    "initial#GET#/app/v1/foo/bar/[0-9]{3}(\\?.*)?",
    "state-[0-9]+#POST#/app/v1/items",
    "initial#GET#.*",
    "initial#POST#.*",
};

// Keys built from the literal pieces of the corpus plus variations, and random
// mutations of the prefixes (deterministic seed).
std::vector<std::string> keys() {
    std::vector<std::string> result;
    const std::vector<std::string> methods = {"GET", "POST", "PUT", "DELETE"};
    const std::vector<std::string> uris = {
        "/api/v1/subscriptions", "/api/v1/subscriptions/id-901700000000001",
        "/api/v1/accounts/id-901700000000001/profile",
        "/api/v1/accounts/id-901000210001/profile",
        "/api/v1/accounts/id-902011010001/settings", "/api/v1/accounts/id-999999000000001/settings",
        "/api/v1/accounts/id-903122000001/orders", "/api/v1/accounts/id-904020000001/settings",
        "/api/v1/accounts/id-904100200001/settings", "/app/v1/foo/123", "/app/v1/bar/9", "/app/v1/baz/1",
        "/app/v1/foo/bar/123", "/app/v1/items", "",
    };
    const std::vector<std::string> queries = {"", "?region=eu.west", "?a=1&region=eu.west", "?tier=1", "?region=other", "?x"};
    const std::vector<std::string> states = {"initial", "state-1", "other"};
    for (const auto &state : states)
        for (const auto &m : methods)
            for (const auto &u : uris)
                for (const auto &q : queries) result.push_back(state + "#" + m + "#" + u + q);

    std::mt19937 rng(20261217);
    const std::string alphabet = "0123456789/-#?=&.abimsxyz";
    for (const auto &p : Patterns) {
        const std::string prefix = regexLiteralPrefix(p);
        for (int n = 0; n < 200; ++n) {
            std::string k = prefix;
            for (int c = 0; c < 20; ++c) k += alphabet[rng() % alphabet.size()];
            if (!k.empty() && (rng() % 2)) k[rng() % k.size()] = alphabet[rng() % alphabet.size()];
            result.push_back(k);
        }
    }
    return result;
}

}

// The property the prefilter relies on: a key the regex matches starts with its prefix.
TEST(RegexPrefix, NecessaryForEveryMatch)
{
    const auto all = keys();
    std::size_t matches = 0;
    for (const auto &p : Patterns) {
        const std::regex rx(p, std::regex::optimize);
        const std::string prefix = regexLiteralPrefix(p);
        for (const auto &k : all) {
            if (!std::regex_match(k, rx)) continue;
            ++matches;
            EXPECT_EQ(k.compare(0, prefix.size(), prefix), 0) << "pattern '" << p << "', prefix '" << prefix << "', key '" << k << "'";
        }
    }
    EXPECT_GT(matches, 100u); // the corpus does exercise matches
}

// Typical provisions keep their state, method and literal part of the uri.
TEST(RegexPrefix, CorpusPrefixes)
{
    EXPECT_EQ(regexLiteralPrefix(Patterns[3]), "initial#GET#/api/v1/accounts/id-901700");
    EXPECT_EQ(regexLiteralPrefix(Patterns[4]), "initial#GET#/api/v1/accounts/id-901");
    EXPECT_EQ(regexLiteralPrefix(Patterns[6]), "initial#GET#/api/v1/accounts/");
    EXPECT_EQ(regexLiteralPrefix(Patterns[8]), "initial#GET#/api/v1/accounts/id-90402");
    EXPECT_EQ(regexLiteralPrefix(Patterns[9]), "initial#GET#/api/v1/accounts/id-904");
    EXPECT_EQ(regexLiteralPrefix(Patterns[10]), "initial#GET#/app/v1/");
    EXPECT_EQ(regexLiteralPrefix(Patterns[12]), "state-");
    EXPECT_EQ(regexLiteralPrefix(Patterns[13]), "initial#GET#");
}
