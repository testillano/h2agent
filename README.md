# C++ HTTP/2 Mock Service

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)
[![Pages](https://img.shields.io/github/deployments/testillano/h2agent/github-pages?label=pages)](https://testillano.github.io/h2agent/)
[![Documentation](https://img.shields.io/badge/docs-doxygen-blue.svg)](https://testillano.github.io/h2agent/doxygen/)
[![API](https://img.shields.io/badge/API-OpenAPI%203.1-6ba539.svg)](https://testillano.github.io/h2agent/api/)
[![Coverage Status](https://img.shields.io/endpoint?url=https://testillano.github.io/h2agent/coverage/badge.json)](https://testillano.github.io/h2agent/coverage)
[![Ask Me Anything !](https://img.shields.io/badge/Ask%20me-anything-1abc9c.svg)](https://github.com/testillano)
[![Maintenance](https://img.shields.io/badge/Maintained%3F-yes-green.svg)](https://github.com/testillano/h2agent/graphs/commit-activity)
[![CI](https://github.com/testillano/h2agent/actions/workflows/ci.yml/badge.svg)](https://github.com/testillano/h2agent/actions/workflows/ci.yml)
[![Docker Pulls](https://img.shields.io/docker/pulls/testillano/h2agent.svg)](https://github.com/testillano/h2agent/pkgs/container/h2agent)

`H2agent` is a network service agent that enables **mocking HTTP/2 applications** (also HTTP/1.x is supported via `nghttpx` reverse proxy).
It is mainly designed for testing, but could even simulate or complement advanced services.

It is being used intensively in E/// company, as part of testing environment for some telecommunication products.



As a brief **summary**, we could <u>highlight the following features</u>:

* Mock types:

  * Server (unique)
  * Client (multiple clients may be provisioned)
    * Worker pool for parallel request preparation (transforms).
    * CPS-driven dynamics with ramp-up support.
    * Multi-step chain execution (state machine).
    * Pool congestion control (tick discard on saturation).
    * Dispatch latency diagnostics.

* Testing

  * Functional/Component tests:
  * System tests (KPI, High Load, Robustness).
  * Congestion Control (server queue dispatcher and client pool).
  * Validations:
    * Optionally tied to provision with machine states.
    * Sequence validation can be decoupled (order by user preference).
    * Available traffic history inspection (REST API).

* Traffic protocols

  * HTTP/1/2.
  * UDP.

* TLS/SSL support

  * Server
  * Client

* Interfaces

  * Administrative interface (REST API with JSON): update, create and delete items:
    * Vault (with blocking wait / long-poll and SSE streaming support).
    * Datasets (tables of rows loaded from files, for data-driven flows).
    * File manager configuration.
    * UDP events.
    * Schemas (Rx/Tx).
    * Logging system.
    * Traffic classification and provisioning configuration.
    * Client endpoints configuration.
    * Events data (server and clients) summary and inspection, with blocking wait (long-poll) on event states.
    * Events data configuration (global storage, history).
    * Health check endpoint.
    * Memory management (malloc-trim).
    * Client dispatch latency diagnostics (pool saturation monitoring).
  * [Gherkin (BDD)](tools/gherkin): Given/When/Then driver for the REST API.
    * Write mock scenarios in plain English.
    * Dump mode: generate JSON provisions from `.feature` files without a running instance.
  * Prometheus metrics (HTTP/1):
    * Counters by method and result.
    * Gauges and Histograms (response delays, message size for Rx/Tx).
  * Log system (POSIX Levels).
  * Command line:
    * Administrative & traffic interfaces (addresses, ports, security certificates).
    * Server congestion control parameters (workers, maximum workers and maximum queue size).
    * Client worker pool (preparation threads, connections per endpoint, pool max pending).
    * Schema configuration json documents to be referred (traffic validation).
    * Vault json document.
    * Dataset files.
    * File manager configuration.
    * Traffic server configuration (classification and provision).
    * Metrics interface: histogram buckets for server and client and for histogram types.
    * Clients connection behaviour (lazy/active).

* Schema validation

  * Administrative interface.
  * Mock system (Tx/Rx requests).

* Traffic classification

  * Full matching.
  * Regular expression matching.
  * Priority regular expression matching.
  * Query parameters filtering (sort/pass by/ignore).
  * Query parameters delimiters (ampersand/semicolon)

* Programming:

  * User-defined machine state (FSM).
  * Internal events system (data extraction from past events).
  * Vault.
  * Datasets.
  * File system operations.
  * UDP writing operations.
  * Response build (headers, body, status code, delay).
  * Transformation algorithms: thousands of combinations
    * Sources: uri, uri path, query parameters, bodies, request/responses bodies and paths, headers, eraser, math expressions, atomic vault increments, shell commands, random generation (ranges, sets, UUIDs), dataset rows, unix timestamps, strftime formats, sequences, dynamic variables, vaults, constant values, input state (working state), events, files (read).
    * Filters: regular expression captures and regex/replace, url decoding and encoding, base64 encoding and decoding, MessagePack decoding and encoding, array element selection by content, json merge patch, append, prepend, basic arithmetics (sum, multiply), equality, condition variables, differences, json constraints, schema id, date/time parsing (strptime) and formatting (strftime), regex key search, size.
    * Targets: dynamic variables, vaults (plain, typed object, json-string parsing), files (write), response body (as string, integer, unsigned, float, boolean, object and object from json string), UDP through unix socket (write), response body path (as string, integer, unsigned, float, boolean, object and object from json string), headers, status code, response delay, output state, events, stop conditions.
  * Provision references (`#{key}`, `#{<cast type>:key}`): vault values resolved once at provision load, as text (shared regular expressions, constants) or typed (shared object blocks, numbers...), and provision presets (`"#preset"`: an object built from vault objects, its own keys on top).
  * Multipart support.
  * Pseudo-notification mechanism (response delayed by vault condition).

* Performance & Memory:

  * jemalloc with aggressive decay (auto-enabled, prevents glibc fragmentation).
  * Sanitizer support (ASAN/TSAN) for leak detection and race condition analysis.
  * Benchmarking framework with prometheus-based reporting.

* Training:

  * Playground.
  * Demo.
  * Tester.
  * Kata exercises.

* Tools programs:

  * Matching helper.
  * Arash Partow helper (math expressions).
  * HTTP/2 client.
  * UDP server.
  * UDP server to trigger active HTTP/2 client requests.
  * UDP client.
  * Provisions grammar migrator (v1 -> v2).

---

<details>
<summary>Table of Contents</summary>

- [Quick start](#quick-start)
- [Scope](#scope)
- [How can you use it ?](#how-can-you-use-it-)
- [Static linking](#static-linking)
- [Build with Docker](#build-with-docker)
- [Build natively](#build-natively)
- [Testing](#testing)
- [Execution of main agent](#execution-of-main-agent)
- [Execution of matching helper utility](#execution-of-matching-helper-utility)
- [Execution of Arash Partow's helper utility](#execution-of-arash-partows-helper-utility)
- [Execution of h2client utility](#execution-of-h2client-utility)
- [UDP utilities](#udp-utilities)
  - [Execution of udp-server utility](#execution-of-udp-server-utility)
  - [Execution of udp-server-h2client utility](#execution-of-udp-server-h2client-utility)
  - [Execution of udp-client utility](#execution-of-udp-client-utility)
- [Execution of h2agent-migrate utility](#execution-of-h2agent-migrate-utility)
- [Working with unix sockets and docker containers](#working-with-unix-sockets-and-docker-containers)
- [Execution with TLS support](#execution-with-tls-support)
- [Metrics](#metrics)
- [Traces and printouts](#traces-and-printouts)
- [Training](#training)
- [Management interface](#management-interface)
- [Dynamic response delays](#dynamic-response-delays)
- [Reserved Vault Entrys](#reserved-vaults)
- [How it is delivered](#how-it-is-delivered)
- [How it integrates in a service](#how-it-integrates-in-a-service)
- [Troubleshooting](#troubleshooting)
- [Contributing](#contributing)

</details>

---

## Quick start

**Theory**

* An ***[overview](https://testillano.github.io/h2agent/overview/)*** presentation ([source](./docs/overview/index.html)) to show a complete and useful overview of the `h2agent` component architecture.

**Practice**

* Brief exercises to ***[play](./README.md#Play)*** with, showing basic configuration "games" to have a quick overview of project possibilities.
* Tester GUI tool to ***[test](./README.md#Test)*** with, allowing to make quick interactions through traffic and administrative interfaces.
* A ***[demo](./README.md#Demo)*** exercise which presents a basic use case to better understand the project essentials.
* And finally, a ***[kata](./README.md#Kata)*** training to acquire better knowledge of project capabilities.

Bullet list of exercises above, have a growing demand in terms of attention and dedicated time. For that reason, they are presented in the indicated order, facilitating and prioritizing simplicity for the user in the training process.

## Scope

When developing a network service, one often needs to integrate it with other services. However, integrating full-blown versions of such services in a development setup is not always suitable, for instance when they are either heavyweight or not fully developed.

`H2agent` can be used to replace one (or many) of those, which allows development to progress and testing to be conducted in isolation against such a service.

`H2agent` supports HTTP/2 as a network protocol (also HTTP/1.x via proxy) and JSON as a data interchange language.

So, `h2agent` could be used as:

* **Server** mock: fully implemented.
* **Client** mock: fully implemented.

Also, `h2agent` can be configured through **command-line** but also dynamically through an **administrative HTTP/2 interface** (`REST API`). This last feature makes the process a key element within an ecosystem of remotely controlled agents, enabling a reliable and powerful orchestration system to develop all kinds of functional, load and integration tests. So, in summary `h2agent` offers two execution planes:

* **Traffic plane**: application flows.
* **Control plane**: traffic flow orchestration, mocks behavior control and SUT surroundings monitoring and inspection.

Check the [releases](https://github.com/testillano/h2agent/releases) to get latest packages, or read the following sections to build all the artifacts needed to start playing:

## How can you use it ?

`H2agent` process (as well as other project binaries) may be used natively, as a `docker` container, or as part of `kubernetes` deployment.

The easiest way to build the project is using [containers](https://en.wikipedia.org/wiki/LXC) technology (this project uses `docker`): **to generate all the artifacts**, just type the following:

```bash
$ ./build.sh
```

This builds the <u>runtime image</u> and the <u>component test image</u>. Then you will have everything available to run binaries with different modes:

* Run <u>h2agent project image</u> with docker (`./run.sh` script at root directory can also be used):

  ```bash
  $ docker run --rm -it -p 8000:8000 -p 8074:8074 -p 8080:8080 ghcr.io/testillano/h2agent:latest # default entrypoint is h2agent process
  ```

  Exported ports correspond to server defaults: traffic(8000), administrative(8074) and metrics(8080), but of course you could configure your own externals.
  You may override default entrypoint (`/bin/h2agent`) to run another binary packaged (check project `Dockerfile`), for example the simple client utility:

  ```bash
  $ docker run --rm -it --network=host --entrypoint "/bin/h2client" ghcr.io/testillano/h2agent:latest --uri http://localhost:8000/unprovisioned # run in another shell to get response from h2agent server launched above
  ```

  Or any other packaged utility (if you want to lighten the image size, write your own Dockerfile and get what you need):

  ```bash
  $ docker run --rm -it --network=host --entrypoint "/bin/matching-helper" ghcr.io/testillano/h2agent:latest --help
  -or-
  $ docker run --rm -it --network=host --entrypoint "/bin/arashpartow-helper" ghcr.io/testillano/h2agent:latest --help
  -or-
  $ docker run --rm -it --network=host --entrypoint "/bin/h2client" ghcr.io/testillano/h2agent:latest --help
  -or-
  $ docker run --rm -it --network=host --entrypoint "/bin/udp-server" ghcr.io/testillano/h2agent:latest --help
  -or-
  $ docker run --rm -it --network=host --entrypoint "/bin/udp-server-h2client" ghcr.io/testillano/h2agent:latest --help
  -or-
  $ docker run --rm -it --network=host --entrypoint "/bin/udp-client" ghcr.io/testillano/h2agent:latest --help
  -or-
  $ docker run --rm -it --network=host --entrypoint "/bin/h2agent-migrate" ghcr.io/testillano/h2agent:latest --help
  ```

* HTTP/x proxy supporting HTTP/1.0, HTTP/1.1, HTTP/2 and HTTP/2 without HTTP/1.1 Upgrade (prior knowledge as `h2agent` provides), with docker (`./run.sh` script at root directory can also be used with some prepends):

  This proxy, encapsulated within the Docker image, is latent until activated by configuration:
  Proxy front-end ports are configured though environment variables: `H2AGENT_TRAFFIC_PROXY_PORT` (for traffic) and `H2AGENT_ADMIN_PROXY_PORT` (for administration). Proxy back-end ports are also configured, for traffic and administrative interface, by mean `H2AGENT_TRAFFIC_SERVER_PORT` (8000 by default) and `H2AGENT_ADMIN_SERVER_PORT` (8074 by default). Traffic frontend handles requests to the backend port exposed by the `h2agent` traffic server. Likewise, administrative requests are forwarded to the backend port of the `h2agent` administrative server.

  The proxy feature complements `nghttp2 tatsuhiro library` which only provides HTTP/2 protocol without upgrade support from HTTP/1).

  The proxy is `nghttpx` built from the same pinned nghttp2 as the library (`nghttp2_ver` in the `Dockerfile`, with the same patches), not a distribution package: its HTTP/1 behaviour only changes with that version. It accepts HTTP/1.1 with `Content-Length`, chunked and `Expect: 100-continue` bodies, and the `Upgrade: h2c` requests (with or without a body, as libcurl sends them when asked for HTTP/2 on `http`); the component test `ct/src/http1_proxy` checks it.

  Note that:
  `H2AGENT_TRAFFIC_SERVER_PORT` **must be aligned with `--traffic-server-port` h2agent parameter**, or `502 Bad Gateway` error will be obtained.
  `H2AGENT_ADMIN_SERVER_PORT` **must be aligned with `--admin-server-port` h2agent parameter**, or `502 Bad Gateway` error will be obtained.

  Example with proxy enabled for traffic interface (same applies to enable administrative interface, or both of them):

  ```bash
  $ docker run --rm -it -p 8555:8001 -p 8000:8000 -p 8074:8074 -p 8080:8080 -e H2AGENT_TRAFFIC_PROXY_PORT=8001 ghcr.io/testillano/h2agent:latest &

  $ curl -i http://localhost:8555/arbitrary/path # through proxy (same using --http1.0 or --http1.1)
  HTTP/1.1 501 Not Implemented
  Date: <date>
  Transfer-Encoding: chunked
  Via: 2 nghttpx

  $ curl -i --http2 http://localhost:8555/arbitrary/path # through proxy
  HTTP/1.1 101 Switching Protocols
  Connection: Upgrade
  Upgrade: h2c

  HTTP/2 501
  date: <date>
  via: 2 nghttpx

  $ curl -i --http2-prior-knowledge http://localhost:8555/arbitrary/path # through proxy
  HTTP/2 501
  date: <date>
  via: 2 nghttpx

  $ curl -i --http2-prior-knowledge http://localhost:8000/arbitrary/path # directly to h2agent
  HTTP/2 501
  date: <date>
  ```

  This mode is also useful to play with `nginx` balancing capabilities (check this [gist](https://gist.github.com/testillano/3f7ff732850f42a6e7ee625aa182e617)).

* Run within `kubernetes` deployment: corresponding `helm charts` are normally packaged into releases. This is described in ["how it is delivered"](#How-it-is-delivered) section, but in summary, you could do the following:

  ```bash
  $ # helm dependency update helm/h2agent # no dependencies at the moment
  $ helm install h2agent-example helm/h2agent --wait
  $ pod=$(kubectl get pod -l app.kubernetes.io/name=h2agent --no-headers -o name)
  $ kubectl exec ${pod} -c h2agent -- /bin/h2agent --help # run, for example, h2agent help
  ```

  You may enter the pod and play with helpers functions and examples (deployed with the chart under `/opt/utils`) which are anyway, automatically sourced on `bash` shell:

  ```bash
  $ kubectl exec -it ${pod} -- bash
  ```

It is also possible to build the project natively (not using containers) installing all the dependencies on the local host:

```bash
$ ./build-native.sh # installs all deps from source and compiles the project
```

So, you could run `h2agent` (or any other binary available under `build/<build type>/bin`) directly:


* Run <u>project executable</u> natively (standalone):

  ```bash
  $ build/Release/bin/h2agent & # default server at 0.0.0.0 with traffic/admin/prometheus ports: 8000/8074/8080
  ```

  Provide `-h` or `--help` to get **process help** (more information [here](#Execution-of-main-agent)) or execute any other project executable.

  You may also play with project helpers functions and examples:

  ```bash
  $ source tools/helpers.bash # type help in any moment after sourcing
  $ server_example # follow instructions or just source it: source <(server_example)
  $ client_example # follow instructions or just source it: source <(client_example)
  ```


## Static linking

Both build helpers (`build.sh` and `build-native.sh` scripts) allow to force project static link, although this is [not recommended](https://stackoverflow.com/questions/57476533/why-is-statically-linking-glibc-discouraged):

```bash
$ STATIC_LINKING=TRUE ./build.sh --image
- or -
$ STATIC_LINKING=TRUE ./build-native.sh
```

So, you could run binaries regardless if needed libraries are available or not (including `glibc` with all its drawbacks).



## Build with Docker

The project uses a single multi-stage `Dockerfile` with all dependencies built from source. No external builder images are required -- the build is fully self-contained from `ubuntu:24.04`.

### Docker targets

| Target | Produces | Description |
|--------|----------|-------------|
| `deps` | `h2agent_builder` | Toolchain + all libraries installed. Useful for debugging. |
| `build` | (intermediate) | deps + compiled project. Not published. |
| `unit-test` | `h2agent_ut` | Minimal image with only the unit-test binary. |
| `runtime` | `h2agent` | Production image: only binaries (stripped) + runtime deps. |
| `runtime-debug` | `h2agent:<tag>-debug` | Same build as `runtime`, plus the debug info of its binaries and `gdb`. |

### Quick build

```bash
$ ./build.sh --image   # builds runtime image (ghcr.io/testillano/h2agent:latest)
$ ./build.sh --builder # builds only deps stage (ghcr.io/testillano/h2agent_builder:latest)
```

Or directly with Docker:

```bash
$ docker build --target runtime -t h2agent .           # production image
$ docker build --target deps -t h2agent_builder .      # builder image
$ docker build --target unit-test -t h2agent_ut .      # unit test image
```

### Debug image (core analysis)

Release images ship stripped binaries, so a core dump of them gives bare
addresses. Each runtime tag has a `<tag>-debug` companion (e.g. `latest-debug`,
`5.2.0-debug`) built from the same build: identical binaries plus their debug
info (`/usr/lib/debug/.build-id`, matched by build-id) and `gdb`. Either deploy
it in place of the runtime image to reproduce a crash with symbols, or analyze a
core of the runtime image there:

```bash
$ docker run --rm -it -v $(pwd):/cores --entrypoint gdb ghcr.io/testillano/h2agent:5.2.0-debug /bin/h2agent /cores/core
```

The tags must match (`readelf -n /bin/h2agent` shows the build-id in both
images). The editor and `h2load`/`nghttp` are in neither image: use the host
ones (as `benchmark/start.sh` does).

### Pulling pre-built images

Images are available at `github container registry` and `docker hub` for every repository `tag`, and also for master as `latest`:

```bash
$ docker pull ghcr.io/testillano/h2agent:<tag>
```

### Overriding dependency versions

All dependency versions are declared as `ARG` at the top of the `Dockerfile`. Override any version at build time:

```bash
$ docker build --build-arg boost_ver=1.85.0 --target runtime -t h2agent .
- or -
$ boost_ver=1.85.0 ./build.sh --image
```

### Building against a local http2comm

By default the `deps` stage downloads the released `http2comm` (`ert_http2comm_ver` in the `Dockerfile`). To iterate on **unpublished** library changes (e.g. before pushing/tagging a new version), inject your local working tree into the build:

```bash
# From the h2agent repo root. Re-run whenever the library changes.
$ rsync -a --delete \
    --exclude='.git' --exclude='build' --exclude='CMakeCache.txt' --exclude='CMakeFiles' \
    /path/to/http2comm/ deps-local/http2comm/

$ ./build.sh --image   # log shows ">>> Using LOCAL http2comm source"
```

If `deps-local/http2comm/CMakeLists.txt` is present the `deps` stage builds that source instead of the released tarball; otherwise it falls back to the released version, so canonical/CI builds are unaffected. `deps-local/` is git-ignored. Once your change is published, remove `deps-local/http2comm` and bump the version.

### Sanitizer support

```bash
$ SANITIZER=asan build_type=Debug ./build.sh --image   # AddressSanitizer
$ SANITIZER=tsan build_type=Debug ./build.sh --image   # ThreadSanitizer
```

## Build natively

All dependencies are installed from source on the local host. The `build-native.sh` script reads versions from the `Dockerfile` (single source of truth):

```bash
$ ./build-native.sh                          # build everything
$ ./build-native.sh --skip boost nghttp2     # skip already-installed deps
$ ./build-native.sh --only project           # rebuild only h2agent
$ ./build-native.sh -h                       # show all options
```

Environment variables:

```bash
$ BUILD_TYPE=Debug ./build-native.sh         # debug build
$ PREFIX=/opt/local ./build-native.sh        # custom install prefix
$ boost_ver=1.85.0 ./build-native.sh         # override a version
```

Once dependencies are installed, incremental builds are simply:

```bash
$ cmake . && make -j$(nproc)
```

### Requirements

All dependencies and their versions are documented in the `Dockerfile` itself (the `ARG` declarations at the top and the `RUN` steps that install them). The `build-native.sh` script automates the full installation.

### Build

```bash
$ make
```

### Clean

```bash
$ make clean
```

### Documentation

```bash
$ make doc
```

```bash
$ cd docs/doxygen
$ tree -L 1
     .
     ├── Doxyfile
     ├── html
     ├── latex
     └── man
```

### Install

```bash
$ sudo make install
```

Binaries are installed under `/usr/local/bin` by default. Optionally you could specify another prefix for installation:

```bash
$ cmake -DCMAKE_INSTALL_PREFIX=$HOME/applications/http2
$ make install
```

### Uninstall

```bash
$ cat install_manifest.txt | sudo xargs rm
```

## Testing

### Unit test

Check the badge above to know the current coverage level.
You can execute it after project building:

```bash
$ ./ut.sh                        # runs unit-test inside docker (builds image if needed)
$ ./ut.sh --gtest_list_tests     # list available tests
$ ./ut.sh --gtest_filter=Transform_test.ProvisionWithResponseBodyAsString  # run 1 test
$ ./ut.sh --gtest_filter=Transform_test.*  # run 1 suite
```

For native builds, the binary is at `build/Release/bin/unit-test`:

```bash
$ build/Release/bin/unit-test
```

#### Coverage

Coverage reports can be generated using `./tools/coverage.sh`:

```bash
./tools/coverage.sh [ut|ct|all]
```

- `ut`: Unit test coverage only (default for CI)
- `ct`: Component test coverage only (requires Kubernetes cluster)
- `all`: Combined UT + CT coverage (default)

Reports are generated in:
- `coverage/ut/` - Unit test coverage
- `coverage/ct/` - Component test coverage
- `coverage/combined/` - Combined coverage

The script builds Docker images from `Dockerfile.coverage.ut` and `Dockerfile.coverage.ct`, using `lcov` for instrumentation. A `firefox` instance is launched to display the report.

### Component test

Component test is based in `pytest` framework. Just execute `ct/test.sh` to deploy the component test chart. Some cloud-native technologies are required: `docker`, `kubectl`, `minikube` and `helm`, for example:

```bash
$ docker version
Client: Docker Engine - Community
 Version:           20.10.17
 API version:       1.41
 Go version:        go1.17.11
 Git commit:        100c701
 Built:             Mon Jun  6 23:02:56 2022
 OS/Arch:           linux/amd64
 Context:           default
 Experimental:      true

Server: Docker Engine - Community
 Engine:
  Version:          20.10.17
  API version:      1.41 (minimum version 1.12)
  Go version:       go1.17.11
  Git commit:       a89b842
  Built:            Mon Jun  6 23:01:02 2022
  OS/Arch:          linux/amd64
  Experimental:     false
 containerd:
  Version:          1.6.6
  GitCommit:        10c12954828e7c7c9b6e0ea9b0c02b01407d3ae1
 runc:
  Version:          1.1.2
  GitCommit:        v1.1.2-0-ga916309
 docker-init:
  Version:          0.19.0
  GitCommit:        de40ad0

$ kubectl version
Client Version: version.Info{Major:"1", Minor:"22", GitVersion:"v1.22.4", GitCommit:"b695d79d4f967c403a96986f1750a35eb75e75f1", GitTreeState:"clean", BuildDate:"2021-11-17T15:48:33Z", GoVersion:"go1.16.10", Compiler:"gc", Platform:"linux/amd64"}
Server Version: version.Info{Major:"1", Minor:"22", GitVersion:"v1.22.2", GitCommit:"8b5a19147530eaac9476b0ab82980b4088bbc1b2", GitTreeState:"clean", BuildDate:"2021-09-15T21:32:41Z", GoVersion:"go1.16.8", Compiler:"gc", Platform:"linux/amd64"}

$ minikube version
minikube version: v1.23.2
commit: 0a0ad764652082477c00d51d2475284b5d39ceed

$ helm version
version.BuildInfo{Version:"v3.7.1", GitCommit:"1d11fcb5d3f3bf00dbe6fe31b8412839a96b3dc4", GitTreeState:"clean", GoVersion:"go1.16.9"}
```

### Benchmarking test

This test is useful to identify possible memory leaks, process crashes or performance degradation introduced with new fixes or features.

Reference:

* VirtualBox VM with Linux Bionic (Ubuntu 18.04.3 LTS).

* Running on Intel(R) Core(TM) i7-8650U CPU @1.90GHz.

* Memory size: 15GiB.



Load testing is done with [h2load](https://nghttp2.org/documentation/h2load-howto.html) using the helper script `benchmark/start.sh` (check `-h|--help` for more information). Test scenarios are defined as profiles under `benchmark/tests/`, organized by mode:

- `tests/server/<name>/`: benchmarks the h2agent **server** — h2load sends traffic, the monitor tracks the h2agent process.
- `tests/client/<name>/`: benchmarks the h2agent **client** — the h2agent under test sends traffic through client provisions against its own server mock (fixture), the monitor tracks the same process.

Mode is auto-detected from the profile directory. Use `--list` to see available profiles and `--test <name>` to select one (defaults to `default`).

Also, reports are generated as markdown files under the profile's `reports/` subdirectory, including test metadata, resource usage (CPU, RSS) and prometheus counter deltas.

#### Considerations

* `h2agent` could be for example started with 5 worker threads to discard application bottlenecks.
* Add histogram boundaries to better classify internal answer latencies for [metrics](#OAM).
* Data storage is disabled in the script by default to prevent memory from growing and improve server response times (remember that storage shall be kept when provisions require data persistence).
* In general, even with high traffic rates, you could get sneaky snapshots just enabling and then quickly disabling data storage, for example using [function helpers](#Helper-functions): `server_data_configuration --keep-all && server_data_configuration --discard-all`

#### Handling 503 rejections in client mode

When using h2agent as a traffic client against a server under congestion, 503 responses indicate the server cannot sustain the requested rate.

**Breaking the chain on rejection** (detecting the problem):

* **`expectedResponseStatusCode`**: set the expected value (e.g., `201`). If the actual response differs, the step fails (`__core:failed:<inState>:expectedResponseStatusCode`) and the chain ends, unless an [error branch](./docs/api/README.md#error-branch) handles it. Simple and deterministic.
* **`onResponseTransform` with filters**: read `responseStatusCode` as source, apply conditional logic via filters. On mismatch, use `onFilterFail` to set an error `outState`, write diagnostic vaults, or trigger alternative flows. More flexible than the binary kill-switch above.
* **Omit `expectedResponseStatusCode`**: the chain continues regardless of status code. Useful when you want to collect all events for post-hoc analysis without interrupting the flow.

**Managing load under congestion** (mitigating the problem):

* **External rate controller**: monitor the `h2agent_traffic_client_observed_responses_received_counter{status_code="503"}` metric and adjust the trigger rate dynamically (e.g., a PID loop that reduces CPS when rejection rate exceeds a threshold, or compensates effective load by increasing rate to offset rejections).
* **Tiered rate ramp**: start at low rate and increase stepwise, measuring sustainable throughput at each plateau. Stop when 503 rate exceeds acceptable threshold -- this measures Engineering Capacity (EC).
* **Long ramp-up**: increase rate gradually over time to let the server warm up and stabilize, reducing transient rejections during rate transitions.



So you may start the process, again, natively or using docker:

```bash
$ OPTS=(--verbose --prometheus-response-delay-seconds-histogram-boundaries "100e-6,200e-6,300e-6,400e-6,1e-3,5e-3,10e-3,20e-3")
$ build/Release/bin/h2agent "${OPTS[@]}" # native executable
- or -
$ docker run --rm -it --network=host -v $(pwd -P):$(pwd -P) ghcr.io/testillano/h2agent:latest "${OPTS[@]}" # docker
- or -
$ XTRA_ARGS="-v $(pwd -P):$(pwd -P)" ./run.sh # benchmark options are provided within run.sh script
```

In other shell we launch the benchmark test:

```bash
$ benchmark/start.sh --list

Available test profiles:

  [server]
    default                      Representative mix: vault, regexReplace, timestamp, variable chaining and math.
    ipv4-with-regexreplace       IPv4 construction from phone number using regexReplace filter.
    ipv4-with-split              IPv4 construction from phone number using Split filter.
    legacy                       Original benchmark provision: large JSON response body with file I/O.
    light                        Minimal echo: server returns a static JSON body with no transforms.

  [client]
    default                      3-step order flow (create, update, delete) against a server mock.

$ benchmark/start.sh -y


Test profile: default [server]
Description:  Representative mix: JSON response with vault, regexReplace URI extraction, timestamp, variable chaining and math expression. No file I/O.
Method:       POST
URI:          /app/v1/load-test/id-21
Body:         {"id":"1a8b8863","name":"Ada Lovelace","age":198}
Headers:      {"content-type":"application/json"}

Input File manager configuration to enable read cache (true|false)
 (or set 'H2AGENT__FILE_MANAGER_ENABLE_READ_CACHE_CONFIGURATION' to be non-interactive) [true]:
true

Input Server configuration to ignore request body (true|false)
 (or set 'H2AGENT__SERVER_TRAFFIC_IGNORE_REQUEST_BODY_CONFIGURATION' to be non-interactive) [false]:
false

Input Server configuration to perform dynamic request body allocation (true|false)
 (or set 'H2AGENT__SERVER_TRAFFIC_DYNAMIC_REQUEST_BODY_ALLOCATION_CONFIGURATION' to be non-interactive) [false]:
false

Input Server data storage configuration (discard-all|discard-history|keep-all)
 (or set 'H2AGENT__DATA_STORAGE_CONFIGURATION' to be non-interactive) [discard-all]:
discard-all

Input Server data purge configuration (enable-purge|disable-purge)
 (or set 'H2AGENT__DATA_PURGE_CONFIGURATION' to be non-interactive) [disable-purge]:
disable-purge

Input H2agent endpoint address
 (or set 'H2AGENT__BIND_ADDRESS' to be non-interactive) [0.0.0.0]:
0.0.0.0

Input H2agent response delay in milliseconds
 (or set 'H2AGENT__RESPONSE_DELAY_MS' to be non-interactive) [0]:
0
starting benchmark...
spawning thread #0: 1 total client(s). 100000 total requests
Application protocol: h2c
progress: 10% done
progress: 20% done
progress: 30% done
progress: 40% done
progress: 50% done
progress: 60% done
progress: 70% done
progress: 80% done
progress: 90% done
progress: 100% done

finished in 784.31ms, 127501.09 req/s, 133.03MB/s
requests: 100000 total, 100000 started, 100000 done, 100000 succeeded, 0 failed, 0 errored, 0 timeout
status codes: 100000 2xx, 0 3xx, 0 4xx, 0 5xx
traffic: 104.34MB (109407063) total, 293.03KB (300058) headers (space savings 95.77%), 102.33MB (107300000) data
                     min         max         mean         sd        +/- sd
time for request:      230us     11.70ms       757us       215us    91.98%
time for connect:      136us       136us       136us         0us   100.00%
time to 1st byte:     1.02ms      1.02ms      1.02ms         0us   100.00%
req/s           :  127529.30   127529.30   127529.30        0.00   100.00%

real    0m0,790s
user    0m0,217s
sys     0m0,073s
+ set +x

Report generated: benchmark/tests/default/reports/20260314_001500_h2load.md
```

## Execution of main agent

### Command line

You may take a look to `h2agent` command line by just typing the build path, for example for `Release` target using native executable:

<details>
<summary>h2agent --help</summary>

```bash
$ build/Release/bin/h2agent --help
h2agent - HTTP/2 Agent service

Usage: h2agent [options]

Options:

[--name <name>]
  Application/process name. Used in prometheus metrics 'source' label. Defaults to 'h2agent'.

[-l|--log-level <Debug|Informational|Notice|Warning|Error|Critical|Alert|Emergency>]
  Set the logging level; defaults to warning.

[-v|--verbose]
  Output log traces on console.

[--ipv6]
  IP stack configured for IPv6. Defaults to IPv4.

[-b|--bind-address <address>]
  Servers local bind <address> (admin/traffic/prometheus); defaults to '0.0.0.0' (ipv4) or '::' (ipv6).

[-a|--admin-port <port>]
  Admin local <port>; defaults to 8074.

[-p|--traffic-server-port <port>]
  Traffic server local <port>; defaults to 8000. Set '0' (or negative) to
  disable (mock server service is enabled by default).

[-m|--traffic-server-api-name <name>]
  Traffic server API name; defaults to empty.

[-n|--traffic-server-api-version <version>]
  Traffic server API version; defaults to empty.

[-w|--traffic-server-worker-threads <threads>]
  Number of traffic server worker threads; defaults to 1 (inline processing,
  no queue dispatcher). When set to 1, requests are processed directly within
  the nghttp2 I/O thread, which is optimal for fast provisions (e.g. regex
  matching with static responses). When set above 1, a queue dispatcher model
  is activated: I/O threads enqueue requests and worker threads process them
  asynchronously. This helps when provision logic is slow (response delays,
  file I/O, etc.) as it keeps I/O threads responsive. For trivial logic, the
  dispatch overhead may negate any benefit.

[--admin-server-worker-threads <threads>]
  Number of admin server worker threads; defaults to 33 (max waiters + 1).
  Higher values allow more concurrent blocking wait requests on global
  variables. Blocked threads consume no CPU (condition variable sleep).

[--traffic-server-max-worker-threads <threads>]
  Maximum number of worker threads; defaults to '--traffic-server-worker-threads'.
  When set higher, additional threads are created on demand to handle traffic
  spikes. Only effective when queue dispatcher is active (workers > 1).

[-t|--traffic-server-io-threads <threads>]
  Number of nghttp2 traffic server I/O threads; defaults to 1.
  Connections are assigned to threads round-robin, so multiple
  threads only help when multiple client connections are used.
  Admin server hardcodes 1 nghttp2 thread(s).

[--traffic-server-queue-dispatcher-max-size <size>]
  The queue dispatcher model (which is activated for more than 1 server worker)
  schedules a initial number of threads which could grow up to a maximum value
  (given by '--traffic-server-max-worker-threads').
  Optionally, a basic congestion control algorithm can be enabled by mean providing
  a non-negative value to this parameter. When the queue size grows due to lack of
  consumption capacity, a service unavailable error (503) will be answered skipping
  context processing when the queue size reaches the value provided; defaults to -1,
  which means that congestion control is disabled.

[-k|--traffic-server-key <path file>]
  Path file for traffic server key to enable SSL/TLS; insecured by default.

[-d|--traffic-server-key-password <password>]
  When using SSL/TLS this may provided to avoid 'PEM pass phrase' prompt at process
  start.

[-c|--traffic-server-crt <path file>]
  Path file for traffic server crt to enable SSL/TLS; insecured by default.

[--traffic-server-ca <path file>]
  Path file for the CA (PEM) that signs the client certificates: the traffic server
  requires and verifies them (mutual TLS), refusing clients without a certificate
  signed by it. Needs key (-k|--traffic-server-key) and crt (-c|--traffic-server-crt).
  Not applied to the admin interface (-s|--secure-admin). No client verification by
  default.

[-s|--secure-admin]
  When key (-k|--traffic-server-key) and crt (-c|--traffic-server-crt) are provided,
  only traffic interface is secured by default. This option secures admin interface
  reusing traffic configuration (key/crt/password).

[--schema <path file>]
  Path file for optional startup schema configuration.

[--vault <path file>]
  Path file for optional startup vault(s) configuration.

[--dataset <path file>[:decode]]
  Path file for an optional startup dataset (rows read by the 'dataset' source),
  with the id of its basename without extension. With ':decode', every value is
  percent-decoded at load time. This parameter can occur multiple times.

[--traffic-server-matching <path file>]
  Path file for optional startup traffic server matching configuration.

[--traffic-server-provision <path file>]
  Path file for optional startup traffic server provision configuration.

[--traffic-client-endpoint <path file>]
  Path file for optional startup traffic client endpoint configuration.

[--traffic-client-provision <path file>]
  Path file for optional startup traffic client provision configuration.

[--traffic-server-ignore-request-body]
  Ignores traffic server request body reception processing as optimization in
  case that its content is not required by planned provisions (enabled by default).

[--traffic-server-dynamic-request-body-allocation]
  When data chunks are received, the server appends them into the final request body.
  In order to minimize reallocations over internal container, a pre reserve could be
  executed (by design, the maximum received request body size is allocated).
  Depending on your traffic profile this could be counterproductive, so this option
  disables the default behavior to do a dynamic reservation of the memory.

[--discard-data]
  Disables data storage for events processed (enabled by default).
  This invalidates some features like FSM related ones (in-state, out-state)
  or event-source transformations.
  This affects to both mock server-data and client-data storages,
  but normally both containers will not be used together in the same process instance.

[--discard-data-key-history]
  Disables data key history storage (enabled by default).
  Only latest event (for each key '[client endpoint/]method/uri')
  will be stored and will be accessible for further analysis.
  This limits some features like FSM related ones (in-state, out-state)
  or event-source transformations or client triggers.
  Implicitly disabled by option '--discard-data'.
  Ignored for server-unprovisioned events (for troubleshooting purposes).
  This affects to both mock server-data and client-data storages,
  but normally both containers will not be used together in the same process instance.

[--disable-purge]
  Skips events post-removal when a provision on 'purge' state is reached (enabled by default).

  This affects to both mock server-data and client-data purge procedures,
  but normally both flows will not be used together in the same process instance.

  In server mode, purge clears events for the current data key (method + URI).
  In client mode, purge clears all events accumulated during the entire state chain,
  where each step typically targets a different method+URI (see docs/api/README.md).

[--prometheus-port <port>]
  Prometheus local <port>; defaults to 8080.

[--prometheus-response-delay-seconds-histogram-boundaries <comma-separated list of doubles>]
  Bucket boundaries for response delay seconds histogram; no boundaries are defined by default.
  Scientific notation is allowed, i.e.: "100e-6,200e-6,300e-6,400e-6,1e-3,5e-3,10e-3,20e-3".
  This affects to both mock server and client processing time values, but normally both flows
  will not be used together in the same process instance. On the server, it's primarily aimed
  at controlling local bottlenecks, so it makes more sense to use it on the client endpoint.

[--prometheus-message-size-bytes-histogram-boundaries <comma-separated list of doubles>]
  Bucket boundaries for Rx/Tx message size bytes histogram; no boundaries are defined by default.
  This affects to both mock 'server internal/client external' message size values,
  but normally both flows will not be used together in the same process instance.

[--disable-metrics]
  Disables prometheus scrape port (enabled by default).

[--long-term-files-close-delay-usecs <microseconds>]
  Close delay after write operation for those target files with constant paths provided.
  Normally used for logging files: we should have few of them. By default, 1000000
  usecs are configured. Delay is useful to avoid I/O overhead under normal conditions.
  Zero value means that close operation is done just after writting the file.

[--short-term-files-close-delay-usecs <microseconds>]
  Close delay after write operation for those target files with variable paths provided.
  Normally used for provision debugging: we could have multiple of them. Traffic rate
  could constraint the final delay configured to avoid reach the maximum opened files
  limit allowed. By default, it is configured to 0 usecs.
  Zero value means that close operation is done just after writting the file.

[--remote-servers-lazy-connection]
  By default connections are performed when adding client endpoints.
  This option configures remote addresses to be connected on demand.

[--traffic-client-connections <connections>]
  Number of HTTP/2 connections per client endpoint; defaults to 1.
  Each connection is independent. A single HTTP/2 connection already
  multiplexes thousands of concurrent streams, so increasing this is
  rarely needed. Only useful when a single connection saturates its
  I/O thread (very high throughput with large bodies).
  Note: this does NOT parallelize transforms — use
  --traffic-client-worker-threads for CPU parallelism.

[--traffic-client-worker-threads <threads>]
  Worker pool for client request preparation; defaults to 'nproc'.
  Decouples the CPS timer from transform execution: the timer thread
  only increments the sequence and enqueues work, while worker threads
  execute transforms (JSON build, regex, math, vault) and dispatch
  asyncSend. Chain continuations (next step after response) are also
  posted here, freeing HTTP/2 I/O threads.
  This is the main knob for scaling client-mode throughput.

[--traffic-client-pool-max-pending <size>]
  Maximum pending dispatches in the worker pool; defaults to 0 (unlimited).
  When the pool queue exceeds this limit, new ticks are discarded to
  prevent unbounded backlog and cascading timeouts. Chain continuations
  are never discarded. Monitor via GET /admin/v2/client/dispatch-latency
  (pending and discarded counters) and the prometheus metric
  h2agent_traffic_client_discarded_dispatches_counter.

[-V|--version]
  Program version.

[-h|--help]
  This help.

Typical use cases:

  Mock server (fast static responses):
    h2agent [--traffic-server-io-threads <N>]
    Default settings are optimal. Use '-t <N>' with N matching the number
    of client connections to distribute I/O load across threads.

  Mock server (simulated latency or heavy transforms):
    h2agent -w <N> [--traffic-server-max-worker-threads <M>]
    Workers handle slow provisions without blocking I/O threads.
    Add '--traffic-server-queue-dispatcher-max-size <S>' to enable
    congestion control (503 responses when queue exceeds S).

  Traffic client (load generator):
    h2agent --traffic-server-port 0
    Disable server with port 0. Preparation threads default to 'nproc',
    parallelizing transforms across all cores. Add
    '--traffic-client-connections <N>' only if a single HTTP/2
    connection per endpoint becomes an I/O bottleneck.

  Benchmark:
    h2agent --verbose --prometheus-response-delay-seconds-histogram-boundaries
      "100e-6,200e-6,300e-6,400e-6,1e-3,5e-3,10e-3,20e-3"
    Enables detailed latency histograms for performance analysis.
```

</details>

## Execution of matching helper utility

This utility could be useful to test regular expressions before putting them at provision objects (`requestUri` or transformation filters which use regular expressions).

### Command line

You may take a look to `matching-helper` command line by just typing the build path, for example for `Release` target using native executable:

<details>
<summary>matching-helper --help</summary>

```bash
$ build/Release/bin/matching-helper --help
Usage: matching-helper [options]

Options:

-r|--regex <value>
  Regex pattern value to match against.

-t|--test <value>
  Test string value to be matched.

[-f|--fmt <value>]
  Optional regex-replace output format.

[-h|--help]
  This help.

Examples:
   matching-helper --regex "https://(\w+).(com|es)/(\w+)/(\w+)" \
                   --test "https://github.com/testillano/h2agent" --fmt 'User: $3; Project: $4'
   matching-helper --regex "(/foo/id-[0-9]+%7C)([0-9]{10})" --test "/foo/id-1%7C0123456789" --fmt '$2'
   matching-helper --regex "1|3|5|9" --test 2

Server uris are matched as received (not decoded): test the path as it travels,
e.g. '%7C' for an encoded '|', which needs no regex escaping.
```

</details>

Execution example:

```bash
$ build/Release/bin/matching-helper --regex "(/foo/id-[0-9]+%7C)([0-9]{10})" --test "/foo/id-1%7C0123456789" --fmt '$2'

Regex: (/foo/id-[0-9]+%7C)([0-9]{10})
Test:  /foo/id-1%7C0123456789
Fmt:   $2

Match result: true
Fmt result  : 0123456789
```

## Execution of Arash Partow's helper utility

This utility could be useful to test [Arash Partow's](https://github.com/ArashPartow/exprtk) mathematical expressions before putting them at provision objects (`math.*` source).

### Command line

You may take a look to `arashpartow-helper` command line by just typing the build path, for example for `Release` target using native executable:

<details>
<summary>arashpartow-helper --help</summary>

```bash
$ build/Release/bin/arashpartow-helper --help
Usage: arashpartow-helper [options]

Options:

-e|--expression <value>
  Expression to be calculated.

[-h|--help]
  This help.

Examples:
   arashpartow-helper --expression "(1+sqrt(5))/2"
   arashpartow-helper --expression "404 == 404"
   arashpartow-helper --expression "cos(3.141592)"

Arash Partow help: https://raw.githubusercontent.com/ArashPartow/exprtk/master/readme.txt
```

</details>

Execution example:

```bash
$ build/Release/bin/arashpartow-helper --expression "404 == 404"

Expression: 404 == 404

Result: 1
```

## Execution of h2client utility

This utility could be useful to test simple HTTP/2 requests.

### Command line

You may take a look to `h2client` command line by just typing the build path, for example for `Release` target using native executable:

<details>
<summary>h2client --help</summary>

```bash
$ build/Release/bin/h2client --help
Usage: h2client [options]

Options:

-u|--uri <value>
 URI to access.

[-l|--log-level <Debug|Informational|Notice|Warning|Error|Critical|Alert|Emergency>]
  Set the logging level; defaults to warning.

[-v|--verbose]
  Output log traces on console.

[-t|--timeout-milliseconds <value>]
  Time in milliseconds to wait for requests response. Defaults to 5000.

[-m|--method <POST|GET|PUT|DELETE|HEAD|PATCH|OPTIONS>]
  Request method. Defaults to 'GET'.

[--header <value>]
  Header in the form 'name:value'. This parameter can occur multiple times.

[-b|--body <value>]
  Plain text for request body content.

[--secure]
 Use secure connection.

[--rc-probe]
  Forwards HTTP status code into equivalent program return code.
  So, any code greater than or equal to 200 and less than 400
  indicates success and will return 0 (1 in other case).
  This allows to use the client as HTTP/2 command probe in
  kubernetes where native probe is only supported for HTTP/1.

[-h|--help]
  This help.

Examples:
   h2client --timeout 1 --uri http://localhost:8000/book/8472098362
   h2client --method POST --header "content-type:application/json" --body '{"foo":"bar"}' --uri http://localhost:8000/data
```

</details>

Execution example:

```bash
$ build/Release/bin/h2client --timeout 1 --uri http://localhost:8000/book/8472098362

Client endpoint:
   Secure connection: false
   Host:   localhost
   Port:   8000
   Method: GET
   Uri: http://localhost:8000/book/8472098362
   Path:   book/8472098362
   Timeout for responses (ms): 5000


 Response status code: 200
 Response body: {"author":"Ludwig von Mises"}
 Response headers: [date: Sun, 27 Nov 2022 18:58:32 GMT]
```

## UDP utilities

> **Note:** Since `h2agent` now supports native HTTP/2 client capabilities and the `clientProvision` target (which triggers outgoing HTTP/2 flows directly from server transformations), most functional testing scenarios that previously required the UDP channel can be solved entirely within `h2agent`. The UDP tools below are primarily useful for **benchmarking** (controlled-rate load generation via `udp-client` + `udp-server-h2client`) and for **integration with external non-HTTP systems** that need to react to `h2agent` events through the `udpSocket.*` target. Among them, `udp-server-h2client` remains the most versatile, as it bridges UDP events to HTTP/2 requests towards isolated services.

## Execution of udp-server utility

This utility could be useful to test UDP messages sent by `h2agent` (`udpSocket.*` target).
You can also use netcat in bash, to generate messages easily:

```bash
echo -n "<message here>" | nc -u -q0 -w1 -U /tmp/udp.sock
```

### Command line

You may take a look to `udp-server` command line by just typing the build path, for example for `Release` target using native executable:

<details>
<summary>udp-server --help</summary>

```bash
$ build/Release/bin/udp-server --help
Usage: udp-server [options]

Options:

-k|--udp-socket-path <value>
  UDP unix socket path.

[-e|--print-each <value>]
  Print messages each specific amount (must be positive). Defaults to 1.
  Setting datagrams estimated rate should take 1 second/printout and output
  frequency gives an idea about UDP receptions rhythm.

[-h|--help]
  This help.

Examples:
   udp-server --udp-socket-path /tmp/udp.sock

To stop the process you can send UDP message 'EOF':
   echo -n EOF | nc -u -q0 -w1 -U /tmp/udp.sock
```

</details>

Execution example:

```bash
$ build/Release/bin/udp-server --udp-socket-path /tmp/udp.sock

Path: /tmp/udp.sock
Print each: 1 message(s)

Remember:
 To stop process: echo -n EOF | nc -u -q0 -w1 -U /tmp/udp.sock


Waiting for UDP messages...

<timestamp>                         <sequence>      <udp datagram>
___________________________________ _______________ _______________________________
2023-08-02 19:16:36.340339 GMT      0               555000000
2023-08-02 19:16:37.340441 GMT      1               555000001
2023-08-02 19:16:38.340656 GMT      2               555000002

Exiting (EOF received) !
```

## Execution of udp-server-h2client utility

This utility could be useful to test UDP messages sent by `h2agent` (`udpSocket.*` target).
You can also use netcat in bash, to generate messages easily:

```bash
echo -n "<message here>" | nc -u -q0 -w1 -U /tmp/udp.sock
```

The difference with previous `udp-server` utility, is that this can trigger actively HTTP/2 requests for every UDP reception.
This makes possible coordinate actions between `h2agent` acting as a server, to create outgoing requests linked to its receptions through the UDP channel served in this external tool.
Powerful parsing capabilities allow to create any kind of request dynamically using patterns `@{udp[.n]}` for uri, headers and body configured.
Prometheus metrics are also available to measure the HTTP/2 performance towards the remote server (check it by mean, for example: `curl http://0.0.0.0:8081/metrics`).

### Command line

You may take a look to `udp-server-h2client` command line by just typing the build path, for example for `Release` target using native executable:

<details>
<summary>udp-server-h2client --help</summary>

```bash
$ build/Release/bin/udp-server-h2client --help
Usage: udp-server-h2client [options]

Options:

UDP server will trigger one HTTP/2 request for every reception, replacing optionally
certain patterns on method, uri, headers and/or body provided. Implemented patterns:
following:

   @{udp}:      replaced by the whole UDP datagram received.
   @{udp8}:     selects the 8 least significant digits in the UDP datagram, and may
                be used to build valid IPv4 addresses for a given sequence.
   @{udp.<n>}:  UDP datagram received may contain a pipe-separated list of tokens
                and this pattern will be replaced by the nth one.
   @{udp8.<n>}: selects the 8 least significant digits in each part if exists.

To stop the process you can send UDP message 'EOF'.
To print accumulated statistics you can send UDP message 'STATS' or stop/interrupt the process.

[--name <name>]
  Application/process name. Used in prometheus metrics 'source' label. Defaults to 'udp-server-h2client'.

-k|--udp-socket-path <value>
  UDP unix socket path.

[-o|--udp-output-socket-path <value>]
  UDP unix output socket path. Written for every response received. This socket must be previously created by UDP server (bind()).
  Try this bash recipe to create an UDP server socket (or use another udp-server-h2client instance for that):
     $ path="/tmp/udp2.sock"
     $ rm -f ${path}
     $ socat -lm -ly UNIX-RECV:"${path}" STDOUT

[--udp-output-value <value>]
  UDP datagram to be written on output socket, for every response received. By default,
  original received datagram is used (@{udp}). Same patterns described above are valid for this parameter.

[-w|--workers <value>]
  Number of worker threads to post outgoing requests and manage asynchronous timers (timeout, pre-delay).
  Defaults to system hardware concurrency (8), however 2 could be enough.

[-e|--print-each <value>]
  Print UDP receptions each specific amount (must be positive). Defaults to 1.
  Setting datagrams estimated rate should take 1 second/printout and output
  frequency gives an idea about UDP receptions rhythm.

[-l|--log-level <Debug|Informational|Notice|Warning|Error|Critical|Alert|Emergency>]
  Set the logging level; defaults to warning.

[-v|--verbose]
  Output log traces on console.

[-t|--timeout-milliseconds <value>]
  Time in milliseconds to wait for requests response. Defaults to 5000.

[-d|--send-delay-milliseconds <value>]
  Time in seconds to delay before sending the request. Defaults to 0.
  It also supports negative values which turns into random number in
  the range [0,abs(value)].

[-m|--method <value>]
  Request method. Defaults to 'GET'. After optional parsing, should be one of:
  POST|GET|PUT|DELETE|HEAD|PATCH|OPTIONS.

-u|--uri <value>
 URI to access.

[--header <value>]
  Header in the form 'name:value'. This parameter can occur multiple times.

[-b|--body <value>]
  Plain text for request body content.

[--secure]
 Use secure connection.

[--prometheus-bind-address <address>]
  Prometheus local bind <address>; defaults to 0.0.0.0.

[--prometheus-port <port>]
  Prometheus local <port>; defaults to 8081. Value of -1 disables metrics.

[--prometheus-response-delay-seconds-histogram-boundaries <comma-separated list of doubles>]
  Bucket boundaries for response delay seconds histogram; no boundaries are defined by default.
  Scientific notation is allowed, i.e.: "100e-6,200e-6,300e-6,400e-6,1e-3,5e-3,10e-3,20e-3".

[--prometheus-message-size-bytes-histogram-boundaries <comma-separated list of doubles>]
  Bucket boundaries for Tx/Rx message size bytes histogram; no boundaries are defined by default.

[-h|--help]
  This help.

Examples:
   udp-server-h2client --udp-socket-path /tmp/udp.sock --print-each 1000 --timeout-milliseconds 1000 --uri http://0.0.0.0:8000/book/@{udp} --body "ipv4 is @{udp8}"
   udp-server-h2client --udp-socket-path /tmp/udp.sock --print-each 1000 --method POST --uri http://0.0.0.0:8000/data --header "content-type:application/json" --body '{"book":"@{udp}"}'

   To provide body from file, use this trick: --body "$(jq -c '.' long-body.json)"
```

</details>

Execution example:

```bash
$ build/Release/bin/udp-server-h2client -k /tmp/udp.sock -t 3000 -d -300 -u http://0.0.0.0:8000/data --header "content-type:application/json" -b '{"foo":"@{udp}"}'

Application/process name: udp-server-h2client
UDP socket path: /tmp/udp.sock
Workers: 80
Print each: 1 message(s)
Log level: Warning
Verbose (stdout): false
Workers: 10
Maximum workers: 40
Congestion control is disabled
Prometheus local bind address: 0.0.0.0
Prometheus local port: 8081
Client endpoint:
   Secure connection: false
   Host:   0.0.0.0
   Port:   8000
   Method: GET
   Uri: http://0.0.0.0:8000/data
   Path:   data
   Headers: [content-type: application/json]
   Body: {"foo":"@{udp}"}
   Timeout for responses (ms): 3000
   Send delay for requests (ms): random in [0,300]
   Builtin patterns used: @{udp}

Remember:
 To get prometheus metrics:       curl http://localhost:8081/metrics
 To send ad-hoc UDP message:      echo -n <data> | nc -u -q0 -w1 -U /tmp/udp.sock
 To print accumulated statistics: echo -n STATS  | nc -u -q0 -w1 -U /tmp/udp.sock
 To stop process:                 echo -n EOF    | nc -u -q0 -w1 -U /tmp/udp.sock


Waiting for UDP messages...

<timestamp>                         <sequence>      <udp datagram>                  <accumulated status codes>
___________________________________ _______________ _______________________________ ___________________________________________________________
2023-08-02 19:16:36.340339 GMT      0               555000000                       0 2xx, 0 3xx, 0 4xx, 0 5xx, 0 timeouts, 0 connection errors
2023-08-02 19:16:37.340441 GMT      1               555000001                       1 2xx, 0 3xx, 0 4xx, 0 5xx, 0 timeouts, 0 connection errors
2023-08-02 19:16:38.340656 GMT      2               555000002                       2 2xx, 0 3xx, 0 4xx, 0 5xx, 0 timeouts, 0 connection errors

Exiting (EOF received) !

status codes: 3 2xx, 0 3xx, 0 4xx, 0 5xx, 0 timeouts, 0 connection errors
```

## Execution of udp-client utility

This utility could be useful to test `udp-server`, and specially, `udp-server-h2client` tool.
You can also use netcat in bash, to generate messages easily, but this tool provide high load. This tool manages a monotonically increasing sequence within a given range, and allow to parse it over a pattern to build the datagram generated. Even, we could provide a list of patterns which will be randomized.
Although we could launch multiple UDP clients towards the UDP server (such server must be unique due to non-oriented connection nature of UDP protocol), it is probably unnecessary: this client is fast enough to generate the required load.

### Command line

You may take a look to `udp-client` command line by just typing the build path, for example for `Release` target using native executable:

<details>
<summary>udp-client --help</summary>

```bash
$ build/Release/bin/udp-client --help
Usage: udp-client [options]

Options:

-k|--udp-socket-path <value>
  UDP unix socket path.

[--eps <value>]
  Events per second. Floats are allowed (0.016667 would mean 1 tick per minute),
  negative number means unlimited (depends on your hardware) and 0 is prohibited.
  Defaults to 1.

[-r|--rampup-seconds <value>]
  Rampup seconds to reach 'eps' linearly. Defaults to 0.
  Only available for speeds over 1 event per second.

[-i|--initial <value>]
  Initial value for datagram. Defaults to 0.

[-f|--final <value>]
  Final value for datagram. Defaults to unlimited.

[--template <value>]
  Template to build UDP datagram (patterns '@{seq}' and '@{seq[<+|-><integer>]}'
  will be replaced by sequence number and shifted sequences respectively).
  Defaults to '@{seq}'.
  This parameter can occur multiple times to create a random set. For example,
  passing '--template foo --template foo --template bar', there is a probability
  of 2/3 to select 'foo' and 1/3 to select 'bar'.

[-e|--print-each <value>]
  Print messages each specific amount (must be positive). Defaults to 1.

[-h|--help]
  This help.

Examples:
   udp-client --udp-socket-path /tmp/udp.sock --eps 3500 --initial 555000000 --final 555999999 --template "foo/bar/@{seq}"
   udp-client --udp-socket-path /tmp/udp.sock --eps 3500 --initial 555000000 --final 555999999 --template "@{seq}|@{seq-8000}"
   udp-client --udp-socket-path /tmp/udp.sock --final 0 --template STATS # sends 1 single datagram 'STATS' to the server

To stop the process, just interrupt it.
```

</details>

Execution example:

```bash
$ build/Release/bin/udp-client --udp-socket-path /tmp/udp.sock --eps 1000 --initial 555000000 --print-each 1000

Path: /tmp/udp.sock
Print each: 1 message(s)
Range: [0, 18446744073709551615]
Pattern: @{seq}
Events per second: 1000
Rampup (s): 0


Generating UDP messages...

<timestamp>                         <time(s)> <sequence>      <udp datagram>
___________________________________ _________ _______________ _______________________________
2023-08-02 19:16:36.340339 GMT      0         0               555000000
2023-08-02 19:16:37.340441 GMT      1         1000            555000999
2023-08-02 19:16:38.340656 GMT      2         2000            555001999
...

```

## Execution of h2agent-migrate utility

This utility converts provisions written for the transformation grammar v1 (`"source": "request.body./a"`, `"target": "response.body.json.integer./n"`) into grammar v2 (`"from": {"source": "requestBody", "path": "/a"}`, `"filter": [{"op": "cast", "type": "integer"}]`, `"to": {"target": "responseBody", "path": "/n"}`). It is a syntax-only conversion: each v2 rule behaves as its v1 origin, except that variables and vaults keep the json type of their values (see [store values](./docs/developers/GrammarV2.md#store-values)). The exact mapping is documented in [GrammarV2.md](./docs/developers/GrammarV2.md), and every change from 4.x to 5.0.0 (API and grammar, with before/after examples) in the [migration guide](./docs/MigrationGuide.md).

It also scans directories for v1 leftovers (`/admin/v1` references, v1 provision files and v1 rules embedded in scripts or tests), and for the 5.0-5.2 items removed in 5.3.0 (`stop` targets, the `vault/<key>/wait` path form and the former unexpected response status code counter) and the 5.3.0 items changed in 5.4.0 (client error branches `__core:failed:<x>`, user states with `:` and server uris written decoded), so test suites can be migrated before upgrading. With `--encode-uri` it rewrites the server uris of a provisions file in their received (encoded) form.

### Command line

You may take a look to `h2agent-migrate` command line by just typing the build path, for example for `Release` target using native executable:

<details>
<summary>h2agent-migrate --help</summary>

```bash
$ build/Release/bin/h2agent-migrate --help
Usage: h2agent-migrate [options]

Options:

-i|--in <file|->
  Provisions file to convert (server or client; a single provision or an array).
  Use '-' to read from standard input. Only 'transform' and 'onResponseTransform'
  rules are rewritten; any other field is kept untouched and in order.

[-o|--out <file|->]
  Output file; defaults to standard output ('-'). It may be the input file.

[-r|--reverse]
  Convert v2 into v1 instead (diagnostics). Only the v2 subset with a v1
  equivalent is accepted.

[-e|--encode-uri <characters>]
  With '--in': percent-encode the given characters in the path part of the
  server uris (h2agent 5.4.0 compares the uri as received, not decoded):
  server provision 'requestUri', server matching 'rgx', 'serverEvent'
  'requestUri'/'requestUriStartsWith', foreign 'outState' 'uri', and the 'rgx'
  of 'regexCapture'/'regexReplace' over 'requestUri'/'requestUriPath'. The
  query part, '@{...}' and '#{...}' are kept; in a regular expression an
  escaped character ('\|') is encoded, a metacharacter is not. Client
  provision uris are not touched. '%' turns '%3B' into '%253B' (the wire form
  of a double encoding). v1 rules are converted first; v2 ones are kept.
  Give every character in one run ('%|'): a later '%' run would encode the
  '%' written by an earlier one ('%7C' -> '%257C').

-s|--scan <directory|file>
  Report v1 leftovers: '/admin/v1' references, json files holding v1 provisions
  and v1 rule literals embedded in scripts or tests; and h2agent 5.0-5.2 items
  removed in 5.3.0: 'stop' targets (use 'break', or 'fail' for a failure), the
  'vault/<key>/wait' path form and the former unexpected response status code
  counter; and h2agent 5.3.0 items changed in 5.4.0: client error branches
  '__core:failed:<x>' (a reason in 5.3.0, a stage now), user states with ':',
  server uris with '%XX' in the path (one decoding level below the wire in
  5.3.0, the wire in 5.4.0) and with characters not allowed raw in a path
  (most likely sent encoded: see '--encode-uri')
  ('.git', 'build' and 'node_modules' are skipped). Exit code is 1 when
  something is found.

[-h|--help]
  This help.

Grammar v1 -> v2 is a syntax-only step: each v2 rule behaves as its v1 origin,
except that stored values keep their json type (mapping and store values in
docs/developers/GrammarV2.md).

Exit codes: 0 success, 1 scan findings, 2 error.

Examples:
   h2agent-migrate --in server-provision.json --out server-provision.v2.json
   h2agent-migrate --in client-provision.json --out client-provision.json
   cat provision.json | h2agent-migrate --in -
   h2agent-migrate --scan ./ct
   h2agent-migrate --in server-provision.json --out server-provision.json --encode-uri '|'
```

</details>

Execution example:

```bash
$ echo '{"requestMethod":"GET","transform":[{"source":"request.uri.path","target":"response.body.json.unsigned./id","filter":{"RegexReplace":{"rgx":"/id-([0-9]+)","fmt":"$1"}}}]}' | build/Release/bin/h2agent-migrate --in -
{
  "requestMethod": "GET",
  "transform": [
    {
      "from": {
        "source": "requestUriPath"
      },
      "filter": [
        {
          "op": "regexReplace",
          "rgx": "/id-([0-9]+)",
          "fmt": "$1"
        },
        {
          "op": "cast",
          "type": "unsigned"
        }
      ],
      "to": {
        "target": "responseBody",
        "path": "/id"
      }
    }
  ]
}
```

## Working with unix sockets and docker containers

In former sections we described the UDP utilities available at `h2agent`project. But we run them natively. As they are packaged into `h2agent` docker image, they can also be launched as docker containers selecting the appropriate entry point. The only thing to take into account is that the unix socket between UDP server (`udp-server` or `udp-server-h2client`) and client (`udp-client`) must be shared. This can be done through two alternatives:

* Executing client and server within the same container.
* Executing them in separate containers (recommended as docker best practice "one container - one process").

Taking `udp-server` and `udp-client` as example:

In the **first case**, we will launch the second one (client) in foreground using `docker exec`:

```bash
$ docker run -d --rm -it --name udp --entrypoint /bin/udp-server ghcr.io/testillano/h2agent:latest -k /tmp/udp.sock
$ docker exec -it udp /bin/udp-client -k /tmp/udp.sock # in foreground will throw client output
```

If the client is launched in background (-d) you won't be able to follow process output (`docker logs -f udp` shows server output because it was launched in first place).

In the **second case**, which is the recommended, we need to create an external volume:

```bash
$ docker volume create --name=socketVolume
```

And then, we can run the containers in separated shells (or both in background with '-d' because know they have independent docker logs):

```bash
$ docker run --rm -it -v socketVolume:/tmp --entrypoint /bin/udp-server ghcr.io/testillano/h2agent:latest -k /tmp/udp.sock
```

```bash
$ docker run --rm -it -v socketVolume:/tmp --entrypoint /bin/udp-client ghcr.io/testillano/h2agent:latest -k /tmp/udp.sock
```

This can also be done with `docker-compose`:

```yaml
version: '3.3'

volumes:
  socketVolume:
    external: true

services:
  udpServer:
    image: ghcr.io/testillano/h2agent:latest
    volumes:
      - socketVolume:/tmp
    entrypoint: ["/bin/udp-server"]
    command: ["-k", "/tmp/udp.sock"]

  udpClient:
    image: ghcr.io/testillano/h2agent:latest
    depends_on:
      - udpServer
    volumes:
      - socketVolume:/tmp
    entrypoint: ["/bin/bash", "-c"] # we can also use bash entrypoint to ease command:
    command: >
      "/bin/udp-client -k /tmp/udp.sock"
```



## Execution with TLS support

`H2agent` server mock supports `SSL/TLS`. You may use helpers located under `tools/ssl` to create key and certificate files for client and server:

```bash
$ ls tools/ssl/
create_ca-signed-certificates.sh  create_self-signed_certificates.sh
```

Once executed, a hint will show how to proceed, mainly adding these parameters to the `h2agent`:

```bash
--traffic-server-key <server key file> --traffic-server-crt <server certificate file> --traffic-server-key-password <key password to avoid PEM Phrase prompt on startup>
```

As well as some `curl` hints (secure and insecure examples).

By default the traffic server only authenticates itself. To also require and verify the client certificates (mutual TLS), give the CA that signs them:

```bash
--traffic-server-key <server key file> --traffic-server-crt <server certificate file> --traffic-server-ca <CA file>
```

Then a client without a certificate signed by that CA fails the handshake (`curl` needs `--cert`/`--key`). It applies to the traffic interface only (not to the admin one secured with `--secure-admin`), and it needs the server key and certificate: a CA alone is rejected at startup, as it would leave the server in clear text accepting any client.

## Metrics

Based in [prometheus data model](https://prometheus.io/docs/concepts/data_model/) and implemented with [prometheus-cpp library](https://github.com/jupp0r/prometheus-cpp), those metrics are collected and exposed through the server scraping port (`8080` by default, but configurable at [command line](#Command-line) by mean `--prometheus-port` option) and could be retrieved using Prometheus or compatible visualization software like [Grafana](https://prometheus.io/docs/visualization/grafana/) or just browsing `http://localhost:8080/metrics`.

More information about implemented metrics [here](#OAM).
To play with grafana automation in `h2agent` project, go to `./tools/grafana` directory and check its [PLAY_GRAFANA.md](./tools/grafana/PLAY_GRAFANA.md) file to learn more about.

## Traces and printouts

Traces are managed by `syslog` by default, but could be shown verbosely at standard output (`--verbose`) depending on the traces design level and the current level assigned. For example:

```bash
$ ./h2agent --verbose &
[1] 27407


88            ad888888b,
88           d8"     "88                                                     ,d
88                   a8P                                                     88
88,dPPYba,        ,d8P"   ,adPPYYba,   ,adPPYb,d8   ,adPPYba,  8b,dPPYba,  MM88MMM
88P'    "8a     a8P"      ""     `Y8  a8"    `Y88  a8P_____88  88P'   `"8a   88
88       88   a8P'        ,adPPPPP88  8b       88  8PP"""""""  88       88   88
88       88  d8"          88,    ,88  "8a,   ,d88  "8b,   ,aa  88       88   88,
88       88  88888888888  `"8bbdP"Y8   `"YbbdP"Y8   `"Ybbd8"'  88       88   "Y888
                                       aa,    ,88
                                        "Y8bbdP"

https://github.com/testillano/h2agent

Quick Start:    https://github.com/testillano/h2agent#quick-start
Overview:       https://testillano.github.io/h2agent/overview/


20/11/22 20:53:33 CET: Starting h2agent
Log level: Warning
Verbose (stdout): true
IP stack: IPv4
Admin local port: 8074
Traffic server (mock server service): enabled
Traffic server local bind address: 0.0.0.0
Traffic server local port: 8000
Traffic server api name: <none>
Traffic server api version: <none>
Traffic server worker threads: 1
Traffic server key password: <not provided>
Traffic server key file: <not provided>
Traffic server crt file: <not provided>
SSL/TLS disabled: both key & certificate must be provided
Traffic secured: no
Admin secured: no
Schema configuration file: <not provided>
Vault configuration file: <not provided>
Traffic server process request body: true
Traffic server pre reserve request body: true
Data storage: enabled
Data key history storage: enabled
Purge execution: enabled
Traffic server matching configuration file: <not provided>
Traffic server provision configuration file: <not provided>
Prometheus local bind address: 0.0.0.0
Prometheus local port: 8080
Long-term files close delay (usecs): 1000000
Short-term files close delay (usecs): 0
Remote servers lazy connection: false

$ kill $!
20/11/22 20:53:37 CET: [Warning]|/code/src/main.cpp:207(sighndl)|Signal received: 15
20/11/22 20:53:37 CET: [Warning]|/code/src/main.cpp:194(myExit)|Terminating with exit code 1
20/11/22 20:53:37 CET: [Warning]|/code/src/main.cpp:148(stopAgent)|Stopping h2agent timers service at 20/11/22 20:53:37 CET
20/11/22 20:53:37 CET: [Warning]|/code/src/main.cpp:154(stopAgent)|Stopping h2agent admin service at 20/11/22 20:53:37 CET
20/11/22 20:53:37 CET: [Warning]|/code/src/main.cpp:161(stopAgent)|Stopping h2agent traffic service at 20/11/22 20:53:37 CET
20/11/22 20:53:37 CET: [Warning]|/code/src/main.cpp:198(myExit)|Stopping logger

[1]+  Exit 1                  h2agent --verbose
```

## Training

### Prepare the environment

Training works on the project checkout (or on `deps/testillano/h2agent` in a
downstream fork); the former training image was retired.

#### Requirements

Some utilities may be required, so please try to install them on your system. For example:

```bash
$ sudo apt-get install netcat
$ sudo apt-get install curl
$ sudo apt-get install jq
$ sudo apt-get install dos2unix
```

#### Starting agent

Then you may build project images and start the `h2agent` with its docker image:

```bash
$ ./build.sh # builds runtime + ct images
$ ./run.sh --verbose # starts agent with docker by mean helper script
```

Or build native executable and run it from shell:

```bash
$ ./build-native.sh # builds executable
$ build/Release/bin/h2agent --verbose # starts executable
```

### Training resources

For questions about the project, point an AI coding assistant to the repository: [docs/api/README.md](./docs/api/README.md) and [docs/developers](./docs/developers) are the reference.

#### Play

A playground is available at `./tools/playground` directory. It is designed to guide through a set of easy examples. Check its [README.md](./tools/playground/README.md) file to learn more about.

#### Test

A GUI tester implemented in python is available at `./tools/test-h2agent` directory. It is designed to make quick interactions through traffic and administrative interfaces. Check its [README.md](./tools/test-h2agent/README.md) file to learn more about.

#### Demo

A demo is available at `./demo` directory. It is designed to introduce the `h2agent` in a funny way with an easy use case. Open its [README.md](./demo/README.md) file to learn more about.

#### Kata

A kata is available at `./kata` directory. It is designed to guide through a set of exercises with increasing complexity. Check its [README.md](./kata/README.md) file to learn more about.

## Management interface

`h2agent` listens on a specific management port (*8074* by default) for incoming requests, implementing a *REST API* to manage the process operation. Through the *API* we could program the agent behavior over *URI* path `/admin/v2/`.

The full API reference is documented using the [OpenAPI 3.1 specification](./docs/api/openapi.yaml) and rendered interactively at:

**[https://testillano.github.io/h2agent/api/](https://testillano.github.io/h2agent/api/)**

For detailed conceptual documentation (matching algorithms, state machines, transformation pipeline with sources/targets/filters, triggering, data querying), see the [API User Guide](./docs/api/README.md), which ends with [recipes](./docs/api/README.md#recipes) for common needs (comparisons, branch by content, deferred notification, reload, admin security).

The admin interface has no authentication: see [admin interface security](./docs/api/README.md#recipe-admin-security) before exposing it.

The API is organized in the following groups:

| Group | Endpoints | Description |
|-------|-----------|-------------|
| **api-schema** | `GET` `/admin/v2/api-schema[/<resource>]` | Json schemas of the admin resources (provision grammar included) |
| **schema** | `POST` `GET` `DELETE` `/admin/v2/schema` | Validation schemas for traffic checking |
| **vault** | `POST` `GET` `DELETE` `/admin/v2/vault` | Shared variables between provisions |
| | `GET` `/admin/v2/vault/wait?key=<key>` | Block until variable changes (long-poll) |
| | `GET` `/admin/v2/vault/events[?key=...]` | SSE stream of vault mutations (real-time push) |
| **dataset** | `PUT` `GET` `DELETE` `/admin/v2/dataset` | Tables of rows loaded from files (`dataset` source) |
| **files** | `GET` `/admin/v2/files` | Processed files status |
| **logging** | `GET` `PUT` `/admin/v2/logging` | Dynamic log level configuration |
| **configuration** | `GET` `/admin/v2/configuration` | General process configuration |
| **server/configuration** | `GET` `PUT` `/admin/v2/server/configuration` | Server request body reception settings |
| **server-matching** | `POST` `GET` `/admin/v2/server-matching` | Traffic classification algorithm (FullMatching, FullMatchingRegexReplace, RegexMatching) |
| **server-provision** | `POST` `GET` `DELETE` `/admin/v2/server-provision` | Server mock response behavior and transformation pipeline |
| **server-data** | `GET` `PUT` `DELETE` `/admin/v2/server-data` | Server events storage and inspection |
| | `GET` `/admin/v2/server-data/wait` | Block until a server event reaches a state (long-poll) |
| **client-endpoint** | `POST` `GET` `DELETE` `/admin/v2/client-endpoint` | Remote server connection definitions |
| **client-provision** | `POST` `GET` `DELETE` `/admin/v2/client-provision`, `POST` `/admin/v2/client-provision/<id>/trigger` | Client mock request behavior, triggering and transformation pipeline |
| **client-data** | `GET` `PUT` `DELETE` `/admin/v2/client-data` | Client events storage and inspection |
| | `GET` `/admin/v2/client-data/wait` | Block until a client event reaches a state (long-poll) |

## Server-triggered client flows with serverEvent source

When a server provision triggers a client provision (via the `clientProvision` target), the client provision can read data directly from the originating server event using the `serverEvent` source. This avoids copying fields to intermediate `vault` variables and is the recommended approach when the client request must be built from server request data.

**Source syntax:** `{"source": "serverEvent", "requestMethod": <method>, "requestUri": <uri>, "eventNumber": <number>, "eventPath": <json pointer>}`

**Example:** A webhook receiver that forwards the notification body to another endpoint:

```json
// server-provision.json
{
  "requestMethod": "POST",
  "requestUri": "/api/v1/webhook/notify",
  "responseCode": 200,
  "responseBody": {"status": "received"},
  "transform": [
    {
      "from": {"source": "literal", "value": "1"},
      "to": {"target": "clientProvision", "id": "forwardNotification", "inState": "initial"}
    }
  ]
}
```

```json
// client-provision.json
{
  "id": "forwardNotification",
  "endpoint": "myServer",
  "requestMethod": "POST",
  "requestUri": "/api/v1/forward",
  "requestHeaders": {"content-type": "application/json"},
  "transform": [
    {
      "from": {
        "source": "serverEvent",
        "requestMethod": "POST",
        "requestUri": "/api/v1/webhook/notify",
        "eventNumber": -1,
        "eventPath": "/requestBody"
      },
      "filter": [{"op": "cast", "type": "object"}],
      "to": {"target": "requestBody"}
    }
  ]
}
```

The client provision reads the last received body at `POST /api/v1/webhook/notify` and uses it as the outgoing request body — no `vault` needed. A full runnable example is available at `tools/playground/examples/ServerTriggersClientViaServerEvent`.

> **Note:** `serverEvent` requires server-data storage to be enabled (default). If `--discard-data` is set, the source will fail and the transformation is skipped.

Similarly, server provisions can access client event history using the `clientEvent` source. This is useful when the server acts as an intermediary: it triggers a client flow, and then uses the client response data to build its own response. The `clientEvent` source is addressed with the `clientEndpointId`, `requestMethod`, `requestUri`, `eventNumber` and `eventPath` fields (see the [transformation pipeline](docs/api/README.md#transformation-pipeline) section for details).

Both `serverEvent` and `clientEvent` also accept an optional `requestUriStartsWith` parameter: a **literal URI prefix** (not a regular expression) used instead of the exact `requestUri`. It selects every stored event whose URI starts with the prefix (merged and ordered by timestamp) and lets `eventNumber` pick within that set — so `"eventNumber": -1` yields the most recent event whose URI starts with the prefix, regardless of an unknown trailing part (e.g. a server-generated identifier). See the [transformation pipeline](docs/api/README.md#transformation-pipeline) section for details.

## Dynamic response delays

The provisioning model allows configuration of the response delay, in milliseconds, for a received request. This delay may be a fixed or a random value, but is always a single, static delay overall. However, an additional mechanism -the dynamic delay- can be employed as a pseudo-notification procedure to suppress (or block) answers under specific conditions. This feature is activated via a vault with the naming format: `__core:response-delay-ms:<recvseq>`.

This variable holds a millisecond value that postpones the answer for a specific reception identifier. The dynamic delay is ignored (and the answer is immediate) if the variable does not exist, holds an invalid (non-numeric) value, or a zeroed value. This procedure operates independently of the provisioned response delay, which is executed first (if configured).

The simplest way to use this feature is to configure the server provisioning to create this variable using the received server sequence as the unique reception identifier:

```json
{
  "requestMethod": "GET",
  "requestUri": "/foo/bar",
  "responseCode": 200,
  "responseDelayMs": 20,
  "responseHeaders": {"content-type": "text/html"},
  "responseBody": "done!",
  "transform": [
    {"from": {"source": "recvseq"}, "to": {"target": "var", "name": "recvseq"}},
    {
      "from": {"source": "literal", "value": "1"},
      "to": {"target": "vault", "key": "__core:response-delay-ms:@{recvseq}"}
    }
  ]
}
```

In that use case, when a GET request is received by the server, its own dynamic response delay is created with a value of 1 millisecond. You could confirm that just checking vaults hold by the h2agent process:

```bash
$ curl -s --http2-prior-knowledge http://localhost:8074/admin/v2/vault | jq '.'
{
  "__core:response-delay-ms:1": "1"
}
```

The procedure is as follows: the answer is first delayed by 20 ms (as configured in the provisioning model). Subsequently, the dynamic mechanism begins: the server checks the variable's value, which is currently 1 ms, thereby updating the timer expiration repeatedly until the variable is updated to zero milliseconds (an invalid value will also release the wait loop), or until the variable is removed. Caution should be exercised with small delay values, as they could provoke a burst of timer events in the server when checking the answer condition, especially if that condition takes too long to resolve (and the client-side request timeout is also large).

The server provisioning model can modify the variable upon subsequent receptions (it may need to correlate information from those requests with an auxiliary storage where the original server sequence is kept). However, these updates are typically managed externally through the administrative interface, for example:

```bash
$ curl --http2-prior-knowledge -XPOST http://localhost:8074/admin/v2/vault -H'content-type:application/json' -d'{"__core:response-delay-ms:1":"0"}'
- or better: -
$ curl --http2-prior-knowledge -XDELETE "http://localhost:8074/admin/v2/vault?name=__core:response-delay-ms:1"
```

How the server sequence is determined is a separate issue. For example, the provisioning configuration could write UDP datagrams (containing the server sequence), which might trigger other external operations that ultimately lead to those administrative operations.

## Blocking Wait on Vault Entrys

The endpoint `GET /admin/v2/vault/wait?key=<key>` blocks until a variable changes, eliminating polling loops in test orchestration (the key is URL-encoded in the query):

```bash
# Wait until SIGNAL equals "done" (30s timeout by default):
curl -sf --http2-prior-knowledge "http://localhost:8074/admin/v2/vault/wait?key=SIGNAL&value=done&timeoutMs=30000"

# Wait for any change on MY_FLAG:
curl -sf --http2-prior-knowledge "http://localhost:8074/admin/v2/vault/wait?key=MY_FLAG&timeoutMs=5000"
```

To wait for a state (or a failure) of a server or client event, with no provision writing a vault entry, use the [data waits](./docs/api/README.md#waiting-for-server-data) (`server-data/wait`, `client-data/wait`).

Response (200 when met, 408 on timeout, 429 if too many concurrent waiters):

```json
{
  "result": true,
  "key": "SIGNAL",
  "value": "done",
  "previousValue": "pending"
}
```

### Concurrency sizing

Each blocking wait occupies one admin worker thread (sleeping, no CPU cost).
The default configuration provides 33 threads (max 32 concurrent waits + 1
free for normal admin operations). The number of concurrent waits at any
instant follows a binomial distribution.

**Example**: 200 parallel test cases, 20% use waits, each test lasts 5s with
3s spent in a blocking wait (p = 3/5 = 0.6):

```
Binomial(n=40, p=0.6): mean=24, stddev≈3.1

Concurrent waits    Probability of exceeding
       24           50%    (mean)
       27           16%    (mean + 1σ)
       30           2.6%   (mean + 2σ)
       32           0.5%   (max waiters)
```

With the default 33 admin threads, fewer than 0.5% of instants would hit the
limit. Adjust `--admin-server-worker-threads` if your workload requires more.

## Server-Sent Events (SSE) on Vault Mutations

For scenarios requiring real-time notification of multiple vault changes (e.g., barrier synchronization in parallel test suites), the SSE endpoint pushes events as they happen — no polling, no repeated requests:

```bash
# Subscribe to events for specific keys:
curl --http2-prior-knowledge -N -s "http://localhost:8074/admin/v2/vault/events?key=barrier_1&key=barrier_2"

# Subscribe to ALL vault mutations (useful for debugging):
curl --http2-prior-knowledge -N -s "http://localhost:8074/admin/v2/vault/events"
```

The connection stays open and events arrive as SSE text:

```
event: vault-set
data: {"key":"barrier_1","value":"done"}

event: vault-set
data: {"key":"barrier_2","value":"ready"}

```

### When to use SSE vs Blocking Wait

| | Blocking Wait | SSE |
|---|---|---|
| Use case | Wait for one specific key/value | Stream multiple key changes |
| Connection | One request per key, blocks | Single persistent connection |
| Overhead | One thread per waiter | One stream, no thread blocked |
| Best for | Sequential test orchestration | Parallel suites, barrier patterns |

### Example

See `tools/sse-vault-events.sh` for a runnable demo.

## Reserved Vault Entrys

The following variables are used internally by the server engine (`__core`) to manage critical functions such as dynamic response latency and stream error handling. These variables **must not be manipulated or overwritten** by user configurations for different purposes as expected, to avoid interference.

The `__core:` prefix is also reserved for states: a failed event gets the state `__core:failed:<state>:<reason>`, where `<state>` is the `inState` of the provision which failed, and `:` is not allowed in a user state (see [reserved states and failures](./docs/api/README.md#reserved-states-and-failures)).

### Naming convention

Reserved vault entry names follow this structure:

```
__<prefix>:<reserved-function>:<additional information>
```

| Element | Separator | Description |
| :--- | :--- | :--- |
| Reserved prefix | `__` (leading double underscore) | Marks the variable as internal/reserved (e.g. `__core`). |
| Hierarchical levels | `:` (colon) | Separates prefix, function and additional information. |
| Words within a level | `-` (hyphen) | Separates words inside a single level (kebab-case), although for additional information it could be free |

This convention avoids dots (`.`), which are not allowed in vault keys (the former provision syntax `vault.<key>.<path>` used them as separator). Using colons ensures reserved entries can be read and written through both the REST admin API and provision transformations without restrictions.

---

### 1. Dynamic Response Delay

| Variable | Description |
| :--- | :--- |
| `__core:response-delay-ms:<recvseq>` | Stores a dynamic delay value (in milliseconds) that **postpones the response** to a request. It functions as a pseudo-notification mechanism. If the value is zero, non-numeric, or the variable is removed, the dynamic delay is ignored. <u>This is an "input" variable</u> as it is used to feed a procedure. |

#### Components

| Component | Example Value | Description |
| :--- | :--- | :--- |
| `__core` | N/A | **Reserved Prefix:** Indicates the variable belongs to the core system and is reserved. |
| `response-delay-ms` | N/A | **Reserved Function:** Identifies the variable as the dynamic response delay (in milliseconds). |
| `<recvseq>` | `12345` | **Sequence Identifier Value:** The unique reception sequence value (`server sequence`) for the specific request. |

---

### 2. Stream Error Indicator

| Variable | Description |
| :--- | :--- |
| `__core:stream-error-traffic-server:<recvseq>:<method>:<uri>` | Stores an [error code](https://datatracker.ietf.org/doc/html/rfc7540#section-7) indicating a stream or connection error detected from traffic server. Used to notify external failure conditions that must be reflected in the response. <u>This is an "output" variable</u> as it is dumped automatically on errors. |

#### Components

| Component | Example Value | Description |
| :--- | :--- | :--- |
| `__core` | N/A | **Reserved Prefix:** Indicates the variable belongs to the core system and is reserved. |
| `stream-error-traffic-server` | N/A | **Reserved Function:** Identifies the variable as a stream or connection error indicator. |
| `<recvseq>` | `12345` | **Sequence Identifier Value:** The unique reception sequence value (`server sequence`) for the request. |
| `<method>` | `GET` | **Request Method Value:** The method used in the HTTP request (e.g., GET, POST, PUT, etc.). |
| `<uri>` | `/api/users` | **Request Uri Value:** The path of the HTTP request, as received (not decoded). |

## How it is delivered

`h2agent` is delivered in a `helm` chart called `h2agent` (`./helm/h2agent`) so you may integrate it in your regular `helm` chart deployments by just adding a few artifacts.
This chart deploys the `h2agent` pod based on the docker image with the executables under `/bin` together with some helper functions to be sourced on docker shell: `/opt/utils/helpers.bash` (default directory path can be modified through `utilsMountPath` helm chart value).
Take as example the component test chart `ct-h2agent` (`./helm/ct-h2agent`), where the main chart is added as a file requirement but could also be added from helm repository:

## How it integrates in a service

1. Add the project's [helm repository](https://testillano.github.io/helm/) with alias `erthelm`:

   ```bash
    helm repo add erthelm https://testillano.github.io/helm
   ```

2. Add one dependency to your `Chart.yaml` file per each service you want to mock with `h2agent` service (use alias when two or more dependencies are included).

   ```yaml
   dependencies:
     - name: h2agent
       version: 1.0.0
       repository: alias:erthelm
       alias: h2server

     - name: h2agent
       version: 1.0.0
       repository: alias:erthelm
       alias: h2server2

     - name: h2agent
       version: 1.0.0
       repository: alias:erthelm
       alias: h2client
   ```

3. Refer to `h2agent` values through the corresponding dependency alias, for example `.Values.h2server.image` to access process repository and tag.

### Agent configuration files

Some [command line](#Command-line) arguments used by the `h2agent` process are files, so they could be added by mean a `config map` (matching/provision configuration files) or a `secret` (key & certificate for secured connections, see [TLS certificates in the chart](#tls-certificates-in-the-chart)).

The chart passes them from the `h2agent_cl` values (paths inside the container, e.g. where the config map is mounted): `schema`, `vault`, `datasets` (a list: one `--dataset <path>[:decode]` per entry), `traffic_server_matching`, `traffic_server_provision`, `traffic_client_endpoint`, `traffic_client_provision`, plus `traffic_server_key` / `traffic_server_crt` / `traffic_server_ca` (TLS, alternative A below). At startup they are loaded in this order: schemas, vault, datasets, server matching, server provisions, client endpoints, client provisions. So a `vault` given here is there before the provisions which hold load-time references to it (`#{key}`, `#{<type>:key}`, `"#preset"`), with no extra loading step.

### TLS certificates in the chart

The `h2agent` process only reads files: the TLS options (`--traffic-server-key`, `--traffic-server-crt`, `--traffic-server-ca`) take paths inside the container. A Kubernetes object holding the files (a config map, a secret) is therefore mounted as a volume, where each of its keys shows up as one file, and the options point to those files. The chart offers two alternatives to do it. They cannot be combined (the chart refuses to render both).

How a secret (or a config map) reaches the process:

```
Secret key       File in the container        Option
tls.key ->       /etc/h2agent/tls/tls.key ->  --traffic-server-key
tls.crt ->       /etc/h2agent/tls/tls.crt ->  --traffic-server-crt
ca.crt ->        /etc/h2agent/tls/ca.crt ->   --traffic-server-ca
key-password ->  (environment variable) ->    --traffic-server-key-password
```

The two alternatives side by side:

| | Alternative A: paths to your files | Alternative B (recommended): TLS secret |
|---|---|---|
| Where the files come from | A config map of yours (mounted by a wrapper chart) or the image | An existing secret, mounted read-only by the chart at `tls.mountPath` |
| What you set in the values | `h2agent_cl.traffic_server_key`, `h2agent_cl.traffic_server_crt` and, for mutual TLS, `h2agent_cl.traffic_server_ca` (paths) | `tls.secret` (its name); `tls.ca: true` for mutual TLS; `tls.keyPassword: true` for an encrypted key |
| Paths written in the values | Yes, every one | None: the chart derives them from `tls.mountPath` |
| Private key protection | In clear in the config map (anyone allowed to read config maps reads it) | A secret: RBAC can restrict it and it can be encrypted at rest |
| Encrypted key (password) | Not possible | `key-password` key of the secret, passed through an environment variable |
| Mutual TLS (client CA) | `h2agent_cl.traffic_server_ca` path | `ca.crt` key of the secret and `tls.ca: true` |
| Works with `kubectl create secret tls` / cert-manager | No | Yes (standard key names) |

TLS values of the chart:

| Value | Default | Meaning |
|-------|---------|---------|
| `h2agent_cl.traffic_server_key` / `h2agent_cl.traffic_server_crt` | `""` | Alternative A: paths of the server key and certificate (`--traffic-server-key` / `--traffic-server-crt`). |
| `h2agent_cl.traffic_server_ca` | `""` | Alternative A: path of the CA signing the client certificates (`--traffic-server-ca`, mutual TLS). Needs key and certificate. |
| `tls.secret` | `""` | Alternative B: name of an existing secret with the standard TLS keys. Empty = alternative A or no TLS. |
| `tls.mountPath` | `/etc/h2agent/tls` | Alternative B: where the secret is mounted (read-only). |
| `tls.ca` | `false` | Alternative B: the secret has `ca.crt` -> `--traffic-server-ca` (mutual TLS). |
| `tls.keyPassword` | `false` | Alternative B: the secret has `key-password` -> `--traffic-server-key-password` (encrypted private key). |

**Alternative A: paths to files you provide.** Set `h2agent_cl.traffic_server_key`, `traffic_server_crt` and, for mutual TLS, `traffic_server_ca` to the paths of files that are already in the container: a config map of yours mounted by a wrapper chart, or files baked into the image. The chart passes those paths and nothing else. Simple, but a config map keeps the private key in clear (anyone allowed to read config maps reads it) and there is no way to give the key password.

**Alternative B (recommended): a TLS secret.** Set `tls.secret` to an existing secret with the standard TLS keys. The chart mounts it read-only at `tls.mountPath` (default `/etc/h2agent/tls`) and passes the options itself, so no path is written in the values:

| Secret key | File in the container | Option | Needed |
|------------|------------------------|--------|--------|
| `tls.key` | `/etc/h2agent/tls/tls.key` | `--traffic-server-key` | always |
| `tls.crt` | `/etc/h2agent/tls/tls.crt` | `--traffic-server-crt` | always |
| `ca.crt` | `/etc/h2agent/tls/ca.crt` | `--traffic-server-ca` | `tls.ca: true` (mutual TLS: verify the client certificates) |
| `key-password` | (not a file: an environment variable) | `--traffic-server-key-password` | `tls.keyPassword: true` (encrypted private key) |

These are the key names Kubernetes uses for its `kubernetes.io/tls` secrets (`tls.key`, `tls.crt`; `ca.crt` is the usual name for the CA, e.g. in cert-manager), so a secret created with `kubectl create secret tls` or issued by cert-manager works as it is. `tls.ca` and `tls.keyPassword` are explicit because the chart cannot look inside the secret when rendering: an option pointing to a missing key would stop h2agent at startup.

About the key password: an interactive prompt is not possible in a pod (no terminal), so the password is given as an option. With alternative B it is never written in the values nor in the pod spec (`kubectl get pod -o yaml` only shows `$(H2AGENT_TRAFFIC_SERVER_KEY_PASSWORD)`): the chart takes it from the `key-password` key of the secret as an environment variable, which Kubernetes expands into the option when it starts the container. It is still visible in the process command line inside the container (`ps`, `/proc/1/cmdline`), for anyone allowed to `kubectl exec` into the pod.

Examples:

```bash
# Server TLS only (key and certificate):
$ kubectl create secret tls h2agent-tls --key server.key --cert server.crt
$ helm install h2agent helm/h2agent --set tls.secret=h2agent-tls

# Mutual TLS with an encrypted key: the same key names, plus ca.crt and key-password
$ kubectl create secret generic h2agent-tls \
    --from-file=tls.key=server.key --from-file=tls.crt=server.crt --from-file=ca.crt=ca.crt \
    --from-literal=key-password='<key password>'
$ helm install h2agent helm/h2agent --set tls.secret=h2agent-tls --set tls.ca=true --set tls.keyPassword=true
```

The chart also refuses to render a CA without the server key and certificate (`--traffic-server-ca` needs a TLS server), and `tls.ca` / `tls.keyPassword` without `tls.secret`, instead of deploying a pod that would not start.

## Troubleshooting

### Helper functions

As we commented [above](#How-it-is-delivered), the `h2agent` helm chart packages a helper functions script which is very useful for troubleshooting. This script is also available for native usage (`./tools/helpers.bash`):

```bash
$ source ./tools/helpers.bash
```

This will show one-line help for every helper function.

### OAM

You could use any visualization framework to analyze metrics information from `h2agent` but perhaps the simplest way to do it is using the `metrics` function  (just a direct `curl` command to the scrape port) from [function helpers](#Helper-functions): `metrics`.

So, a direct scrape (for example towards the agent after its *component test*) would be something like this:

```bash
$ kubectl exec -it -n ns-ct-h2agent h2agent-55b9bd8d4d-2hj9z -- sh -c "curl http://localhost:8080/metrics"
```

On native execution, it is just a simple `curl` native request:

```bash
$ curl http://localhost:8080/metrics
```

Metrics implemented could be divided **counters**, **gauges** or **histograms**:

- **Counters**:
  - Processed requests (successful/errored(service unavailable, method not allowed, method not implemented, wrong api name or version, unsupported media type)/unsent(conection error))
  - Processed responses (successful/timed-out)
  - Non provisioned requests
  - Purged contexts (successful/failed)
  - File system and Unix sockets operations (successful/failed)


- **Gauges and histograms**:

  - Response delay seconds
  - Message size bytes for receptions
  - Message size bytes for transmissions



The metrics naming in this project, includes a family prefix which is the project applications name (`h2agent` or `udp_server_h2client`) and the endpoint category (`traffic_server`, `admin_server`, `traffic_client` for `h2agent`, and empty (as implicit), for `udp-server-h2client`). This convention and the labels provided (`[label] `: source, method, status_code, rst_stream_goaway_error_code, operation, result), are designed to ease metrics identification when using monitoring systems like [grafana](https://www.grafana.com).

The label ''**source**'': one of these labels is the source of information, which could be optionally dynamic (if `--name` parameter is provided to the applications, so we could have `h2agent` by default, or `h2agentB` to be more specific, although grafana provides the `instance` label anyway), or dynamic anyway for the case of client endpoints, which provisioned names are also part of source label.

In general: `source value = <process name>[_<endpoint identifier>]`, where the endpoint identifier has sense for `h2agent` clients as multiple client endpoints could be provisioned. For example:

* No process name provided:

  * h2agent (traffic_server/admin_server/file_manager/socket_manager, are part of the family name).
  * h2agent_myClient (traffic_client is part of family name)
  * udp-server-h2client (we omit endpoint identifier, as unique and implicit in default process name)
* Process name provided (`--name h2agentB` or `--name udp-server-h2clientB`):

  * h2agentB (traffic_server/admin_server/file_manager/socket_manager, are part of the family name).
  * h2agentB_myClient (traffic_client is part of family name)
  * udp-server-h2clientB (we omit endpoint identifier, as unique and <u>should be implicit</u> in process name)



These are the groups of metrics implemented in the project:



#### HTTP/2 clients

```
Counters provided by http2comm library and h2agent itself(*):

   h2agent_traffic_client_observed_requests_sents_counter [source] [method]
   h2agent_traffic_client_observed_requests_unsent_counter [source] [method]
   h2agent_traffic_client_observed_responses_received_counter [source] [method] [status_code] [rst_stream_goaway_error_code]
   h2agent_traffic_client_observed_responses_timedout_counter [source] [method]
   h2agent_traffic_client_provisioned_requests_counter (*) [source] [result: successful/failed]
   h2agent_traffic_client_purged_contexts_counter (*) [source] [result: successful/failed]
   h2agent_traffic_client_failed_counter (*) [source] [state] [reason]
   h2agent_traffic_client_provision_requests_counter (*) [source] [provision] [state]
   h2agent_traffic_client_provision_responses_counter (*) [source] [provision] [state] [status_code]

Gauges provided by http2comm library:

   h2agent_traffic_client_responses_delay_seconds_gauge [source] [method] [status_code] [rst_stream_goaway_error_code]
   h2agent_traffic_client_sent_messages_size_bytes_gauge [source] [method]
   h2agent_traffic_client_received_messages_size_bytes_gauge [source] [method] [status_code] [rst_stream_goaway_error_code]

Histograms provided by http2comm library and h2agent itself(*):

   h2agent_traffic_client_responses_delay_seconds [source] [method] [status_code] [rst_stream_goaway_error_code]
   h2agent_traffic_client_sent_messages_size_bytes [source] [method]
   h2agent_traffic_client_received_messages_size_bytes [source] [method] [status_code] [rst_stream_goaway_error_code]
   h2agent_traffic_client_provision_response_delay_seconds (*) [source] [provision] [state]
```

The `provision` metrics (rate and latency per provision and stage) are described in the [API guide](./docs/api/README.md#provision-metrics): every client provision is measured, a server provision only when it has an `id`.



As commented, same metrics described above, are also generated for the other application 'udp-server-h2client':



```
Counters provided by http2comm library:

   udp_server_h2client_observed_requests_sents_counter [source] [method]
   udp_server_h2client_observed_requests_unsent_counter [source] [method]
   udp_server_h2client_observed_responses_received_counter [source] [method] [status_code] [rst_stream_goaway_error_code]
   udp_server_h2client_observed_responses_timedout_counter [source] [method]

Gauges provided by http2comm library:

   udp_server_h2client_responses_delay_seconds_gauge [source] [method] [status_code] [rst_stream_goaway_error_code]
   udp_server_h2client_sent_messages_size_bytes_gauge [source] [method]
   udp_server_h2client_received_messages_size_bytes_gauge [source] [method] [status_code] [rst_stream_goaway_error_code]

Histograms provided by http2comm library:

   udp_server_h2client_responses_delay_seconds [source] [method] [status_code] [rst_stream_goaway_error_code]
   udp_server_h2client_sent_messages_size_bytes [source] [method]
   udp_server_h2client_received_messages_size_bytes [source] [method] [status_code] [rst_stream_goaway_error_code]
```



Examples:

```bash
udp_server_h2client_responses_delay_seconds_bucket{source="customer",method="POST",status_code="201",le="0.005"} 52
h2agent_traffic_client_observed_responses_timedout_counter{source="http2proxy_myClient",method="POST"} 1
h2agent_traffic_client_observed_responses_received_counter{source="h2agent_myClient",method="POST",status_code="201"} 9776
```

Note that 'histogram' is not part of histograms' category metrics name suffix (as counters and gauges do). The reason is to avoid confusion because metrics created are not actually histogram containers (except bucket). So, 'sum' and 'count' can be used to represent latencies, but not directly as histograms but doing some intermediate calculations:

```bash
rate(h2agent_traffic_client_responses_delay_seconds_sum[2m])/rate(h2agent_traffic_client_responses_delay_seconds_count[2m])
```

So, previous expression (rate is the mean variation in given time interval) is better without 'histogram' in the names, and helps to represent the latency updated in real time (every 2 minutes in the example).

#### HTTP/2 servers

We have two groups of server metrics. One for administrative operations (1 administrative server interface) and one for traffic events (1 traffic server interface):

```
Counters provided by http2comm library and h2agent itself(*):

   h2agent_[traffic|admin]_server_observed_requests_accepted_counter [source] [method]
   h2agent_[traffic|admin]_server_observed_requests_errored_counter [source] [method]
   h2agent_[traffic|admin]_server_observed_responses_counter [source] [method] [status_code] [rst_stream_goaway_error_code]
   h2agent_traffic_server_provisioned_requests_counter (*) [source] [result: successful/failed]
   h2agent_traffic_server_purged_contexts_counter (*) [source] [result: successful/failed]
   h2agent_traffic_server_failed_counter (*) [source] [state] [reason]
   h2agent_traffic_server_provision_requests_counter (*) [source] [provision] [state]
   h2agent_traffic_server_provision_responses_counter (*) [source] [provision] [state] [status_code]

Gauges provided by http2comm library:

   h2agent_[traffic|admin]_server_responses_delay_seconds_gauge [source] [method] [status_code] [rst_stream_goaway_error_code]
   h2agent_[traffic|admin]_server_received_messages_size_bytes_gauge [source] [method]
   h2agent_[traffic|admin]_server_sent_messages_size_bytes_gauge [source] [method] [status_code] [rst_stream_goaway_error_code]

Histograms provided by http2comm library and h2agent itself(*):

   h2agent_[traffic|admin]_server_responses_delay_seconds [source] [method] [status_code] [rst_stream_goaway_error_code]
   h2agent_[traffic|admin]_server_received_messages_size_bytes [source] [method]
   h2agent_[traffic|admin]_server_sent_messages_size_bytes [source] [method] [status_code] [rst_stream_goaway_error_code]
   h2agent_traffic_server_provision_response_delay_seconds (*) [source] [provision] [state]
```

For example:

```bash
h2agent_traffic_server_received_messages_size_bytes_bucket{source="myServer",method="POST",status_code="201",le="322"} 38
h2agent_traffic_server_provisioned_requests_counter{source="h2agent",result="failed"} 234
h2agent_traffic_server_purged_contexts_counter{source="h2agent",result="successful"} 2361
```

#### File system

```
Counters provided by h2agent:

   h2agent_file_manager_operations_counter [source] [operation: open/close/write/empty/delayedClose/instantClose] [result: successful/failed]
```

For example:

```bash
h2agent_file_manager_operations_counter{source="h2agent",operation="open",result="failed"} 0
```

#### UDP via sockets

```
Counters provided by h2agent:

   h2agent_socket_manager_operations_counter [source] [operation: open/write/delayedWrite/instantWrite] [result: successful/failed]
```

For example:

```bash
h2agent_socket_manager_operations_counter{source="myServer",operation="write",result="successful"} 25533
```



## Contributing

Check the project [contributing guidelines](./CONTRIBUTING.md).
