#!/bin/bash
# =============================================================================
# RegexMatching lookup micro-benchmark runner
# =============================================================================
# Compiles and runs benchmark/native/regex_matching/regex_matching_bench.cpp
# inside the h2agent builder image (headers under /usr/local + the repo mount).
# Measures the server provision lookup of the 'RegexMatching' algorithm: the
# current code against a vector of provisions (no map lookup per provision
# tried), a literal prefix prefilter and, optionally, Boost.Regex.
#
#   ./run.sh                                     # built-in corpus (generated mock shaped)
#   GETS=500 ./run.sh                            # a longer built-in list
#   THREADS=8 ROUNDS=5000 ./run.sh               # tune the load
#   BOOST=1 ./run.sh                             # add the boost::regex variant
#   PROVISIONS=/path/server-provision.json \
#   REQUESTS="GET /a/b;GET /c/d" ./run.sh        # a real provision file
#
# Env knobs forwarded to the benchmark: THREADS, ROUNDS, REPEATS, GETS,
# PROVISIONS, REQUESTS (see the .cpp). Override the builder image with
# BUILDER_IMAGE=<image>.
#
# NOTE: performance probe only (stand-in provisions: just the compiled regex).
# =============================================================================
set -e

SCR_DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
REPO_ROOT="$(cd "${SCR_DIR}/../../.." && pwd)"
BUILDER_IMAGE="${BUILDER_IMAGE:-ghcr.io/testillano/h2agent_builder:latest}"

if ! docker image inspect "${BUILDER_IMAGE}" >/dev/null 2>&1; then
  echo "Builder image '${BUILDER_IMAGE}' not found. Build it first: ./build.sh --builder" >&2
  exit 1
fi

# A provision file outside the repository is mounted read-only:
provisions_mount=()
if [ -n "${PROVISIONS}" ]; then
  [ -f "${PROVISIONS}" ] || { echo "PROVISIONS file '${PROVISIONS}' not found" >&2; exit 1; }
  provisions_file="$(readlink -f "${PROVISIONS}")"
  provisions_mount=(-v "${provisions_file}":/provisions.json:ro)
  PROVISIONS=/provisions.json
  export PROVISIONS
fi

defines=""
[ -n "${BOOST}" ] && defines="-DWITH_BOOST_REGEX"

echo "Compiling + running RegexMatching micro-benchmark in ${BUILDER_IMAGE} ..."
docker run --rm -i \
  -e THREADS -e ROUNDS -e REPEATS -e GETS -e PROVISIONS -e REQUESTS \
  -v "${REPO_ROOT}":/code -w /code "${provisions_mount[@]}" \
  --entrypoint /bin/bash \
  "${BUILDER_IMAGE}" -c "
    set -e
    g++ -O2 -std=c++17 -pthread ${defines} \
        -I src/model -I /usr/local/include \
        benchmark/native/regex_matching/regex_matching_bench.cpp \
        -o /tmp/regex_matching_bench
    /tmp/regex_matching_bench
  "
