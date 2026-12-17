# RegexMatching lookup micro-benchmark

Measures the server provision lookup of the `RegexMatching` algorithm
(`AdminServerProvisionData::findRegexMatching`) before deciding how to
optimize it.

## Why

With `RegexMatching` the provisions are tried in insertion order and the first
whose regex matches the key `<inState>#<method>#<uri>` wins, so the cost of a
request grows with the position of its provision. Each provision tried costs:

1. a `Map` lookup (`get()`): its shared lock (an atomic on a cache line shared
   by every worker thread), the hash of the key and a string compare, and a
   `shared_ptr` copy (two more atomics);
2. `std::regex_match`, which is slow even when it fails.

A catch-all at the end of a long list pays both for every provision before
it (e.g. a generated mock with 130 provisions, `GET .*` at ~127).

## Variants

All of them return the same provision for every request (checked before
timing):

| Variant | Lookup loop |
|---|---|
| `current` | the former code: ordered keys + `Map::get()` + `std::regex_match` per provision |
| `vector` | the provisions in insertion order in a vector of `shared_ptr`: no `Map` lookup in the loop, the pointer only copied on match. Pure data structure change, same regex and order |
| `vector+prefix` | the h2agent code: `vector` + the literal prefix of each regex (`src/model/RegexPrefix.hpp`, computed once at load): a key not starting with it cannot match, so the regex is skipped. It is checked on the corpus (prefix necessary for every match) before timing |
| `vector+boost` | `vector` + `boost::regex_match` (only with `BOOST=1`): sizes how much of the cost is the `std::regex` engine itself |

## Corpus

* Built-in (default): shaped like a generated mock: 3 generic provisions, `GETS`
  (default 125) per id range and resource (a generated form with capture groups
  `(?:/api/v1/accounts/id-<range>(.*)/<resource>)(?:\?.*)?`), then
  the catch-alls `GET/POST/DELETE .*`. Requests: an early match (provision 3),
  one in the middle and one going to the catch-all.
* A real provision file: `PROVISIONS=<server-provision.json>` (an array; only
  `inState`, `requestMethod` and `requestUri` are used) and
  `REQUESTS="<method> <uri>[;<method> <uri>...]"` (inState `initial`).

## Run

```bash
./run.sh                                   # built-in corpus, 4 threads
GETS=500 ./run.sh                          # a longer list
THREADS=8 ROUNDS=5000 REPEATS=7 ./run.sh   # tune the load
BOOST=1 ./run.sh                           # add the boost::regex variant

# A real provision file (an early match and the catch-all):
PROVISIONS=/path/to/server-provision.json \
REQUESTS="GET /api/v1/accounts/id-666014000000001/profile;GET /api/v1/accounts/id-999999000000001/profile" \
./run.sh
```

Env knobs: `THREADS` (4), `ROUNDS` (2000 per thread: the slow variants take ~0.3 ms per lookup), `REPEATS` (5, median
plus a warm-up), `GETS` (125), `PROVISIONS`, `REQUESTS`, `BOOST`.

For each request it prints, per variant, the microseconds per lookup on one
thread, the lookups per second on one and on `THREADS` threads, and the
speedup over `current` on `THREADS` threads; then the literal prefix of the
first provisions.

## How to read the result

* `vector` vs `current` is the cost of the `Map` lookup per provision tried:
  a gain here is free (same semantics, no regex analysis).
* `vector+prefix` vs `vector` is what the prefilter adds on top (the regex of
  every provision is analysed once, at provisioning time).
* `vector+boost` vs `vector` is the share of the `std::regex` engine. Changing
  the engine is out of scope (syntax and semantics would need an audit); the
  number is only there to know.

## Correctness

Performance probe only (stand-in provisions: just the compiled regex). The
literal prefix extractor is the h2agent one (`src/model/RegexPrefix.hpp`), with
its own unit and property tests (`ut/model/Functions/regexPrefix.cpp`).
