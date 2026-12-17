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

#include <vector>
#include <string>
#include <memory>
#include <cstdint>
#include <atomic>
#include <functional>
#include <chrono>
#include <unordered_map>
#include <mutex>

#include <boost/asio.hpp>

#include <JsonSchema.hpp>

#include <ert/metrics/Metrics.hpp>

#include <ert/http2comm/Http2Server.hpp>

#include <ProvisionMetrics.hpp>

namespace h2agent
{
namespace model
{
class MockServerData;
class MockServerEvent;
class MockClientData;
//class Configuration;
class Vault;
//class FileManager;
//class SocketManager;
class AdminData;
}

namespace http2
{

class MyTrafficHttp2Server: public ert::http2comm::Http2Server
{
    bool server_data_{};
    std::atomic<bool> execution_trace_{false}; // store the transformation pipeline trace in events
    bool server_data_key_history_{};
    bool purge_execution_{};

    model::AdminData *admin_data_{};
    model::MockServerData *mock_server_events_data_{};
    model::MockClientData *mock_client_events_data_{};

    // metrics:
    ert::metrics::Metrics *metrics_{};

    ert::metrics::counter_t *provisioned_requests_successful_counter_{};
    ert::metrics::counter_t *provisioned_requests_failed_counter_{};
    ert::metrics::counter_t *purged_contexts_successful_counter_{};
    ert::metrics::counter_t *purged_contexts_failed_counter_{};
    ert::metrics::counter_family_t *failed_counter_family_{};  // one counter per failure stage and reason
    std::string metrics_source_{};
    ProvisionMetrics provision_metrics_{};  // per provision (with an id) and stage

    // Map receptionId -> per-provision response metrics, completed in streamClose (response sent):
    struct PendingResponse {
        ert::metrics::counter_t *responses{};
        ert::metrics::histogram_t *delay{};
        std::chrono::microseconds receptionTimestampUs{};
    };
    std::unordered_map<std::uint64_t, PendingResponse> pending_responses_{};
    std::mutex pending_responses_mutex_{};

    std::atomic<int> max_busy_threads_{0};
    std::atomic<bool> receive_request_body_{true};
    std::atomic<bool> pre_reserve_request_body_{true};

    model::Vault* vault_ptr_{};

    std::function<void(const std::string& /*clientProvisionId*/, const std::string& /*inState*/)> client_provision_trigger_{};

    // Map receptionId -> event for O(1) sendingTimestampUs capture in streamClose:
    std::unordered_map<std::uint64_t, std::shared_ptr<model::MockServerEvent>> pending_events_{};
    std::mutex pending_events_mutex_{};

public:
    MyTrafficHttp2Server(const std::string &name, size_t workerThreads, size_t maxWorkerThreads, boost::asio::io_context *timersIoContext, int maxQueueDispatcherSize);
    ~MyTrafficHttp2Server() {;}

    /**
    * Enable metrics
    *
    * @param metrics Optional metrics object to compute counters
    * @param source Source label for prometheus metrics. If missing, class name will be taken (even being redundant with
    * family name prefix as will ease metrics filtering anyway). A good source convention could be the process name and
    * the endpoint identification:
    *
    * - h2agent[_traffic_server]: optional endpoint category, as it would be deducted from family name
    * - h2agentB
    */
    void enableMyMetrics(ert::metrics::Metrics *metrics, const std::string &source = "", const ert::metrics::bucket_boundaries_t &responseDelaySecondsHistogramBucketBoundaries = {});

    /** Methods served by the traffic server, also the 'allow' header of a 405 (POST, GET, PUT, DELETE, HEAD, PATCH, OPTIONS). */
    static const std::vector<std::string> &methods();

    /** Whether the traffic server serves this method (case sensitive, as HTTP methods). */
    static bool isMethod(const std::string &method);

    bool checkMethodIsAllowed(
        const nghttp2::asio_http2::server::request& req,
        std::vector<std::string>& allowedMethods);

    bool checkMethodIsImplemented(
        const nghttp2::asio_http2::server::request& req);

    bool checkHeaders(const nghttp2::asio_http2::server::request& req);

    bool receiveDataLen(const nghttp2::asio_http2::server::request& req); //virtual
    bool preReserveRequestBody(); //virtual

    void receive(const std::uint64_t &receptionId,
                 const nghttp2::asio_http2::server::request& req,
                 const std::string &requestBody,
                 const std::chrono::microseconds &receptionTimestampUs,
                 unsigned int& statusCode, nghttp2::asio_http2::header_map& headers,
                 std::string& responseBody, unsigned int &responseDelayMs);

    void streamError(uint32_t errorCode, const std::string &serverName, const std::uint64_t &receptionId, const nghttp2::asio_http2::server::request &req);
    void streamClose(const std::uint64_t &receptionId);
    std::chrono::milliseconds responseDelayMs(const std::uint64_t &receptionId);

    void setAdminData(model::AdminData *p) {
        admin_data_ = p;
    }
    model::AdminData *getAdminData() const {
        return admin_data_;
    }

    void setMockServerData(model::MockServerData *p) {
        mock_server_events_data_ = p;
    }
    model::MockServerData *getMockServerData() const {
        return mock_server_events_data_;
    }

    void setMockClientData(model::MockClientData *p) {
        mock_client_events_data_ = p;
    }
    model::MockClientData *getMockClientData() const {
        return mock_client_events_data_;
    }

    std::string dataConfigurationAsJsonString() const;
    std::string configurationAsJsonString() const;

    void discardData(bool discard = true) {
        server_data_ = !discard;
    }

    bool isDataStored() const {
        return server_data_;
    }

    void discardDataKeyHistory(bool discard = true) {
        server_data_key_history_ = !discard;
    }

    void disablePurge(bool disable = true) {
        purge_execution_ = !disable;
    }

    void enableExecutionTrace(bool enable = true) {
        execution_trace_.store(enable);
    }

    void setReceiveRequestBody(bool receive = true) {
        receive_request_body_.store(receive);
    }

    void setPreReserveRequestBody(bool preReserve = true) {
        pre_reserve_request_body_.store(preReserve);
    }

    // Used for re-schedule of delay timers through responseDelayMs()
    void setVault(model::Vault *p) {
        vault_ptr_ = p;
    }
    model::Vault *getVault() const {
        return vault_ptr_;
    }

    // Callback to trigger client provisions from server transformations
    void setClientProvisionTrigger(std::function<void(const std::string&, const std::string&)> trigger) {
        client_provision_trigger_ = std::move(trigger);
    }
};

}
}

