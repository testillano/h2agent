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

// C
#include <libgen.h> // basename

// Standard
#include <iostream>
#include <string>
#include <sstream>
#include <algorithm>
#include <thread>
#include <chrono>
#include <vector>

// Project
#include "version.hpp"
#include <functions.hpp>
#include <MyAdminHttp2Server.hpp>
#include <MyTrafficHttp2Server.hpp>
#include <Configuration.hpp>
#include <Vault.hpp>
#include <FileManager.hpp>
#include <SocketManager.hpp>
#include <MockServerData.hpp>
#include <MockClientData.hpp>
#include <WaitManager.hpp>
#include <SseManager.hpp>
#include <nlohmann/json.hpp>

#include <ert/tracing/Logger.hpp>
#include <ert/metrics/Metrics.hpp>


// Native Nghttp2 server threads: each thread handles a subset of connections (round-robin assignment).
// Multiple threads can improve throughput when multiple client connections are used.
// Admin interface hardcodes 1 thread as it handles low traffic:
#define ADMIN_NGHTTP2_SERVER_THREADS 1

// In order to use queue dispatcher, we must set over 1, but performance is usually better without it:
// Admin worker threads: enough to saturate MAX_WAITERS and still serve normal admin requests
// (see WaitManager.hpp:66 — static constexpr size_t MAX_WAITERS = 32):
#define ADMIN_SERVER_WORKER_THREADS_DEFAULT 33


const char* progname;

namespace
{
h2agent::http2::MyAdminHttp2Server* myAdminHttp2Server = nullptr;
h2agent::http2::MyTrafficHttp2Server* myTrafficHttp2Server = nullptr; // incoming traffic
boost::asio::io_context *myTimersIoContext = nullptr;
boost::asio::io_context *myClientWorkerIoContext = nullptr;
h2agent::model::Configuration* myConfiguration = nullptr;
h2agent::model::Vault* myVault = nullptr;
h2agent::model::FileManager* myFileManager = nullptr;
h2agent::model::SocketManager* mySocketManager = nullptr;
h2agent::model::MockServerData* myMockServerData = nullptr;
h2agent::model::MockClientData* myMockClientData = nullptr;
h2agent::model::WaitManager* myWaitManager = nullptr;
h2agent::model::SseManager* mySseManager = nullptr;
ert::metrics::Metrics *myMetrics = nullptr;

const char* AdminApiName = "admin";
const char* AdminApiVersion = "v2";

// Startup banner, defined at the end of the file (see there why)
const char* programHeader();
}

/////////////////////////
// Auxiliary functions //
/////////////////////////

// Transform input in the form "<double>,<double>,..,<double>" to bucket boundaries vector
// Cientific notation is allowed, for example boundary for 150us would be 150e-6
// Returns the final string ignoring non-double values scanned. Also sort is applied.
std::string loadHistogramBoundaries(const std::string &input, ert::metrics::bucket_boundaries_t &boundaries) {
    std::string result;

    std::istringstream ss(input);
    std::string item;

    while (std::getline(ss, item, ',')) {
        try {
            double value = std::stod(item);
            if (value >= 0) {
                boundaries.push_back(value);
                result += (std::to_string(value) + ",");
            }
            else {
                std::cerr << "Ignoring negative double: " << item << "\n";
            }
        } catch (const std::invalid_argument& e) {
            std::cerr << "Ignoring invalid double: " << item << "\n";
        } catch (const std::out_of_range& e) {
            std::cerr << "Ignoring out-of-range double: " << item << "\n";
        }
    }

    // Sort surviving numbers:
    std::sort(boundaries.begin(), boundaries.end());

    result.pop_back(); // remove last comma

    return result;
}

/*
int getThreadCount() {
    char buf[512];
    int fd = open("/proc/self/stat", O_RDONLY);
    if (fd == -1) {
        return 0;
    }

    int thread_count = 0;
    if (read(fd, buf, sizeof(buf)) > 0) {
        char* s = strchr(buf, ')');
        if (s != NULL) {
            // Read 18th integer field after the command name
            for (int field = 0; *s != ' ' || ++field < 18; s++) ;
            thread_count = atoi(s + 1);
        }
    }

    close(fd);
    return thread_count;
}
*/

std::string currentDateTime()
{
    std::string result;

    char timebuffer[80];
    time_t rawtime = 0;
    struct tm* timeinfo(nullptr);

    time(&rawtime);
    timeinfo = localtime(&rawtime);
    strftime(timebuffer, 80, "%d/%m/%y %H:%M:%S %Z", timeinfo);
    result = timebuffer;

    return result;
}

void stopAgent()
{
    if (myTimersIoContext)
    {
        LOGWARNING(ert::tracing::Logger::warning(ert::tracing::Logger::asString(
                       "Stopping h2agent timers service at %s", currentDateTime().c_str()), ERT_FILE_LOCATION));
        myTimersIoContext->stop();
    }
    if (myClientWorkerIoContext)
    {
        myClientWorkerIoContext->stop();
    }
    if (myAdminHttp2Server)
    {
        LOGWARNING(ert::tracing::Logger::warning(ert::tracing::Logger::asString(
                       "Stopping h2agent admin service at %s", currentDateTime().c_str()), ERT_FILE_LOCATION));
        myAdminHttp2Server->stop();
    }

    if (myTrafficHttp2Server)
    {
        LOGWARNING(ert::tracing::Logger::warning(ert::tracing::Logger::asString(
                       "Stopping h2agent traffic service at %s", currentDateTime().c_str()), ERT_FILE_LOCATION));
        myTrafficHttp2Server->stop();
    }

    delete(myMockServerData);
    myMockServerData = nullptr;

    if (myWaitManager) myWaitManager->shutdown();
    delete(myWaitManager);
    myWaitManager = nullptr;

    delete(mySseManager);
    mySseManager = nullptr;

    delete(myMetrics);
    myMetrics = nullptr;

    delete(myTrafficHttp2Server);
    myTrafficHttp2Server = nullptr;

    delete(myAdminHttp2Server);
    myAdminHttp2Server = nullptr;

    delete(myFileManager);
    myFileManager = nullptr;

    delete(mySocketManager);
    mySocketManager = nullptr;

    delete(myVault);
    myVault = nullptr;

    delete(myConfiguration);
    myConfiguration = nullptr;

    delete(myTimersIoContext);
    myTimersIoContext = nullptr;

    delete(myClientWorkerIoContext);
    myClientWorkerIoContext = nullptr;
}

void myExit(int rc)
{
    LOGWARNING(ert::tracing::Logger::warning(ert::tracing::Logger::asString("Terminating with exit code %d", rc), ERT_FILE_LOCATION));

    stopAgent();

    LOGWARNING(ert::tracing::Logger::warning("Stopping logger", ERT_FILE_LOCATION));

    ert::tracing::Logger::terminate();

    exit(rc);
}

void sighndl(int signal)
{
    LOGWARNING(ert::tracing::Logger::warning(ert::tracing::Logger::asString("Signal received: %d", signal), ERT_FILE_LOCATION));
    myExit(EXIT_FAILURE);
}

////////////////////////////
// Command line functions //
////////////////////////////

void usage(int rc, const std::string &errorMessage = "")
{
    auto& ss = (rc == 0) ? std::cout : std::cerr;
    unsigned int hardwareConcurrency = std::thread::hardware_concurrency();

    ss << progname << " - HTTP/2 Agent service\n\n"

       << "Usage: " << progname << " [options]\n\nOptions:\n\n"

       << "[--name <name>]\n"
       << "  Application/process name. Used in prometheus metrics 'source' label. Defaults to '" << progname << "'.\n\n"

       << "[-l|--log-level <Debug|Informational|Notice|Warning|Error|Critical|Alert|Emergency>]\n"
       << "  Set the logging level; defaults to warning.\n\n"

       << "[-v|--verbose]\n"
       << "  Output log traces on console.\n\n"

       << "[--ipv6]\n"
       << "  IP stack configured for IPv6. Defaults to IPv4.\n\n"

       << "[-b|--bind-address <address>]\n"
       << "  Servers local bind <address> (admin/traffic/prometheus); defaults to '0.0.0.0' (ipv4) or '::' (ipv6).\n\n"

       << "[-a|--admin-port <port>]\n"
       << "  Admin local <port>; defaults to 8074.\n\n"

       << "[-p|--traffic-server-port <port>]\n"
       << "  Traffic server local <port>; defaults to 8000. Set '0' (or negative) to\n"
       << "  disable (mock server service is enabled by default).\n\n"

       << "[-m|--traffic-server-api-name <name>]\n"
       << "  Traffic server API name; defaults to empty.\n\n"

       << "[-n|--traffic-server-api-version <version>]\n"
       << "  Traffic server API version; defaults to empty.\n\n"

       << "[-w|--traffic-server-worker-threads <threads>]\n"
       << "  Number of traffic server worker threads; defaults to 1 (inline processing,\n"
       << "  no queue dispatcher). When set to 1, requests are processed directly within\n"
       << "  the nghttp2 I/O thread, which is optimal for fast provisions (e.g. regex\n"
       << "  matching with static responses). When set above 1, a queue dispatcher model\n"
       << "  is activated: I/O threads enqueue requests and worker threads process them\n"
       << "  asynchronously. This helps when provision logic is slow (response delays,\n"
       << "  file I/O, etc.) as it keeps I/O threads responsive. For trivial logic, the\n"
       << "  dispatch overhead may negate any benefit.\n\n"

       << "[--admin-server-worker-threads <threads>]\n"
       << "  Number of admin server worker threads; defaults to "
       << ADMIN_SERVER_WORKER_THREADS_DEFAULT << " (max waiters + 1).\n"
       << "  Higher values allow more concurrent blocking wait requests.\n\n"

       << "[--traffic-server-max-worker-threads <threads>]\n"
       << "  Maximum number of worker threads; defaults to '--traffic-server-worker-threads'.\n"
       << "  When set higher, additional threads are created on demand to handle traffic\n"
       << "  spikes. Only effective when queue dispatcher is active (workers > 1).\n\n"

       << "[-t|--traffic-server-io-threads <threads>]\n"
       << "  Number of nghttp2 traffic server I/O threads; defaults to 1.\n"
       << "  Connections are assigned to threads round-robin, so multiple\n"
       << "  threads only help when multiple client connections are used.\n"
       << "  Admin server hardcodes " << ADMIN_NGHTTP2_SERVER_THREADS << " nghttp2 thread(s).\n\n"

       << "[--traffic-server-queue-dispatcher-max-size <size>]\n"
       << "  The queue dispatcher model (which is activated for more than 1 server worker)\n"
       << "  schedules a initial number of threads which could grow up to a maximum value\n"
       << "  (given by '--traffic-server-max-worker-threads').\n"
       << "  Optionally, a basic congestion control algorithm can be enabled by mean providing\n"
       << "  a non-negative value to this parameter. When the queue size grows due to lack of\n"
       << "  consumption capacity, a service unavailable error (503) will be answered skipping\n"
       << "  context processing when the queue size reaches the value provided; defaults to -1,\n"
       << "  which means that congestion control is disabled.\n\n"

#ifdef H2COMM_MAX_CONCURRENT_STREAMS
       << "[--traffic-server-max-concurrent-streams <streams>]\n"
       << "  Maximum number of concurrent HTTP/2 streams per connection advertised in\n"
       << "  the SETTINGS frame sent to the client; defaults to 256.\n\n"
#endif

       << "[-k|--traffic-server-key <path file>]\n"
       << "  Path file for traffic server key to enable SSL/TLS; insecured by default.\n\n"

       << "[-d|--traffic-server-key-password <password>]\n"
       << "  When using SSL/TLS this may provided to avoid 'PEM pass phrase' prompt at process\n"
       << "  start.\n\n"

       << "[-c|--traffic-server-crt <path file>]\n"
       << "  Path file for traffic server crt to enable SSL/TLS; insecured by default.\n\n"

       << "[--traffic-server-ca <path file>]\n"
       << "  Path file for the CA (PEM) that signs the client certificates: the traffic server\n"
       << "  requires and verifies them (mutual TLS), refusing clients without a certificate\n"
       << "  signed by it. Needs key (-k|--traffic-server-key) and crt (-c|--traffic-server-crt).\n"
       << "  Not applied to the admin interface (-s|--secure-admin). No client verification by\n"
       << "  default.\n\n"

       << "[-s|--secure-admin]\n"
       << "  When key (-k|--traffic-server-key) and crt (-c|--traffic-server-crt) are provided,\n"
       << "  only traffic interface is secured by default. This option secures admin interface\n"
       << "  reusing traffic configuration (key/crt/password).\n\n"

       << "[--schema <path file>]\n"
       << "  Path file for optional startup schema configuration.\n\n"

       << "[--vault <path file>]\n"
       << "  Path file for optional startup vault configuration.\n\n"

       << "[--dataset <path file>[:decode]]\n"
       << "  Path file for an optional startup dataset (rows read by the 'dataset' source),\n"
       << "  with the id of its basename without extension. With ':decode', every value is\n"
       << "  percent-decoded at load time. This parameter can occur multiple times.\n\n"

       << "[--traffic-server-matching <path file>]\n"
       << "  Path file for optional startup traffic server matching configuration.\n\n"

       << "[--traffic-server-provision <path file>]\n"
       << "  Path file for optional startup traffic server provision configuration.\n\n"

       << "[--traffic-client-endpoint <path file>]\n"
       << "  Path file for optional startup traffic client endpoint configuration.\n\n"

       << "[--traffic-client-provision <path file>]\n"
       << "  Path file for optional startup traffic client provision configuration.\n\n"

       << "[--traffic-server-ignore-request-body]\n"
       << "  Ignores traffic server request body reception processing as optimization in\n"
       << "  case that its content is not required by planned provisions (enabled by default).\n\n"

       << "[--traffic-server-dynamic-request-body-allocation]\n"
       << "  When data chunks are received, the server appends them into the final request body.\n"
       << "  In order to minimize reallocations over internal container, a pre reserve could be\n"
       << "  executed (by design, the maximum received request body size is allocated).\n"
       << "  Depending on your traffic profile this could be counterproductive, so this option\n"
       << "  disables the default behavior to do a dynamic reservation of the memory.\n\n"

       << "[--discard-data]\n"
       << "  Disables data storage for events processed (enabled by default).\n"
       << "  This invalidates some features like FSM related ones (in-state, out-state)\n"
       << "  or event-source transformations.\n"
       << "  This affects to both mock server-data and client-data storages,\n"
       << "  but normally both containers will not be used together in the same process instance.\n\n"

       << "[--discard-data-key-history]\n"
       << "  Disables data key history storage (enabled by default).\n"
       << "  Only latest event (for each key '[client endpoint/]method/uri')\n"
       << "  will be stored and will be accessible for further analysis.\n"
       << "  This limits some features like FSM related ones (in-state, out-state)\n"
       << "  or event-source transformations or client triggers.\n"
       << "  Implicitly disabled by option '--discard-data'.\n"
       << "  Ignored for server-unprovisioned events (for troubleshooting purposes).\n"
       << "  This affects to both mock server-data and client-data storages,\n"
       << "  but normally both containers will not be used together in the same process instance.\n\n"

       << "[--disable-purge]\n"
       << "  Skips events post-removal when a provision on 'purge' state is reached (enabled by default).\n\n"
       << "  This affects to both mock server-data and client-data purge procedures,\n"
       << "  but normally both flows will not be used together in the same process instance.\n\n"

       << "[--prometheus-port <port>]\n"
       << "  Prometheus local <port>; defaults to 8080.\n\n"

       << "[--prometheus-response-delay-seconds-histogram-boundaries <comma-separated list of doubles>]\n"
       << "  Bucket boundaries for response delay seconds histogram; no boundaries are defined by default.\n"
       << "  Scientific notation is allowed, i.e.: \"100e-6,200e-6,300e-6,400e-6,1e-3,5e-3,10e-3,20e-3\".\n"
       << "  This affects to both mock server and client processing time values, but normally both flows\n"
       << "  will not be used together in the same process instance. On the server, it's primarily aimed\n"
       << "  at controlling local bottlenecks, so it makes more sense to use it on the client endpoint.\n\n"

       << "[--prometheus-message-size-bytes-histogram-boundaries <comma-separated list of doubles>]\n"
       << "  Bucket boundaries for Rx/Tx message size bytes histogram; no boundaries are defined by default.\n"
       << "  This affects to both mock 'server internal/client external' message size values,\n"
       << "  but normally both flows will not be used together in the same process instance.\n\n"

       << "[--disable-metrics]\n"
       << "  Disables prometheus scrape port (enabled by default).\n\n"

       << "[--long-term-files-close-delay-usecs <microseconds>]\n"
       << "  Close delay after write operation for those target files with constant paths provided.\n"
       << "  Normally used for logging files: we should have few of them. By default, " << myConfiguration->getLongTermFilesCloseDelayUsecs() << "\n"
       << "  usecs are configured. Delay is useful to avoid I/O overhead under normal conditions.\n"
       << "  Zero value means that close operation is done just after writting the file.\n\n"

       << "[--short-term-files-close-delay-usecs <microseconds>]\n"
       << "  Close delay after write operation for those target files with variable paths provided.\n"
       << "  Normally used for provision debugging: we could have multiple of them. Traffic rate\n"
       << "  could constraint the final delay configured to avoid reach the maximum opened files\n"
       << "  limit allowed. By default, it is configured to " << myConfiguration->getShortTermFilesCloseDelayUsecs() << " usecs.\n"
       << "  Zero value means that close operation is done just after writting the file.\n\n"

       << "[--remote-servers-lazy-connection]\n"
       << "  By default connections are performed when adding client endpoints.\n"
       << "  This option configures remote addresses to be connected on demand.\n\n"

       << "[--traffic-client-connections <connections>]\n"
       << "  Number of HTTP/2 connections per client endpoint; defaults to 1.\n"
       << "  Each connection runs on its own I/O thread, so this is the primary\n"
       << "  knob for scaling client throughput. A single connection handles\n"
       << "  ~2,000 subs/s with typical transforms; adding connections scales\n"
       << "  linearly (3 connections ~ 4,000-4,500 subs/s on 8-core hardware).\n"
       << "  Requests are distributed round-robin across connections.\n"
       << "  Equivalent to using multiple endpoints but without range splitting.\n\n"
       << "  Sizing for real servers with latency:\n"
       << "    connections >= (target_rate x avg_response_time) / max_concurrent_streams\n\n"
       << "    Where max_concurrent_streams is the peer's HTTP/2 SETTINGS value.\n"
       << "    Check with: nghttp -v http://host:port/path 2>&1 | grep MAX_CONCURRENT\n\n"
       << "    Example assuming max_concurrent_streams=100:\n"
       << "      12,000 req/s with 0.9s avg response time:\n"
       << "      connections >= 12000 x 0.9 / 100 = 108\n\n"
       << "  Architecture: each connection = 1 dedicated I/O thread that handles\n"
       << "  HTTP/2 framing, response callbacks, and chain continuations (update,\n"
       << "  delete transforms run inline on the I/O thread). The CPS timer and\n"
       << "  initial request preparation run separately (timer thread or worker\n"
       << "  pool), so adding connections does not affect timer throughput.\n"
       << "  No separate I/O thread parameter is needed for the client side:\n"
       << "  connections = I/O threads.\n\n"

       << "[--traffic-client-worker-threads <threads>]\n"
       << "  Worker pool for client request preparation; defaults to auto-calculated\n"
       << "  based on connections and available cores:\n"
       << "    connections <= nproc: nproc - connections - 1 ("
       << std::max(0, (int)std::thread::hardware_concurrency() - 1 - 1) << " with 1 conn in this system)\n"
       << "    connections >  nproc: nproc - 2 ("
       << std::max(1, (int)std::thread::hardware_concurrency() - 2) << " in this system)\n"
       << "  Value of 0 disables the pool: transforms run on the timer thread\n"
       << "  (single-threaded, lower throughput but minimal memory overhead).\n"
       << "  The pool decouples the CPS timer from transform execution: the timer\n"
       << "  only increments the sequence and enqueues work, while worker threads\n"
       << "  execute transforms (JSON build, regex, math, vault) and dispatch\n"
       << "  asyncSend. Chain continuations run inline on I/O threads (not pooled).\n\n"
       << "  Sizing rule:\n"
       << "    connections <= nproc: workers = nproc - connections - 1\n"
       << "    connections >  nproc: workers = nproc/2 or higher\n\n"
       << "  These rules are now applied as the default. Override with\n"
       << "  --traffic-client-worker-threads if needed.\n\n"

       << "[--traffic-client-pool-max-pending <size>]\n"
       << "  Maximum pending dispatches in the worker pool; defaults to 0 (unlimited).\n"
       << "  When the pool queue exceeds this limit, new ticks are discarded to\n"
       << "  prevent unbounded memory growth. Lower values control memory better\n"
       << "  but reduce effective CPS. Monitor via GET /admin/v2/client/dispatch-latency.\n\n"

       << "[-V|--version]\n"
       << "  Program version.\n\n"

       << "[-h|--help]\n"
       << "  This help.\n\n"

       << "Typical use cases:\n\n"

       << "  Mock server (fast static responses):\n"
       << "    " << progname << " [--traffic-server-io-threads <N>]\n"
       << "    Default settings are optimal. Use '-t <N>' with N matching the number\n"
       << "    of client connections to distribute I/O load across threads.\n\n"

       << "  Mock server (simulated latency or heavy transforms):\n"
       << "    " << progname << " -w <N> [--traffic-server-max-worker-threads <M>]\n"
       << "    Workers handle slow provisions without blocking I/O threads.\n"
       << "    Add '--traffic-server-queue-dispatcher-max-size <S>' to enable\n"
       << "    congestion control (503 responses when queue exceeds S).\n\n"

       << "  Traffic client (load generator):\n"
       << "    " << progname << " --traffic-server-port 0 --traffic-client-connections 4\n"
       << "    Disable server with port 0. Connections scale I/O throughput.\n"
       << "    Worker pool auto-sizes based on connections and cores.\n"
       << "    Use --traffic-client-pool-max-pending to control memory growth\n"
       << "    during long runs.\n\n"

       << "  Tuning example (8-core machine, 3-step chain at 5000 subs/s):\n\n"
       << "    " << progname << " --traffic-server-port 0 \\\n"
       << "      --traffic-client-connections 4 \\\n"
       << "      --traffic-client-worker-threads 3 \\\n"
       << "      --traffic-client-pool-max-pending 30\n\n"
       << "    Rationale:\n"
       << "      connections=4  -> 4 I/O threads (~1,250 subs/s each)\n"
       << "      workers=3     -> nproc(8) - connections(4) - timer(1) = 3\n"
       << "      max-pending=30 -> controls memory; higher = more throughput\n"
       << "                        but more memory growth over time\n\n"
       << "    Measured results on 8-core Intel Xeon Gold 6240 @ 2.60 GHz:\n\n"
       << "      workers=1 max=10  -> ~2,810 subs/s, 15 MiB stable\n"
       << "      workers=4 max=25  -> ~4,824 subs/s, memory controlled\n"
       << "      workers=4 max=35  -> ~4,861 subs/s, memory controlled\n"
       << "      workers=6 max=30  -> ~4,908 subs/s, memory controlled\n"
       << "      workers=8 max=0   -> ~4,997 subs/s, 200 MiB in 8 min (no limit)\n\n"
       << "    Key: more workers + higher max-pending = more throughput but\n"
       << "    more memory growth. Find the sweet spot for your hardware and\n"
       << "    acceptable memory budget.\n\n"

       << "  Benchmark:\n"
       << "    " << progname << " --verbose --prometheus-response-delay-seconds-histogram-boundaries\n"
       << "      \"100e-6,200e-6,300e-6,400e-6,1e-3,5e-3,10e-3,20e-3\"\n"
       << "    Enables detailed latency histograms for performance analysis.\n\n"

       << '\n';


    if (rc != 0 && !errorMessage.empty())
    {
        ss << errorMessage << '\n';
    }

    myExit(rc);
}

// Turns string into number
int toNumber(const std::string& value)
{
    int result = 0;

    try
    {
        result = std::stoul(value, nullptr, 10);
    }
    catch (...)
    {
        usage(EXIT_FAILURE, std::string("Error in number conversion for '" + value + "' !"));
    }

    return result;
}

// Read parameter without value associated
bool readCmdLine(char** begin, char** end, const std::string& option)
{
    return (std::find(begin, end, option) != end);
}

// Read parameter with value associated
bool readCmdLine(char** begin, char** end, const std::string& option, std::string& value)
{
    char** itr = std::find(begin, end, option);

    if (itr == end) return false;

    if (++itr == end) {
        std::string msg = "Missing mandatory value for '";
        msg += option;
        msg += "'";
        usage(EXIT_FAILURE, msg);
    }

    value = *itr;
    return true;
}


///////////////////
// MAIN FUNCTION //
///////////////////

int main(int argc, char* argv[])
{
    srand(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count());

    progname = basename(argv[0]);

    // Traces
    ert::tracing::Logger::initialize(progname); // initialize logger (before possible myExit() execution):

    // General resources: timer io context, configuration and vault and file manager:
    myTimersIoContext = new boost::asio::io_context();
    myConfiguration = new h2agent::model::Configuration();
    myVault = new h2agent::model::Vault();
    myFileManager = new h2agent::model::FileManager(myTimersIoContext);
    mySocketManager = new h2agent::model::SocketManager(myTimersIoContext);

    // Parse command-line ///////////////////////////////////////////////////////////////////////////////////////
    std::string application_name = progname;
    bool ipv6 = false; // ipv4 by default
    std::string bind_address = "";
    std::string admin_port = "8074";
    std::string traffic_server_port = "8000";
    std::string traffic_server_api_name = "";
    std::string traffic_server_api_version = "";
    int traffic_server_worker_threads = 1;
    int traffic_server_io_threads = 1;
    int traffic_server_max_worker_threads = 1;
    int admin_server_worker_threads = ADMIN_SERVER_WORKER_THREADS_DEFAULT;
    int queue_dispatcher_max_size = -1; // no congestion control
#ifdef H2COMM_MAX_CONCURRENT_STREAMS
    uint32_t traffic_server_max_concurrent_streams = 256;
#endif
    std::string traffic_server_key_file = "";
    std::string traffic_server_key_password = "";
    std::string traffic_server_ca_file = "";
    std::string traffic_server_crt_file = "";
    bool admin_secured = false;
    bool traffic_server_ignore_request_body = false;
    bool traffic_server_dynamic_request_body_allocation = false;
    bool discard_data = false;
    bool discard_data_key_history = false;
    bool disable_purge = false;
    bool verbose = false;
    std::string schema_file = "";
    std::string traffic_server_matching_file = "";
    std::string traffic_server_provision_file = "";
    std::string traffic_client_endpoint_file = "";
    std::string traffic_client_provision_file = "";
    std::string vault_file = "";
    std::vector<std::string> dataset_files; // <path>[:decode]
    std::string prometheus_port = "8080";
    std::string prometheus_response_delay_seconds_histogram_boundaries = "";
    std::string prometheus_message_size_bytes_histogram_boundaries = "";
    bool disable_metrics = false;
    ert::metrics::bucket_boundaries_t responseDelaySecondsHistogramBucketBoundaries{};
    ert::metrics::bucket_boundaries_t messageSizeBytesHistogramBucketBoundaries{};


    std::string value;

    if (readCmdLine(argv, argv + argc, "-h")
            || readCmdLine(argv, argv + argc, "--help"))
    {
        usage(EXIT_SUCCESS);
    }

    if (readCmdLine(argv, argv + argc, "--name", value))
    {
        application_name = value;
    }

    if (readCmdLine(argv, argv + argc, "-l", value)
            || readCmdLine(argv, argv + argc, "--log-level", value))
    {
        if (!ert::tracing::Logger::setLevel(value))
        {
            usage(EXIT_FAILURE, "Invalid log level provided !");
        }
    }

    if (readCmdLine(argv, argv + argc, "-v")
            || readCmdLine(argv, argv + argc, "--verbose"))
    {
        verbose = true;
    }

    if (readCmdLine(argv, argv + argc, "--ipv6"))
    {
        ipv6 = true;
    }

    if (readCmdLine(argv, argv + argc, "-b", value)
            || readCmdLine(argv, argv + argc, "--bind-address", value))
    {
        bind_address = value;
    }

    if (readCmdLine(argv, argv + argc, "-a", value)
            || readCmdLine(argv, argv + argc, "--admin-port", value))
    {
        admin_port = value;
    }

    if (readCmdLine(argv, argv + argc, "-p", value)
            || readCmdLine(argv, argv + argc, "--traffic-server-port", value))
    {
        traffic_server_port = value;
    }

    if (readCmdLine(argv, argv + argc, "-m", value)
            || readCmdLine(argv, argv + argc, "--traffic-server-api-name", value))
    {
        traffic_server_api_name = value;
    }

    if (readCmdLine(argv, argv + argc, "-n", value)
            || readCmdLine(argv, argv + argc, "--traffic-server-api-version", value))
    {
        traffic_server_api_version = value;
    }

    if (readCmdLine(argv, argv + argc, "-t", value)
            || readCmdLine(argv, argv + argc, "--traffic-server-io-threads", value))
    {
        traffic_server_io_threads = toNumber(value);
        if (traffic_server_io_threads < 1)
        {
            usage(EXIT_FAILURE, "Invalid '--traffic-server-io-threads' value. Must be greater than 0.");
        }
    }

    if (readCmdLine(argv, argv + argc, "-w", value)
            || readCmdLine(argv, argv + argc, "--traffic-server-worker-threads", value))
    {
        traffic_server_worker_threads = toNumber(value);
        if (traffic_server_worker_threads < 1)
        {
            usage(EXIT_FAILURE, "Invalid '--traffic-server-worker-threads' value. Must be greater than 0.");
        }
        traffic_server_max_worker_threads = traffic_server_worker_threads;
        myConfiguration->setTrafficServerWorkerThreads(traffic_server_worker_threads);
    }

    if (readCmdLine(argv, argv + argc, "--traffic-server-max-worker-threads", value))
    {
        traffic_server_max_worker_threads = toNumber(value);
        if (traffic_server_max_worker_threads < traffic_server_worker_threads)
        {
            usage(EXIT_FAILURE, "Invalid '--traffic-server-max-worker-threads' value. Must be greater or equal than traffic server worker threads.");
        }
        myConfiguration->setTrafficServerMaxWorkerThreads(traffic_server_max_worker_threads);
    }

    if (readCmdLine(argv, argv + argc, "--traffic-server-queue-dispatcher-max-size", value))
    {
        queue_dispatcher_max_size = toNumber(value);
        if (traffic_server_worker_threads < 0) queue_dispatcher_max_size = -1;
        myConfiguration->setQueueDispatcherMaxSize(queue_dispatcher_max_size);
    }

#ifdef H2COMM_MAX_CONCURRENT_STREAMS
    if (readCmdLine(argv, argv + argc, "--traffic-server-max-concurrent-streams", value))
    {
        traffic_server_max_concurrent_streams = static_cast<uint32_t>(toNumber(value));
        if (traffic_server_max_concurrent_streams < 1)
        {
            usage(EXIT_FAILURE, "Invalid '--traffic-server-max-concurrent-streams' value. Must be greater than 0.");
        }
    }
#endif

    if (readCmdLine(argv, argv + argc, "--admin-server-worker-threads", value))
    {
        admin_server_worker_threads = toNumber(value);
        if (admin_server_worker_threads < 1)
        {
            usage(EXIT_FAILURE, "Invalid '--admin-server-worker-threads' value. Must be greater than 0.");
        }
    }

    if (readCmdLine(argv, argv + argc, "-k", value)
            || readCmdLine(argv, argv + argc, "--traffic-server-key", value))
    {
        traffic_server_key_file = value;
    }

    if (readCmdLine(argv, argv + argc, "-d", value)
            || readCmdLine(argv, argv + argc, "--traffic-server-key-password", value))
    {
        traffic_server_key_password = value;
    }

    if (readCmdLine(argv, argv + argc, "-c", value)
            || readCmdLine(argv, argv + argc, "--traffic-server-crt", value))
    {
        traffic_server_crt_file = value;
    }

    if (readCmdLine(argv, argv + argc, "--traffic-server-ca", value))
    {
        traffic_server_ca_file = value;
    }

    if (readCmdLine(argv, argv + argc, "-s")
            || readCmdLine(argv, argv + argc, "--secure-admin"))
    {
        admin_secured = true;
    }

    if (readCmdLine(argv, argv + argc, "--schema", value))
    {
        schema_file = value;
    }

    if (readCmdLine(argv, argv + argc, "--traffic-server-matching", value))
    {
        traffic_server_matching_file = value;
    }

    if (readCmdLine(argv, argv + argc, "--traffic-server-provision", value))
    {
        traffic_server_provision_file = value;
    }

    if (readCmdLine(argv, argv + argc, "--traffic-client-endpoint", value))
    {
        traffic_client_endpoint_file = value;
    }

    if (readCmdLine(argv, argv + argc, "--traffic-client-provision", value))
    {
        traffic_client_provision_file = value;
    }

    if (readCmdLine(argv, argv + argc, "--vault", value))
    {
        vault_file = value;
    }

    for (int k = 1; k < argc; k++) { // --dataset is repeatable
        if (std::string(argv[k]) != "--dataset") continue;
        if (k + 1 == argc) usage(EXIT_FAILURE, "Missing mandatory value for '--dataset'");
        dataset_files.emplace_back(argv[++k]);
    }

    if (readCmdLine(argv, argv + argc, "--traffic-server-ignore-request-body"))
    {
        traffic_server_ignore_request_body = true;
    }

    if (readCmdLine(argv, argv + argc, "--traffic-server-dynamic-request-body-allocation"))
    {
        traffic_server_dynamic_request_body_allocation = true;
    }

    if (readCmdLine(argv, argv + argc, "--discard-data"))
    {
        discard_data = true;
        discard_data_key_history = true; // implicitly
    }

    if (readCmdLine(argv, argv + argc, "--discard-data-key-history"))
    {
        discard_data_key_history = true;
    }

    if (readCmdLine(argv, argv + argc, "--disable-purge"))
    {
        disable_purge = true;
    }

    if (readCmdLine(argv, argv + argc, "--prometheus-port", value))
    {
        prometheus_port = value;
    }

    if (readCmdLine(argv, argv + argc, "--prometheus-response-delay-seconds-histogram-boundaries", value))
    {
        prometheus_response_delay_seconds_histogram_boundaries = loadHistogramBoundaries(value, responseDelaySecondsHistogramBucketBoundaries);
    }

    if (readCmdLine(argv, argv + argc, "--prometheus-message-size-bytes-histogram-boundaries", value))
    {
        prometheus_message_size_bytes_histogram_boundaries = loadHistogramBoundaries(value, messageSizeBytesHistogramBucketBoundaries);
    }

    if (readCmdLine(argv, argv + argc, "--disable-metrics"))
    {
        disable_metrics = true;
        myConfiguration->setDisableMetrics(true);
    }

    if (readCmdLine(argv, argv + argc, "--long-term-files-close-delay-usecs", value))
    {
        int iValue = toNumber(value);
        if (iValue < 0)
        {
            usage(EXIT_FAILURE, "Invalid '--long-term-files-close-delay-usecs' value. Must be greater or equal than 0.");
        }
        myConfiguration->setLongTermFilesCloseDelayUsecs(iValue);
    }

    if (readCmdLine(argv, argv + argc, "--short-term-files-close-delay-usecs", value))
    {
        int iValue = toNumber(value);
        if (iValue < 0)
        {
            usage(EXIT_FAILURE, "Invalid '--short-term-files-close-delay-usecs' value. Must be greater or equal than 0.");
        }
        myConfiguration->setShortTermFilesCloseDelayUsecs(iValue);
    }

    if (readCmdLine(argv, argv + argc, "--remote-servers-lazy-connection"))
    {
        myConfiguration->setLazyClientConnection(true);
    }

    if (readCmdLine(argv, argv + argc, "--traffic-client-connections", value))
    {
        int traffic_client_connections = toNumber(value);
        if (traffic_client_connections < 1)
        {
            usage(EXIT_FAILURE, "Invalid '--traffic-client-connections' value. Must be greater than 0.");
        }
        myConfiguration->setTrafficClientConnections(traffic_client_connections);
    }

    // Smart default for worker threads: depends on connections vs available cores.
    // When connections > nproc, I/O threads are mostly idle (waiting for remote responses),
    // so workers can use most of the CPU. Reserve 2 cores for timer + admin + OS.
    // When connections <= nproc, leave room for I/O threads + timer + OS.
    int nproc = (int)std::thread::hardware_concurrency();
    int client_connections = myConfiguration->getTrafficClientConnections();
    int traffic_client_worker_threads_pool;
    if (client_connections > nproc) {
        traffic_client_worker_threads_pool = std::max(1, nproc - 2);
    } else {
        traffic_client_worker_threads_pool = std::max(0, nproc - client_connections - 1);
    }
    if (readCmdLine(argv, argv + argc, "--traffic-client-worker-threads", value))
    {
        traffic_client_worker_threads_pool = toNumber(value);
        if (traffic_client_worker_threads_pool < 0)
        {
            usage(EXIT_FAILURE, "Invalid '--traffic-client-worker-threads' value. Must be 0 (disabled) or greater.");
        }
    }

    uint64_t traffic_client_pool_max_pending = 0;
    if (readCmdLine(argv, argv + argc, "--traffic-client-pool-max-pending", value))
    {
        traffic_client_pool_max_pending = toNumber(value);
    }

    // Logger verbosity
    ert::tracing::Logger::verbose(verbose);

    std::string gitVersion = h2agent::GIT_VERSION;
    if (readCmdLine(argv, argv + argc, "-V")
            || readCmdLine(argv, argv + argc, "--version"))
    {
        std::cout << (gitVersion.empty() ? "unknown version: not built on git repository, may be forked":gitVersion) << '\n';
        myExit(EXIT_SUCCESS);
    }

    // Secure options
    bool traffic_server_enabled = (toNumber(traffic_server_port) > 0);
    bool traffic_secured = (!traffic_server_key_file.empty() && !traffic_server_crt_file.empty());
    // A CA without a secured traffic server would leave it in clear text, accepting any client:
    // the opposite of what was asked, so it is an error (not ignored like the key password).
    if (!traffic_server_ca_file.empty() && traffic_server_enabled && !traffic_secured) {
        usage(EXIT_FAILURE, "'--traffic-server-ca' needs '--traffic-server-key' and '--traffic-server-crt' !");
    }
    bool hasPEMpasswordPrompt = (admin_secured && traffic_secured && traffic_server_key_password.empty());

    /////////////////////////////////////////////////////////////////////////////////////////////////////////////
    std::cout << programHeader();
    std::cout << currentDateTime() << ": Starting " << application_name << " " << (gitVersion.empty() ? "":gitVersion) << '\n';
    std::cout << '\n';
    std::cout << "Log level: " << ert::tracing::Logger::levelAsString(ert::tracing::Logger::getLevel()) << '\n';
    std::cout << "Verbose (stdout): " << (verbose ? "true":"false") << '\n';
    std::cout << "IP stack: " << (ipv6 ? "IPv6":"IPv4") << '\n';
    std::cout << "Admin local port: " << admin_port << '\n';

    // Server bind address for servers
    std::string bind_address_prometheus_exposer = bind_address;
    if (bind_address.empty()) {
        bind_address = (ipv6 ? "::" : "0.0.0.0"); // default bind address
        bind_address_prometheus_exposer = (ipv6 ? "[::]" : "0.0.0.0"); // default bind address prometheus exposer
    }

    std::cout << "Traffic server (mock server service): " << (traffic_server_enabled ? "enabled":"disabled") << '\n';

    if (traffic_server_enabled) {
        std::cout << "Traffic server local bind address: " << bind_address << '\n';
        std::cout << "Traffic server local port: " << traffic_server_port << '\n';
        std::cout << "Traffic server api name: " << ((traffic_server_api_name != "") ?  traffic_server_api_name : "<none>") << '\n';
        std::cout << "Traffic server api version: " << ((traffic_server_api_version != "") ?  traffic_server_api_version : "<none>") << '\n';

        std::cout << "Traffic server worker threads: " << traffic_server_worker_threads << '\n';
        std::cout << "Traffic server I/O threads: " << traffic_server_io_threads << '\n';
#ifdef H2COMM_MAX_CONCURRENT_STREAMS
        std::cout << "Traffic server max concurrent streams: " << traffic_server_max_concurrent_streams << '\n';
#endif
        if (traffic_server_worker_threads > 1) { // queue dispatcher is used
            std::cout << "Traffic server maximum worker threads: " << traffic_server_max_worker_threads << '\n';
            bool congestionControl = (queue_dispatcher_max_size >= 0);
            std::cout << "Traffic server queue dispatcher congestion control: " << (congestionControl ? "enabled":"disabled") << '\n';
            if (congestionControl) std::cout << "Traffic server queue dispatcher maximum size allowed: " << queue_dispatcher_max_size << '\n';
        }

        // h2agent threads may not be 100% busy. So there is not significant time stolen when there are i/o waits (timers for example)
        // even if planned threads (main(1) + admin server workers(hardcoded to 1) + admin nghttp2(1) + io timers(1) + traffic_server_threads + traffic_server_worker_threads)
        // are over hardware concurrency (unsigned int hardwareConcurrency = std::thread::hardware_concurrency();)

        std::cout << "Traffic server key password: " << ((traffic_server_key_password != "") ? "***" : "<not provided>") << '\n';
        std::cout << "Traffic server key file: " << ((traffic_server_key_file != "") ? traffic_server_key_file : "<not provided>") << '\n';
        std::cout << "Traffic server crt file: " << ((traffic_server_crt_file != "") ? traffic_server_crt_file : "<not provided>") << '\n';
        if (!traffic_secured) {
            std::cout << "SSL/TLS disabled: both key & certificate must be provided" << '\n';
            if (!traffic_server_key_password.empty()) {
                std::cout << "Traffic server key password was provided but will be ignored !" << '\n';
            }
        }

        std::cout << "Traffic server ca file: " << ((traffic_server_ca_file != "") ? traffic_server_ca_file : "<not provided>") << '\n';
        std::cout << "Traffic secured: " << (traffic_secured ? "yes":"no") << '\n';
        std::cout << "Traffic client certificate verification: " << ((traffic_secured && !traffic_server_ca_file.empty()) ? "yes (mutual TLS)":"no") << '\n';
    }

    std::cout << "Admin secured: " << (traffic_secured ? (admin_secured ? "yes":"no"):(admin_secured ? "ignored":"no")) << '\n';

    std::cout << "Schema configuration file: " << ((schema_file != "") ? schema_file :
              "<not provided>") << '\n';
    std::cout << "Vault configuration file: " << ((vault_file != "") ? vault_file :
              "<not provided>") << '\n';
    std::cout << "Dataset files: ";
    if (dataset_files.empty()) std::cout << "<not provided>";
    for (std::size_t k = 0; k < dataset_files.size(); k++) std::cout << (k ? ", " : "") << dataset_files[k];
    std::cout << '\n';

    std::cout << "Traffic server process request body: " << (!traffic_server_ignore_request_body ? "true":"false") << '\n';
    std::cout << "Traffic server pre reserve request body: " << (!traffic_server_dynamic_request_body_allocation ? "true":"false") << '\n';
    std::cout << "Data storage: " << (!discard_data ? "enabled":"disabled") << '\n';
    std::cout << "Data key history storage: " << (!discard_data_key_history ? "enabled":"disabled") << '\n';
    std::cout << "Purge execution: " << (disable_purge ? "disabled":"enabled") << '\n';

    if (traffic_server_enabled) {
        std::cout << "Traffic server matching configuration file: " << ((traffic_server_matching_file != "") ? traffic_server_matching_file : "<not provided>") << '\n';
        std::cout << "Traffic server provision configuration file: " << ((traffic_server_provision_file != "") ? traffic_server_provision_file : "<not provided>") << '\n';
    }
    std::cout << "Traffic client endpoint configuration file: " << ((traffic_client_endpoint_file != "") ? traffic_client_endpoint_file : "<not provided>") << '\n';
    std::cout << "Traffic client provision configuration file: " << ((traffic_client_provision_file != "") ? traffic_client_provision_file : "<not provided>") << '\n';

    if (disable_metrics) {
        std::cout << "Metrics (prometheus): disabled" << '\n';
    }
    else {
        std::cout << "Prometheus local bind address: " << bind_address_prometheus_exposer << '\n';
        std::cout << "Prometheus local port: " << prometheus_port << '\n';
        if (!responseDelaySecondsHistogramBucketBoundaries.empty()) {
            std::cout << "Prometheus 'response delay seconds' histogram boundaries: " << prometheus_response_delay_seconds_histogram_boundaries << '\n';
        }
        if (!messageSizeBytesHistogramBucketBoundaries.empty()) {
            std::cout << "Prometheus 'message size bytes' histogram boundaries: " << prometheus_message_size_bytes_histogram_boundaries << '\n';
        }
    }
    std::cout << "Long-term files close delay (usecs): " << myConfiguration->getLongTermFilesCloseDelayUsecs() << '\n';
    std::cout << "Short-term files close delay (usecs): " << myConfiguration->getShortTermFilesCloseDelayUsecs() << '\n';
    std::cout << "Remote servers lazy connection: " << (myConfiguration->getLazyClientConnection() ? "true":"false") << '\n';
    std::cout << "Traffic client connections: " << myConfiguration->getTrafficClientConnections() << '\n';
    std::cout << "Traffic client worker threads: " << traffic_client_worker_threads_pool << (traffic_client_worker_threads_pool == 0 ? " (disabled)" : "") << '\n';

    // Flush:
    std::cout << std::endl;

    // Capture TERM/INT signals for graceful exit:
    signal(SIGTERM, sighndl);
    signal(SIGINT, sighndl);

    // Prometheus
    myMetrics = (disable_metrics ? nullptr:new ert::metrics::Metrics);
    if (myMetrics) {
        std::string bind_address_port_prometheus_exposer = bind_address_prometheus_exposer + std::string(":") + prometheus_port;
        if(!myMetrics->serve(bind_address_port_prometheus_exposer)) {
            std::cerr << currentDateTime() << ": Initialization error in prometheus interface (" << bind_address_port_prometheus_exposer << "). Exiting ..." << '\n';
            myExit(EXIT_FAILURE);
        }
        myMetrics->enableProcessMetrics(application_name);
    }

    // FileManager/SafeFile metrics
    myFileManager->enableMetrics(myMetrics, application_name/*source label*/);

    // SocketManager/SafeSocket metrics
    mySocketManager->enableMetrics(myMetrics, application_name/*source label*/);

    // Admin server
    myAdminHttp2Server = new h2agent::http2::MyAdminHttp2Server("h2agent_admin_server", admin_server_worker_threads);
    myAdminHttp2Server->enableMetrics(myMetrics, {}, {}, application_name/*source label*/);
    myAdminHttp2Server->setApiName(AdminApiName);
    myAdminHttp2Server->setApiVersion(AdminApiVersion);
    myAdminHttp2Server->setProgramVersion(h2agent::GIT_VERSION);
    myAdminHttp2Server->setConfiguration(myConfiguration);
    myAdminHttp2Server->setVault(myVault);
    myAdminHttp2Server->setFileManager(myFileManager);
    myAdminHttp2Server->setSocketManager(mySocketManager);
    myAdminHttp2Server->setTimersIoContext(myTimersIoContext);
    myAdminHttp2Server->setMetricsData(myMetrics, responseDelaySecondsHistogramBucketBoundaries, messageSizeBytesHistogramBucketBoundaries, application_name); // for client connection class

    // Timers thread:
    std::thread tt([&] {
        boost::asio::executor_work_guard<boost::asio::io_context::executor_type> work(
            boost::asio::make_work_guard(*myTimersIoContext));
        myTimersIoContext->run();
    });

    // Client worker pool (transforms + asyncSend).
    // IMPORTANT: must be created BEFORE setClientWorkerIoContext() — passing a nullptr
    // silently disables the pool and all work falls back to the timer thread.
    // Value of 0 disables the pool (useful for A/B testing or single-threaded debugging).
    std::unique_ptr<boost::asio::executor_work_guard<boost::asio::io_context::executor_type>> clientWorkerPoolWork;
    std::vector<std::thread> clientWorkerPoolThreads;
    if (traffic_client_worker_threads_pool > 0) {
        myClientWorkerIoContext = new boost::asio::io_context();
        clientWorkerPoolWork = std::make_unique<boost::asio::executor_work_guard<boost::asio::io_context::executor_type>>(
                                   boost::asio::make_work_guard(*myClientWorkerIoContext));
        for (int i = 0; i < traffic_client_worker_threads_pool; i++) {
            clientWorkerPoolThreads.emplace_back([&] {
                myClientWorkerIoContext->run();
            });
        }
        myAdminHttp2Server->setClientWorkerIoContext(myClientWorkerIoContext); // after pool creation!
        myAdminHttp2Server->setMaxPendingPoolDispatches(traffic_client_pool_max_pending);
    }

    // Mock data (may be not used):
    myMockServerData = new h2agent::model::MockServerData();
    myMockClientData = new h2agent::model::MockClientData();

    // Blocking wait (long-poll) manager:
    myWaitManager = new h2agent::model::WaitManager();
    myWaitManager->setVault(myVault);
    myVault->setWaitManager(myWaitManager);
    myMockServerData->setWaitManager(myWaitManager);  // data waits
    myMockClientData->setWaitManager(myWaitManager);

    // SSE (Server-Sent Events) manager for vault event streaming:
    mySseManager = new h2agent::model::SseManager();
    myVault->setSseManager(mySseManager);
    myAdminHttp2Server->setSseManager(mySseManager);

    // Always set mock data on admin server (needed even when traffic server is disabled, e.g. client-only mode):
    myAdminHttp2Server->setMockServerData(myMockServerData);
    myAdminHttp2Server->setMockClientData(myMockClientData);
    myAdminHttp2Server->setWaitManager(myWaitManager);

    // Traffic server
    if (traffic_server_enabled) {
        myTrafficHttp2Server = new h2agent::http2::MyTrafficHttp2Server("h2agent_traffic_server", traffic_server_worker_threads, traffic_server_max_worker_threads, myTimersIoContext, queue_dispatcher_max_size);
        myTrafficHttp2Server->enableMetrics(myMetrics, responseDelaySecondsHistogramBucketBoundaries, messageSizeBytesHistogramBucketBoundaries, application_name/*source label*/);
        myTrafficHttp2Server->enableMyMetrics(myMetrics, application_name/*source label*/, responseDelaySecondsHistogramBucketBoundaries);
        myTrafficHttp2Server->setApiName(traffic_server_api_name);
        myTrafficHttp2Server->setApiVersion(traffic_server_api_version);
#ifdef H2COMM_MAX_CONCURRENT_STREAMS
        myTrafficHttp2Server->setMaxConcurrentStreams(traffic_server_max_concurrent_streams);
#endif

        myTrafficHttp2Server->setMockServerData(myMockServerData);
        // myAdminHttp2Server->setMockServerData already called above (unconditionally)

        myTrafficHttp2Server->setMockClientData(myMockClientData);
        // myAdminHttp2Server->setMockClientData already called above (unconditionally)
        myTrafficHttp2Server->setVault(myVault); // used by responseDelayMs()

        // Associate the traffic server to the admin server BEFORE loading startup
        // matching/provision configuration below. The serverMatching()/serverProvision()
        // guards reject the operation (404) when getHttp2Server() is null (pure client
        // mode). If this association happened after the startup load, that guard would
        // silently discard the configuration provided through --traffic-server-matching
        // and --traffic-server-provision.
        myAdminHttp2Server->setHttp2Server(myTrafficHttp2Server);
    }

    // Schema configuration
    std::string fileContent;
    nlohmann::json jsonObject;
    bool success = false;

    if (schema_file != "") {
        success = h2agent::model::getFileContent(schema_file, fileContent);
        std::string log = "Schema configuration load failed and will be ignored";
        if (success)
            success = h2agent::model::parseJsonContent(fileContent, jsonObject);

        if (success) {
            log += ": ";
            success = myAdminHttp2Server->schema(jsonObject, log);
        }

        if (!success) {
            std::cerr << currentDateTime() << ": " << log << std::endl;
        }
    }

    // Vault: loaded BEFORE the provisions, which may hold load-time references to
    // its entries (#{key}). myTrafficHttp2Server is already referenced in the admin
    // server (set within the traffic server creation block above):
    if (vault_file != "") {
        success = h2agent::model::getFileContent(vault_file, fileContent);
        std::string log = "Vault configuration load failed and will be ignored";
        if (success)
            success = h2agent::model::parseJsonContent(fileContent, jsonObject);

        if (success) {
            log += ": ";
            success = myAdminHttp2Server->vault(jsonObject, log);
        }

        if (!success) {
            std::cerr << currentDateTime() << ": " << log << std::endl;
        }
    }

    // Datasets: loaded with the vault, before the provisions (which read them at run time):
    for (const auto &entry : dataset_files) {
        static const std::string decodeSuffix = ":decode";
        const bool decode = (entry.size() > decodeSuffix.size() && entry.compare(entry.size() - decodeSuffix.size(), decodeSuffix.size(), decodeSuffix) == 0);
        const std::string path = decode ? entry.substr(0, entry.size() - decodeSuffix.size()) : entry;
        nlohmann::json summary;
        std::string error;
        if (myAdminHttp2Server->loadDataset("", path, decode, summary, error) != 200) {
            std::cerr << currentDateTime() << ": Dataset load failed and will be ignored: " << error << std::endl;
        }
    }

    // Traffic configuration
    if (traffic_server_enabled) {

        // Matching configuration
        if (traffic_server_matching_file != "") {
            success = h2agent::model::getFileContent(traffic_server_matching_file, fileContent);
            std::string log = "Server matching configuration load failed and will be ignored";
            if (success)
                success = h2agent::model::parseJsonContent(fileContent, jsonObject);

            if (success) {
                log += ": ";
                success = myAdminHttp2Server->serverMatching(jsonObject, log);
            }

            if (!success) {
                std::cerr << currentDateTime() << ": " << log << std::endl;
            }
        }

        // Provision configuration
        if (traffic_server_provision_file != "") {
            success = h2agent::model::getFileContent(traffic_server_provision_file, fileContent);
            std::string log = "Server provision configuration load failed and will be ignored";
            if (success)
                success = h2agent::model::parseJsonContent(fileContent, jsonObject);

            if (success) {
                log += ": ";
                std::string warning;
                success = myAdminHttp2Server->serverProvision(jsonObject, log, warning);
            }

            if (!success) {
                std::cerr << currentDateTime() << ": " << log << std::endl;
            }
        }

        // Server configuration:
        myTrafficHttp2Server->setReceiveRequestBody(!traffic_server_ignore_request_body);
        myTrafficHttp2Server->setPreReserveRequestBody(!traffic_server_dynamic_request_body_allocation);

        // Server data configuration:
        myTrafficHttp2Server->discardData(discard_data);
        myTrafficHttp2Server->discardDataKeyHistory(discard_data_key_history);
        myTrafficHttp2Server->disablePurge(disable_purge);
    }

    // Client data configuration:
    // The --discard-data, --discard-data-key-history and --disable-purge options are
    // documented (help & README) as affecting BOTH mock server-data and client-data
    // procedures. The client-data counters live in the admin server (which is always
    // created, including pure client mode with --traffic-server-port 0), so they are
    // wired here unconditionally, mirroring the server-data configuration above.
    myAdminHttp2Server->discardClientData(discard_data);
    myAdminHttp2Server->discardClientDataKeyHistory(discard_data_key_history);
    myAdminHttp2Server->disableClientPurge(disable_purge);

    // Client configuration
    if (traffic_client_endpoint_file != "") {
        success = h2agent::model::getFileContent(traffic_client_endpoint_file, fileContent);
        std::string log = "Client endpoint configuration load failed and will be ignored";
        if (success)
            success = h2agent::model::parseJsonContent(fileContent, jsonObject);

        if (success) {
            log += ": ";
            success = myAdminHttp2Server->clientEndpoint(jsonObject, log);
        }

        if (!success) {
            std::cerr << currentDateTime() << ": " << log << std::endl;
        }
    }

    if (traffic_client_provision_file != "") {
        success = h2agent::model::getFileContent(traffic_client_provision_file, fileContent);
        std::string log = "Client provision configuration load failed and will be ignored";
        if (success)
            success = h2agent::model::parseJsonContent(fileContent, jsonObject);

        if (success) {
            log += ": ";
            std::string warning;
            success = myAdminHttp2Server->clientProvision(jsonObject, log, warning);
        }

        if (!success) {
            std::cerr << currentDateTime() << ": " << log << std::endl;
        }
    }

    // Associate data containers:
    if (traffic_server_enabled) {
        myTrafficHttp2Server->setAdminData(myAdminHttp2Server->getAdminData()); // to retrieve mock behaviour configuration
        myTrafficHttp2Server->setClientProvisionTrigger([](const std::string &clientProvisionId, const std::string &inState) {
            myAdminHttp2Server->triggerClientProvision(clientProvisionId, inState);
        });
    }

    // Client certificate verification (mutual TLS), traffic interface only:
    if (traffic_server_enabled && traffic_secured && !traffic_server_ca_file.empty()) {
        myTrafficHttp2Server->setServerClientCaFile(traffic_server_ca_file);
    }

    // Server key password:
    if (!traffic_server_key_password.empty()) {
        if (traffic_server_enabled && traffic_secured) myTrafficHttp2Server->setServerKeyPassword(traffic_server_key_password);
        if (admin_secured) myAdminHttp2Server->setServerKeyPassword(traffic_server_key_password);
    }

    if (hasPEMpasswordPrompt) {
        std::cout << "You MUST wait for both 'PEM pass phrase' prompts (10 seconds between them) ..." << '\n';
        std::cout << "To avoid these prompts, you may provide '--server-key-password':" << '\n';
    }

    int rc1 = EXIT_SUCCESS;
    int rc2 = EXIT_SUCCESS;
    std::thread t1([&] { rc1 = myAdminHttp2Server->serve(bind_address, admin_port, admin_secured ? traffic_server_key_file:"", admin_secured ? traffic_server_crt_file:"", ADMIN_NGHTTP2_SERVER_THREADS);});

    if (hasPEMpasswordPrompt) std::this_thread::sleep_for(std::chrono::milliseconds(10000)); // This sleep is to separate prompts and allow cin to get both of them.
    // This is weird ! So, --server-key-password SHOULD BE PROVIDED for TLS/SSL

    std::thread t2([&] {
        if (myTrafficHttp2Server) {
            rc2 = myTrafficHttp2Server->serve(bind_address, traffic_server_port, traffic_server_key_file, traffic_server_crt_file, traffic_server_io_threads);
        }
    });
    // asyncronous serve: no thread:
    // rc1 = myAdminHttp2Server->serve(bind_address, admin_port, admin_secured ? traffic_server_key_file:"", admin_secured ? traffic_server_crt_file:"", <hardware concurrency here>, true /* asynchronous */);

    std::this_thread::sleep_for(std::chrono::seconds(1)); // wait for rc1/rc2 update from threads
    if (rc1 != EXIT_SUCCESS) myExit(rc1);
    if (rc2 != EXIT_SUCCESS) myExit(rc2);

    // Join timers thread
    tt.join();

    // Join client worker pool threads
    clientWorkerPoolWork.reset(); // release work guard so threads can exit
    for (auto& t : clientWorkerPoolThreads) t.join();

    // Join synchronous nghttp2 serve() threads
    t1.join();
    t2.join();

    myExit(EXIT_SUCCESS);
}

// Last in the file on purpose: astyle 3.1 (format.sh) mis-tracks a multi-line raw
// string and mis-indents whatever follows it that holds a string ending in ')'.
namespace
{
const char* programHeader()
{
    return R"(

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


)";
}
}
