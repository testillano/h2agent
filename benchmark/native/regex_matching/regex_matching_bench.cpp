// =============================================================================
// RegexMatching lookup micro-benchmark
// =============================================================================
// Measures the cost of AdminServerProvisionData::findRegexMatching(), the
// server provision lookup of the 'RegexMatching' algorithm: the provisions are
// tried in insertion order and the first whose regex matches the key
// "<inState>#<method>#<uri>" wins. Its cost grows with the position of the
// matching provision, the worst case being a catch-all at the end of a long
// list (e.g. a generated mock with 130 provisions, 'GET .*' at ~127).
//
// Variants (same provisions, same keys, same result; checked before timing):
//
//   current         the former code: ordered keys (insertion order) + one Map
//                   lookup per provision tried (shared lock, key hash, string
//                   compare, shared_ptr copy) + std::regex_match.
//   vector          the provisions kept in insertion order in a vector of
//                   shared_ptr (no Map lookup in the loop, the shared_ptr only
//                   copied on match) + std::regex_match.
//   vector+prefix   the h2agent code: vector + the literal prefix of each regex
//                   (src/model/RegexPrefix.hpp, computed once at load): a key
//                   not starting with it cannot match, so std::regex_match is
//                   skipped. Its correctness on the corpus is verified before
//                   timing.
//   vector+boost    vector + boost::regex_match (only built with BOOST=1):
//                   to size how much of the cost is the std::regex engine.
//
// Corpus: a built-in one shaped like a generated mock, or a real server provision
// file (PROVISIONS=<file>, with REQUESTS="<method> <uri>;...").
//
// Build/run: use ./run.sh (compiles inside the h2agent builder image).
// =============================================================================

#include <Map.hpp>
#include <RegexPrefix.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <regex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#ifdef WITH_BOOST_REGEX
#include <boost/regex.hpp>
#endif

namespace {

using Clock = std::chrono::steady_clock;
using h2agent::model::mutex_t;
using h2agent::model::read_guard_t;

std::size_t envSize(const char *name, std::size_t def) {
    const char *v = std::getenv(name);
    if (!v || !*v) return def;
    char *end = nullptr;
    unsigned long long parsed = std::strtoull(v, &end, 10);
    return (end && *end == '\0') ? static_cast<std::size_t>(parsed) : def;
}

std::string envString(const char *name, const std::string &def = "") {
    const char *v = std::getenv(name);
    return (v && *v) ? std::string(v) : def;
}

// Same key as h2agent::model::calculateStringKey (inState#method[#uri]).
std::string makeKey(const std::string &inState, const std::string &method, const std::string &uri) {
    std::string key = inState + "#" + method;
    if (!uri.empty()) key += "#" + uri;
    return key;
}

// -----------------------------------------------------------------------------
// Provision stand-in: the compiled regex of its key (as AdminServerProvision).
// -----------------------------------------------------------------------------
struct Provision {
    std::size_t index{};
    std::string key;
    std::regex regex;
    std::string prefix;
#ifdef WITH_BOOST_REGEX
    boost::regex boostRegex;
#endif
};
using ProvisionPtr = std::shared_ptr<Provision>;

// 'current': as AdminServerProvisionData (Map + ordered keys + own rw mutex).
class CurrentData : public h2agent::model::Map<std::string, ProvisionPtr> {
    std::vector<std::string> ordered_keys_;
    mutable mutex_t rw_mutex_;
public:
    void load(const ProvisionPtr &p) {
        h2agent::model::write_guard_t guard(rw_mutex_);
        if (!exists(p->key)) ordered_keys_.push_back(p->key);
        add(p->key, p);
    }
    ProvisionPtr find(const std::string &key) const {
        read_guard_t guard(rw_mutex_);
        bool aux{};
        for (auto it = ordered_keys_.begin(); it != ordered_keys_.end(); it++) {
            auto provision = get(*it, aux);
            if (std::regex_match(key, provision->regex)) return provision;
        }
        return nullptr;
    }
};

// 'vector' family: provisions in insertion order, no Map in the loop.
class VectorData {
    std::vector<ProvisionPtr> ordered_;
    mutable mutex_t rw_mutex_;
public:
    void load(const ProvisionPtr &p) {
        h2agent::model::write_guard_t guard(rw_mutex_);
        for (auto &e : ordered_) {
            if (e->key == p->key) {
                e = p;  // reprovision: same position
                return;
            }
        }
        ordered_.push_back(p);
    }
    ProvisionPtr find(const std::string &key) const {
        read_guard_t guard(rw_mutex_);
        for (const auto &e : ordered_) {
            if (std::regex_match(key, e->regex)) return e;
        }
        return nullptr;
    }
    ProvisionPtr findPrefix(const std::string &key) const {
        read_guard_t guard(rw_mutex_);
        for (const auto &e : ordered_) {
            if (key.compare(0, e->prefix.size(), e->prefix) != 0) continue;
            if (std::regex_match(key, e->regex)) return e;
        }
        return nullptr;
    }
#ifdef WITH_BOOST_REGEX
    ProvisionPtr findBoost(const std::string &key) const {
        read_guard_t guard(rw_mutex_);
        for (const auto &e : ordered_) {
            if (boost::regex_match(key, e->boostRegex)) return e;
        }
        return nullptr;
    }
#endif
};

// -----------------------------------------------------------------------------
// Corpus
// -----------------------------------------------------------------------------
struct Request {
    std::string label;
    std::string key;
};

struct Corpus {
    std::vector<ProvisionPtr> provisions;
    std::vector<Request> requests;
};

ProvisionPtr makeProvision(std::size_t index, const std::string &inState, const std::string &method, const std::string &uri) {
    auto p = std::make_shared<Provision>();
    p->index = index;
    p->key = makeKey(inState, method, uri);
    p->regex.assign(p->key, std::regex::optimize);
    p->prefix = h2agent::model::regexLiteralPrefix(p->key);
#ifdef WITH_BOOST_REGEX
    p->boostRegex.assign(p->key, boost::regex::perl | boost::regex::optimize);
#endif
    return p;
}

// Decimal with leading zeros up to 'width' digits (wider numbers are kept whole).
std::string zeroPadded(std::size_t n, std::size_t width) {
    std::string s = std::to_string(n);
    return (s.size() < width) ? std::string(width - s.size(), '0') + s : s;
}

// Shaped like a generated mock: a few generic provisions, then GETS per id
// range and resource, then the catch-alls.
Corpus builtinCorpus(std::size_t gets) {
    static const std::vector<std::string> resources = {"profile", "settings", "orders", "devices", "history"};
    Corpus c;
    std::size_t idx = 0;
    c.provisions.push_back(makeProvision(idx++, "initial", "POST", "/api/v1/subscriptions"));
    c.provisions.push_back(makeProvision(idx++, "initial", "PUT", ".*"));
    c.provisions.push_back(makeProvision(idx++, "initial", "DELETE", ".*/api/v1/subscriptions/id-[0-9]+.*"));
    for (std::size_t g = 0; g < gets; ++g) {
        const std::string uri = "(?:/api/v1/accounts/id-901700" + zeroPadded(g / resources.size(), 3) + "(.*)/" + resources[g % resources.size()] + ")(?:\\?.*)?";
        c.provisions.push_back(makeProvision(idx++, "initial", "GET", uri));
    }
    c.provisions.push_back(makeProvision(idx++, "initial", "GET", ".*"));
    c.provisions.push_back(makeProvision(idx++, "initial", "POST", ".*"));
    c.provisions.push_back(makeProvision(idx++, "initial", "DELETE", ".*"));

    c.requests.push_back({"early (provision 3)", makeKey("initial", "GET", "/api/v1/accounts/id-901700000000001/profile")});
    c.requests.push_back({"middle", makeKey("initial", "GET", "/api/v1/accounts/id-901700" + zeroPadded((gets / 2) / resources.size(), 3) + "000001/" + resources[0])});
    c.requests.push_back({"catch-all (end)", makeKey("initial", "GET", "/api/v1/accounts/id-999999000000001/profile")});
    return c;
}

// PROVISIONS=<server-provision.json> (array), REQUESTS="<method> <uri>[;...]".
Corpus fileCorpus(const std::string &path, const std::string &requests) {
    std::ifstream f(path);
    if (!f) {
        std::cerr << "Cannot read PROVISIONS file '" << path << "'\n";
        std::exit(1);
    }
    nlohmann::json j = nlohmann::json::parse(f);
    if (!j.is_array()) j = nlohmann::json::array({j});
    Corpus c;
    std::size_t idx = 0;
    for (const auto &e : j) {
        c.provisions.push_back(makeProvision(idx++, e.value("inState", std::string("initial")),
                                             e.value("requestMethod", std::string("GET")), e.value("requestUri", std::string(""))));
    }
    std::stringstream ss(requests);
    std::string item;
    while (std::getline(ss, item, ';')) {
        const auto space = item.find(' ');
        if (item.empty() || space == std::string::npos) continue;
        c.requests.push_back({item, makeKey("initial", item.substr(0, space), item.substr(space + 1))});
    }
    if (c.requests.empty()) {
        std::cerr << "PROVISIONS needs REQUESTS=\"<method> <uri>[;<method> <uri>...]\"\n";
        std::exit(1);
    }
    return c;
}

// -----------------------------------------------------------------------------
// Timing
// -----------------------------------------------------------------------------
template <class Lookup>
double opsPerSec(std::size_t threads, std::size_t rounds, const std::string &key, Lookup lookup) {
    std::vector<std::thread> pool;
    std::vector<std::size_t> sink(threads, 0);
    const auto start = Clock::now();
    for (std::size_t t = 0; t < threads; ++t) {
        pool.emplace_back([&, t]() {
            std::size_t acc = 0;
            for (std::size_t r = 0; r < rounds; ++r) {
                auto p = lookup(key);
                acc += p ? p->index : 0;
            }
            sink[t] = acc;  // keep the work observable
        });
    }
    for (auto &th : pool) th.join();
    const double secs = std::chrono::duration<double>(Clock::now() - start).count();
    return (threads * rounds) / secs;
}

template <class Lookup>
double median(std::size_t threads, std::size_t rounds, std::size_t repeats, const std::string &key, Lookup lookup) {
    opsPerSec(threads, rounds / 10 + 1, key, lookup);  // warm-up
    std::vector<double> v;
    for (std::size_t i = 0; i < repeats; ++i) v.push_back(opsPerSec(threads, rounds, key, lookup));
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

}  // namespace

int main() {
    const std::size_t threads = envSize("THREADS", 4);
    const std::size_t rounds = envSize("ROUNDS", 2000);
    const std::size_t repeats = envSize("REPEATS", 5);
    const std::string provisionsFile = envString("PROVISIONS");

    Corpus corpus = provisionsFile.empty() ? builtinCorpus(envSize("GETS", 125))
                    : fileCorpus(provisionsFile, envString("REQUESTS"));

    CurrentData current;
    VectorData ordered;
    for (const auto &p : corpus.provisions) {
        current.load(p);
        ordered.load(p);
    }

    // Correctness, before any timing: same provision for every variant, and the
    // prefix is a necessary condition for every (provision, request) pair.
    std::size_t emptyPrefixes = 0;
    for (const auto &p : corpus.provisions) {
        if (p->prefix.empty()) ++emptyPrefixes;
        for (const auto &r : corpus.requests) {
            const bool matches = std::regex_match(r.key, p->regex);
            if (matches && r.key.compare(0, p->prefix.size(), p->prefix) != 0) {
                std::cerr << "WRONG PREFIX '" << p->prefix << "' for '" << p->key << "' (matches '" << r.key << "')\n";
                return 1;
            }
        }
    }
    for (const auto &r : corpus.requests) {
        const auto a = current.find(r.key), b = ordered.find(r.key), c = ordered.findPrefix(r.key);
        const auto idx = [](const ProvisionPtr &p) {
            return p ? static_cast<long>(p->index) : -1L;
        };
        if (idx(a) != idx(b) || idx(a) != idx(c)) {
            std::cerr << "DIFFERENT RESULT for '" << r.key << "': " << idx(a) << " / " << idx(b) << " / " << idx(c) << "\n";
            return 1;
        }
#ifdef WITH_BOOST_REGEX
        if (idx(a) != idx(ordered.findBoost(r.key))) {
            std::cerr << "DIFFERENT RESULT (boost) for '" << r.key << "'\n";
            return 1;
        }
#endif
    }

    std::cout << "RegexMatching lookup micro-benchmark\n"
              << "  provisions: " << corpus.provisions.size() << (provisionsFile.empty() ? " (built-in, generated mock shaped)" : " (" + provisionsFile + ")")
              << ", empty literal prefixes: " << emptyPrefixes << "\n"
              << "  THREADS=" << threads << ", ROUNDS=" << rounds << " per thread, REPEATS=" << repeats << " (median + warm-up)\n"
              << "  results checked equal across variants; prefixes checked on the corpus\n\n";

    struct Variant {
        std::string name;
        std::function<ProvisionPtr(const std::string &)> lookup;
    };
    const auto lookupCurrent = [&](const std::string &k) {
        return current.find(k);
    };
    const auto lookupVector = [&](const std::string &k) {
        return ordered.find(k);
    };
    const auto lookupPrefix = [&](const std::string &k) {
        return ordered.findPrefix(k);
    };
    std::vector<Variant> variants = {{"current", lookupCurrent}, {"vector", lookupVector}, {"vector+prefix", lookupPrefix}};
#ifdef WITH_BOOST_REGEX
    const auto lookupBoost = [&](const std::string &k) {
        return ordered.findBoost(k);
    };
    variants.push_back({"vector+boost", lookupBoost});
#endif

    for (const auto &r : corpus.requests) {
        const auto matched = current.find(r.key);
        std::cout << "Request: " << r.label << "  -> provision " << (matched ? std::to_string(matched->index) : std::string("none")) << "\n";
        std::printf("  %-14s %14s %14s %16s %10s\n", "variant", "1 thread us", "1 thread op/s", "threads op/s", "speedup");
        double base = 0;
        for (const auto &v : variants) {
            const double one = median(1, rounds, repeats, r.key, v.lookup);
            const double many = median(threads, rounds, repeats, r.key, v.lookup);
            if (base == 0) base = many;
            std::printf("  %-14s %14.2f %14.0f %16.0f %9.1fx\n", v.name.c_str(), 1e6 / one, one, many, many / base);
        }
        std::cout << "\n";
    }

    std::cout << "Literal prefixes (first 10):\n";
    for (std::size_t i = 0; i < corpus.provisions.size() && i < 10; ++i) {
        std::cout << "  [" << i << "] '" << corpus.provisions[i]->prefix << "'  <-  " << corpus.provisions[i]->key << "\n";
    }
    return 0;
}
