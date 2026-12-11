# =============================================================================
# h2agent multi-stage Dockerfile
# =============================================================================
# Single file replacing the inherited chain: nghttp2 -> http2comm -> h2agent
# All dependency versions are declared as ARGs here (single source of truth).
#
# Stages:
#   deps    - All third-party libraries compiled and installed
#   build   - Project compilation (uses deps stage)
#   runtime - Minimal production image with only binaries (stripped)
#   runtime-debug - runtime + debug info + gdb (same build), for core analysis
#
# Usage (always give --target: the last stage is runtime-debug):
#   docker build --target deps    -t h2agent_builder .
#   docker build --target build   -t h2agent_build .
#   docker build --target runtime -t h2agent .
#   docker build --target runtime-debug -t h2agent:latest-debug .
#
# The build.sh script handles all of this automatically.
# =============================================================================

FROM ubuntu:24.04 AS deps
LABEL maintainer="testillano"
LABEL testillano.h2agent_builder.description="Docker image with all dependencies to build h2agent"

WORKDIR /code/build

# ---------------------------------------------------------------------------
# Dependency versions (single source of truth)
# Order of installation is determined by the RUN steps below.
# ---------------------------------------------------------------------------
ARG make_procs=4
ARG build_type=Release

ARG boost_ver=1.84.0
ARG nghttp2_ver=1.64.0
ARG nghttp2_asio_ver=main
ARG ert_nghttp2_ver=v1.3.0
ARG ert_logger_ver=v1.1.1
ARG ert_queuedispatcher_ver=v1.1.0
ARG jupp0r_prometheuscpp_ver=v1.3.0
ARG civetweb_civetweb_ver=v1.16
ARG ert_metrics_ver=v1.3.1
ARG ert_http2comm_ver=v2.5.0
ARG nlohmann_json_ver=v3.12.0
ARG pboettch_jsonschemavalidator_ver=2.4.0
ARG google_test_ver=v1.11.0
ARG arashpartow_exprtk_ver=0.0.3
ARG ert_multipart_ver=v1.1.0

# ---------------------------------------------------------------------------
# System packages (union of nghttp2 + http2comm + h2agent requirements)
# ---------------------------------------------------------------------------
RUN apt-get update && apt-get install -y \
    wget zip tar bzip2 patch \
    make cmake g++ \
    libtool pkg-config autoconf automake \
    libssl-dev zlib1g-dev libcurl4-openssl-dev \
    libev-dev libc-ares-dev \
    doxygen graphviz \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

# ---------------------------------------------------------------------------
# Optimization flags (LTO + portable SIMD: x86-64-v3 = AVX2, ~2013+ CPUs)
# ---------------------------------------------------------------------------
ARG OPT_CFLAGS="-O3 -march=x86-64-v3 -flto=auto"
ARG OPT_CXXFLAGS="-O3 -march=x86-64-v3 -flto=auto"
ARG OPT_LDFLAGS="-flto=auto"
ENV CFLAGS="${OPT_CFLAGS}" CXXFLAGS="${OPT_CXXFLAGS}" LDFLAGS="${OPT_LDFLAGS}"

# ---------------------------------------------------------------------------
# Patches (downloaded from testillano/nghttp2 repo -- single source of truth)
# ---------------------------------------------------------------------------
RUN set -x && \
    wget https://github.com/testillano/nghttp2/archive/${ert_nghttp2_ver}.tar.gz && \
    tar xf ${ert_nghttp2_ver}.tar.gz && \
    mv nghttp2-*/deps/patches /patches && \
    rm -rf nghttp2-* ${ert_nghttp2_ver}.tar.gz && \
    set +x

# ===========================================================================
# BOOST
# ===========================================================================
RUN set -x && \
    boost_tar=boost_$(echo ${boost_ver} | tr '.' '_').tar.gz && \
    wget -O ${boost_tar} https://boostorg.jfrog.io/artifactory/main/release/${boost_ver}/source/${boost_tar} && \
    file ${boost_tar} | grep -q gzip || \
    (rm -f ${boost_tar} && wget -O ${boost_tar} https://sourceforge.net/projects/boost/files/boost/${boost_ver}/${boost_tar}) && \
    tar xvf ${boost_tar} && cd boost*/ && \
    ./bootstrap.sh && ./b2 -j${make_procs} variant=release cxxflags="${OPT_CXXFLAGS}" linkflags="${OPT_LDFLAGS}" install && \
    cd .. && rm -rf * && \
    set +x

# ===========================================================================
# NGHTTP2 (tatsuhiro library and its nghttpx proxy: same version, same patches)
# ===========================================================================
# --enable-app builds nghttpx (the HTTP/1 access of h2agent, launched by
# starter.sh), so the proxy is pinned by nghttp2_ver as the library is, instead
# of being the distribution package. libnghttp2 is linked statically
# (--disable-shared); libev, c-ares and OpenSSL are shared (runtime packages).
# The optional dependencies are disabled explicitly, so the binary does not
# depend on what happens to be installed here. h2load/nghttp/nghttpd are also
# built (deps image only: the runtime copies nghttpx).
RUN set -x && \
    wget https://github.com/nghttp2/nghttp2/releases/download/v${nghttp2_ver}/nghttp2-${nghttp2_ver}.tar.bz2 && \
    tar xf nghttp2-${nghttp2_ver}.tar.bz2 && cd nghttp2-${nghttp2_ver}/ && \
    for patch in $(ls /patches/nghttp2/${nghttp2_ver}/*.patch 2>/dev/null); do patch -p1 < ${patch}; done && \
    CFLAGS="${OPT_CFLAGS}" CXXFLAGS="${OPT_CXXFLAGS}" LDFLAGS="${OPT_LDFLAGS}" \
    ./configure --disable-shared --enable-python-bindings=no --enable-app \
      --without-jemalloc --without-systemd --without-libxml2 --without-mruby --without-neverbleed \
      --without-libbpf --without-libbrotlienc --without-libbrotlidec && \
    make -j${make_procs} install && \
    cd .. && rm -rf * && \
    set +x

# ===========================================================================
# NGHTTP2-ASIO
# ===========================================================================
RUN set -x && \
    wget https://github.com/nghttp2/nghttp2-asio/archive/refs/heads/${nghttp2_asio_ver}.zip && \
    unzip ${nghttp2_asio_ver}.zip && cd nghttp2-asio-${nghttp2_asio_ver} && \
    for patch in $(ls /patches/nghttp2-asio/${nghttp2_asio_ver}/*.patch 2>/dev/null); do patch -p1 < ${patch}; done && \
    autoreconf -i && automake && autoconf && \
    CFLAGS="${OPT_CFLAGS}" CXXFLAGS="${OPT_CXXFLAGS}" LDFLAGS="${OPT_LDFLAGS}" \
    ./configure --enable-shared=false && make -j${make_procs} install && \
    cd .. && rm -rf * && \
    set +x

# ===========================================================================
# ERT_LOGGER
# ===========================================================================
RUN set -x && \
    wget https://github.com/testillano/logger/archive/${ert_logger_ver}.tar.gz && \
    tar xvf ${ert_logger_ver}.tar.gz && cd logger-*/ && \
    cmake -DERT_LOGGER_BuildExamples=OFF -DCMAKE_BUILD_TYPE=${build_type} -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON . && \
    make -j${make_procs} && make install && \
    cd .. && rm -rf * && \
    set +x

# ===========================================================================
# ERT_QUEUEDISPATCHER
# ===========================================================================
RUN set -x && \
    wget https://github.com/testillano/queuedispatcher/archive/${ert_queuedispatcher_ver}.tar.gz && \
    tar xvf ${ert_queuedispatcher_ver}.tar.gz && cd queuedispatcher-*/ && \
    cmake -DERT_QUEUEDISPATCHER_BuildExamples=OFF -DCMAKE_BUILD_TYPE=${build_type} -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON . && \
    make -j${make_procs} && make install && \
    cd .. && rm -rf * && \
    set +x

# ===========================================================================
# PROMETHEUS-CPP + CIVETWEB
# ===========================================================================
RUN set -x && \
    wget https://github.com/jupp0r/prometheus-cpp/archive/refs/tags/${jupp0r_prometheuscpp_ver}.tar.gz && \
    tar xvf ${jupp0r_prometheuscpp_ver}.tar.gz && cd prometheus-cpp*/3rdparty && \
    wget https://github.com/civetweb/civetweb/archive/refs/tags/${civetweb_civetweb_ver}.tar.gz && \
    tar xvf ${civetweb_civetweb_ver}.tar.gz && mv civetweb-*/* civetweb && cd .. && \
    mkdir build && cd build && \
    cmake -DCMAKE_BUILD_TYPE=${build_type} -DENABLE_TESTING=OFF -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON .. && \
    make -j${make_procs} && make install && \
    cd ../.. && rm -rf * && \
    set +x

# ===========================================================================
# ERT_METRICS
# ===========================================================================
RUN set -x && \
    wget https://github.com/testillano/metrics/archive/${ert_metrics_ver}.tar.gz && \
    tar xvf ${ert_metrics_ver}.tar.gz && cd metrics-*/ && \
    cmake -DERT_METRICS_BuildExamples=OFF -DCMAKE_BUILD_TYPE=${build_type} -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON . && \
    make -j${make_procs} && make install && \
    cd .. && rm -rf * && \
    set +x

# ===========================================================================
# ERT_HTTP2COMM (LOCAL-DEV override: deps-local/http2comm)
# ===========================================================================
# If deps-local/http2comm is populated in the build context, that working tree
# is built instead of the released version. deps-local/ is git-ignored; when it
# only holds .gitkeep the released tarball is used, so canonical/CI builds are
# unaffected.
COPY deps-local/ /tmp/deps-local/
RUN set -x && \
    if [ -f /tmp/deps-local/http2comm/CMakeLists.txt ]; then \
        echo ">>> Using LOCAL http2comm source (deps-local/http2comm)" && \
        cp -r /tmp/deps-local/http2comm h2comm-src ; \
    else \
        echo ">>> Using released http2comm ${ert_http2comm_ver}" && \
        wget https://github.com/testillano/http2comm/archive/${ert_http2comm_ver}.tar.gz && \
        tar xvf ${ert_http2comm_ver}.tar.gz && mv http2comm-*/ h2comm-src ; \
    fi && \
    cd h2comm-src && rm -rf CMakeCache.txt CMakeFiles && \
    cmake -DCMAKE_BUILD_TYPE=${build_type} -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON . && \
    make -j${make_procs} && make install && \
    cd .. && rm -rf * /tmp/deps-local && \
    set +x

# ===========================================================================
# NLOHMANN JSON
# ===========================================================================
RUN set -x && \
    wget https://github.com/nlohmann/json/archive/refs/tags/${nlohmann_json_ver}.tar.gz && \
    tar xvf ${nlohmann_json_ver}.tar.gz && cd json-*/ && mkdir build && cd build && \
    cmake -DJSON_BuildTests=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5 .. && \
    make -j${make_procs} install && \
    cd ../.. && rm -rf * && \
    set +x

# ===========================================================================
# PBOETTCH JSON-SCHEMA-VALIDATOR
# ===========================================================================
RUN set -x && \
    wget https://github.com/pboettch/json-schema-validator/archive/${pboettch_jsonschemavalidator_ver}.tar.gz && \
    tar xvf ${pboettch_jsonschemavalidator_ver}.tar.gz && cd json-schema-validator*/ && mkdir build && cd build && \
    cmake -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5 .. && \
    make -j${make_procs} && make install && \
    cd ../.. && rm -rf * && \
    set +x

# ===========================================================================
# GOOGLE TEST FRAMEWORK
# ===========================================================================
RUN set -x && \
    wget https://github.com/google/googletest/archive/refs/tags/release-$(echo ${google_test_ver} | cut -c2-).tar.gz && \
    tar xvf release-$(echo ${google_test_ver} | cut -c2-).tar.gz && cd googletest-release*/ && \
    cmake -DCMAKE_POLICY_VERSION_MINIMUM=3.5 . && make -j${make_procs} install && \
    cd .. && rm -rf * && \
    set +x

# ===========================================================================
# ARASHPARTOW EXPRTK (header-only)
# ===========================================================================
RUN set -x && \
    wget https://github.com/ArashPartow/exprtk/raw/${arashpartow_exprtk_ver}/exprtk.hpp && \
    mkdir -p /usr/local/include/arashpartow && mv exprtk.hpp /usr/local/include/arashpartow && \
    set +x

# ===========================================================================
# ERT_MULTIPART
# ===========================================================================
RUN set -x && \
    wget https://github.com/testillano/multipart/archive/${ert_multipart_ver}.tar.gz && \
    tar xvf ${ert_multipart_ver}.tar.gz && cd multipart-*/ && \
    cmake -DERT_MULTIPART_BuildExamples=OFF -DCMAKE_BUILD_TYPE=${build_type} -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5 . && \
    make -j${make_procs} && make install && \
    cd .. && rm -rf * && \
    set +x

# ---------------------------------------------------------------------------
# Builder entrypoint (cmake + make wrapper, compatible with existing --project)
# ---------------------------------------------------------------------------
COPY deps/build.sh /var/build.sh
RUN chmod a+x /var/build.sh

ENTRYPOINT ["/var/build.sh"]
CMD []

# =============================================================================
# Stage: build (compile h2agent project)
# =============================================================================
FROM deps AS build

ARG make_procs=4
ARG build_type=Release
ARG STATIC_LINKING=FALSE
ARG H2COMM_MAX_CONCURRENT_STREAMS=ON
ARG sanitizer_flags=""
ARG sanitizer_extra=""
ARG sanitizer_warn=""
ARG sanitizer_link=""

COPY . /code
WORKDIR /code

RUN cmake -DCMAKE_BUILD_TYPE=${build_type} -DSTATIC_LINKING=${STATIC_LINKING} \
    -DH2COMM_MAX_CONCURRENT_STREAMS=${H2COMM_MAX_CONCURRENT_STREAMS} \
    ${sanitizer_flags:+-DCMAKE_CXX_FLAGS="${sanitizer_flags} ${sanitizer_extra} ${sanitizer_warn}"} \
    ${sanitizer_link:+-DCMAKE_EXE_LINKER_FLAGS="${sanitizer_link}"} \
    . && make -j${make_procs}

# The nghttpx proxy (built in deps from the pinned nghttp2) joins the project
# binaries: stripped and with its debug info apart as every other one.
RUN cp /usr/local/bin/nghttpx /code/build/${build_type}/bin/

# Release: strip the binaries and keep their debug info apart, under
# /code/debug/.build-id/<xx>/<rest>.debug, for the runtime-debug image (a core
# of the stripped runtime is symbolized by the files of the SAME build: gdb
# matches them by build-id). Debug and sanitizer builds keep their symbols.
RUN mkdir -p /code/debug && \
    if [ "${build_type}" = "Release" ] && [ -z "${sanitizer_flags}" ] ; then \
      for b in /code/build/${build_type}/bin/* ; do \
        [ "$(basename ${b})" = "unit-test" ] && continue ; \
        id=$(readelf -n ${b} | awk '/Build ID/ { print $3 }') ; \
        [ -n "${id}" ] || { echo "No build-id in ${b}" ; exit 1 ; } ; \
        d=/code/debug/.build-id/$(echo ${id} | cut -c1-2) ; mkdir -p ${d} ; \
        objcopy --only-keep-debug ${b} ${d}/$(echo ${id} | cut -c3-).debug && \
        strip --strip-debug --strip-unneeded ${b} || exit 1 ; \
      done ; \
    fi

# =============================================================================
# Stage: unit-test (lightweight image for running tests)
# =============================================================================
FROM ubuntu:24.04 AS unit-test

ARG build_type=Release

RUN apt-get update && apt-get install -y --no-install-recommends \
    libssl3t64 \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

COPY --from=build /code/build/${build_type}/bin/unit-test /opt/unit-test

ENTRYPOINT ["/opt/unit-test"]
CMD []

# =============================================================================
# Stage: runtime (minimal production image)
# =============================================================================
FROM ubuntu:24.04 AS runtime

ARG build_type=Release
ARG sanitizer=""

# Runtime dependencies
# libev4t64, libc-ares2: shared libraries of nghttpx, the HTTP/1.x access proxy
#   (activated by starter.sh when H2AGENT_*_PROXY_PORT is set). nghttpx itself is
#   built from the pinned nghttp2 (deps stage) and copied below: the distribution
#   package (nghttp2-proxy, another nghttp2 version) is not used.
# curl: probes (HTTP/2 prior knowledge) and helpers; jq: helpers.
# No editor nor h2load/nghttp (vim and its runtime ~42 MB), nor python3 (no
# helper uses it).
RUN apt-get update && apt-get install -y --no-install-recommends \
    curl jq netcat-openbsd socat libjemalloc2 libev4t64 libc-ares2 \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

# Sanitizer runtime libraries (only when needed)
RUN if [ "${sanitizer}" = "asan" ] ; then apt-get update && apt-get install -y libasan8 && apt-get clean && rm -rf /var/lib/apt/lists/* ; \
    elif [ "${sanitizer}" = "tsan" ] ; then apt-get update && apt-get install -y libtsan2 && apt-get clean && rm -rf /var/lib/apt/lists/* ; fi

# Copy all project binaries (in the PATH, same place as the downstream images)
COPY --from=build /code/build/${build_type}/bin/h2agent /bin/
COPY --from=build /code/build/${build_type}/bin/h2client /bin/
COPY --from=build /code/build/${build_type}/bin/matching-helper /bin/
COPY --from=build /code/build/${build_type}/bin/arashpartow-helper /bin/
COPY --from=build /code/build/${build_type}/bin/udp-server /bin/
COPY --from=build /code/build/${build_type}/bin/udp-server-h2client /bin/
COPY --from=build /code/build/${build_type}/bin/udp-client /bin/
COPY --from=build /code/build/${build_type}/bin/h2agent-migrate /bin/
COPY --from=build /code/build/${build_type}/bin/nghttpx /bin/

# Compatibility: binaries were under /opt up to 5.0.x
RUN for b in h2agent h2client matching-helper arashpartow-helper udp-server udp-server-h2client udp-client h2agent-migrate; do ln -s /bin/${b} /opt/${b}; done

# Entrypoint (nghttpx proxy + jemalloc + h2agent)
COPY --from=build /code/deps/starter.sh /var/starter.sh

ENTRYPOINT ["sh", "/var/starter.sh"]
CMD []

# =============================================================================
# Stage: runtime-debug (runtime + debug info + gdb; tag '<tag>-debug')
# =============================================================================
# Same binaries as the runtime image (same build), plus their debug info and
# gdb: run it instead of the runtime to analyze a crash in place, or load a
# core of the runtime image (gdb /bin/h2agent <core>) to get symbolized stacks.
FROM runtime AS runtime-debug

RUN apt-get update && apt-get install -y --no-install-recommends gdb \
    && apt-get clean && rm -rf /var/lib/apt/lists/*
COPY --from=build /code/debug/ /usr/lib/debug/
