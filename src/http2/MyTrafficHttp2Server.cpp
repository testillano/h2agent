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

#include <algorithm>
#include <boost/optional.hpp>
#include <sstream>
#include <map>
#include <errno.h>


#include <nlohmann/json.hpp>

#include <ert/tracing/Logger.hpp>
#include <ert/http2comm/Http.hpp>
#include <ert/http2comm/Http2Headers.hpp>

#include <MyTrafficHttp2Server.hpp>

#include <AdminData.hpp>
#include <MockServerData.hpp>
#include <Configuration.hpp>
#include <Vault.hpp>
#include <FileManager.hpp>
#include <SocketManager.hpp>
#include <functions.hpp>
#include <FailureStates.hpp>
#include <JsonDump.hpp>

namespace h2agent
{
namespace http2
{


MyTrafficHttp2Server::MyTrafficHttp2Server(const std::string &name, size_t workerThreads, size_t maxWorkerThreads, boost::asio::io_context *timersIoContext, int maxQueueDispatcherSize):
    ert::http2comm::Http2Server(name, workerThreads, maxWorkerThreads, timersIoContext, maxQueueDispatcherSize),
    admin_data_(nullptr) {

    server_data_ = true;
    server_data_key_history_ = true;
    purge_execution_ = true;
}

void MyTrafficHttp2Server::enableMyMetrics(ert::metrics::Metrics *metrics, const std::string &source, const ert::metrics::bucket_boundaries_t &responseDelaySecondsHistogramBucketBoundaries) {

    metrics_ = metrics;

    if (metrics_) {
        std::string src = source.empty() ? name_ : source;

        // Family labels are constant labels shared by all metrics in the family.
        // Use for invariant dimensions (e.g. {{"deployment", "canary"}} or {{"region", "eu-west-1"}}).
        // Variable dimensions like 'source' go as instance labels in Add() calls,
        // allowing multiple server endpoints to coexist in the same family.
        ert::metrics::labels_t familyLabels = {};

        ert::metrics::counter_family_t& cf = metrics->addCounterFamily("h2agent_traffic_server_provisioned_requests_counter", "Requests provisioned counter in h2agent_traffic_server", familyLabels);

        provisioned_requests_successful_counter_ = &(cf.Add({{"source", src}, {"result", "successful"}}));
        provisioned_requests_failed_counter_ = &(cf.Add({{"source", src}, {"result", "failed"}}));

        ert::metrics::counter_family_t& cf2 = metrics->addCounterFamily("h2agent_traffic_server_purged_contexts_counter", "Contexts purged counter in h2agent_traffic_server", familyLabels);

        purged_contexts_successful_counter_ = &(cf2.Add({{"source", src}, {"result", "successful"}}));
        purged_contexts_failed_counter_ = &(cf2.Add({{"source", src}, {"result", "failed"}}));

        failed_counter_family_ = &(metrics->addCounterFamily("h2agent_traffic_server_failed_counter", "Failed events counter in h2agent_traffic_server, by failure stage and reason", familyLabels));
        metrics_source_ = src;

        // Per provision (only those with an id) and stage:
        provision_metrics_.enable(metrics, "h2agent_traffic_server", src, responseDelaySecondsHistogramBucketBoundaries);
    }
}

// No restriction for a simulated node beyond these: the provision decides the answer.
const std::vector<std::string> &MyTrafficHttp2Server::methods()
{
    static const std::vector<std::string> list = {"POST", "GET", "PUT", "DELETE", "HEAD", "PATCH", "OPTIONS"};
    return list;
}

bool MyTrafficHttp2Server::isMethod(const std::string &method)
{
    const auto &list = methods();
    return std::find(list.begin(), list.end(), method) != list.end();
}

bool MyTrafficHttp2Server::checkMethodIsAllowed(
    const nghttp2::asio_http2::server::request& req,
    std::vector<std::string>& allowedMethods)
{
    allowedMethods = methods();
    return isMethod(req.method());
}

bool MyTrafficHttp2Server::checkMethodIsImplemented(
    const nghttp2::asio_http2::server::request& req)
{
    return isMethod(req.method());
}


bool MyTrafficHttp2Server::checkHeaders(const nghttp2::asio_http2::server::request&
                                        req)
{
    return true;
    /*
        auto ctype = req.header().find("content-type");
        auto ctype_end = std::end(req.header());

        return ((ctype != ctype_end) ? (ctype->second.value == "application/json") :
                false);
    */
}

std::string MyTrafficHttp2Server::dataConfigurationAsJsonString() const {
    nlohmann::json result;

    result["storeEvents"] = server_data_;
    result["storeEventsKeyHistory"] = server_data_key_history_;
    result["purgeExecution"] = purge_execution_;
    result["executionTrace"] = execution_trace_.load();
    result["needsStorage"] = admin_data_->getServerProvisionData().needsStorage();

    return h2agent::model::dumpJson(result);
}

std::string MyTrafficHttp2Server::configurationAsJsonString() const {
    nlohmann::json result;

    result["receiveRequestBody"] = receive_request_body_.load();
    result["preReserveRequestBody"] = pre_reserve_request_body_.load();

    return h2agent::model::dumpJson(result);
}

bool MyTrafficHttp2Server::receiveDataLen(const nghttp2::asio_http2::server::request& req) {
    LOGDEBUG(ert::tracing::Logger::debug("receiveRequestBody()",  ERT_FILE_LOCATION));

    // TODO: we could analyze req to get the provision and find out if request body is actually needed.
    // To cache the analysis, we should use complete URI as map key (data/len could be received in
    // chunks and that's why data/len reception sequence id is not valid and it is not provided by
    // http2comm library through this virtual method).

    return receive_request_body_.load();
}

bool MyTrafficHttp2Server::preReserveRequestBody() {
    return pre_reserve_request_body_.load();
}

void MyTrafficHttp2Server::receive(const std::uint64_t &receptionId,
                                   const nghttp2::asio_http2::server::request& req,
                                   const std::string &requestBody,
                                   const std::chrono::microseconds &receptionTimestampUs,
                                   unsigned int& statusCode, nghttp2::asio_http2::header_map& headers,
                                   std::string& responseBody, unsigned int &responseDelayMs)
{
    LOGDEBUG(ert::tracing::Logger::debug("receive()",  ERT_FILE_LOCATION));

    // see uri_ref struct (https://nghttp2.org/documentation/asio_http2.h.html#asio-http2-h)
    // Use const references to avoid unnecessary copies - nghttp2 returns const refs
    const std::string &method = req.method();
    // The uri is the received one, byte by byte (docs/api/README.md, "Server uri"):
    // the path is not percent-decoded (decoding loses information: '%2F' would be a
    // segment separator, '%3F' a query start, '%FF' a non UTF-8 byte in the key).
    const std::string &uriPath = req.uri().raw_path;
    const std::string &uriQuery = req.uri().raw_query; // parameter values may be percent-encoded

    // Move request body to internal encoded body data:
    h2agent::model::DataPart requestBodyDataPart(std::move(requestBody));

    // Busy threads:
    int currentBusyThreads = getQueueDispatcherBusyThreads();
    if (currentBusyThreads > 0) { // 0 when queue dispatcher is not used
        int maxBusyThreads = max_busy_threads_.load();
        if (currentBusyThreads > maxBusyThreads) {
            maxBusyThreads = currentBusyThreads;
            max_busy_threads_.store(maxBusyThreads);
        }
        LOGINFORMATIONAL(
        if (receptionId % 1000 == 0) {
        std::string msg = ert::tracing::Logger::asString("QueueDispatcher [workers/size/max-size]: %d/%d/%d | Busy workers [current/maximum reached]: %d/%d", getQueueDispatcherThreads(), getQueueDispatcherSize(), getQueueDispatcherMaxSize(), currentBusyThreads, maxBusyThreads);
            ert::tracing::Logger::informational(msg,  ERT_FILE_LOCATION);
        }
        );
    }

    LOGDEBUG(
        std::stringstream ss;
        // Original URI:
        std::string originalUri = uriPath;
    if (!uriQuery.empty()) {
    originalUri += "?";
    originalUri += uriQuery;
}
ss << "TRAFFIC REQUEST RECEIVED"
   << " | Reception id (general unique server sequence): " << receptionId
   << " | Method: " << method
   << " | Headers: " << ert::http2comm::headersAsString(req.header())
   << " | Uri: " << req.uri().scheme << "://" << req.uri().host << originalUri
   << " | Query parameters: " << ((getAdminData()->getServerMatchingData().getUriPathQueryParametersFilter() == h2agent::model::AdminServerMatchingData::Ignore) ? "ignored":"not ignored")
   << " | Body (as ascii string, dots for non-printable): " << requestBodyDataPart.asAsciiString();
   ert::tracing::Logger::debug(ss.str(), ERT_FILE_LOCATION);
);

// Matching configuration snapshot (held for the duration of this request):
    auto matchingConfig = getAdminData()->getServerMatchingData().getConfig();

    // Normalized URI: original URI with query parameters normalized (ordered) / Classification URI: may ignore, sort or pass by query parameters
    std::string normalizedUri = uriPath;
    std::string classificationUri = uriPath;

    // Query parameters transformation:
    std::map<std::string, std::string> qmap; // query parameters map
    if (!uriQuery.empty()) {
        char separator = ((matchingConfig->uri_path_query_parameters_separator == h2agent::model::AdminServerMatchingData::Ampersand) ? '&':';');
        std::string uriQueryNormalized;
        std::string *ptr_uriQueryNormalized = &uriQueryNormalized;
        qmap = h2agent::model::extractQueryParameters(uriQuery, ptr_uriQueryNormalized, separator); // needed even for 'Ignore' QParam filter type

        normalizedUri += "?";
        normalizedUri += uriQueryNormalized;

        switch (matchingConfig->uri_path_query_parameters_filter) {
        case h2agent::model::AdminServerMatchingData::PassBy:
            classificationUri += "?";
            classificationUri += uriQuery;
            break;
        case h2agent::model::AdminServerMatchingData::Sort:
            classificationUri += "?";
            classificationUri += uriQueryNormalized;
            break;
        case h2agent::model::AdminServerMatchingData::Ignore:
            break;
        }
    }

    LOGDEBUG(
        std::stringstream ss;
        ss << "Normalized Uri (server data event keys): " << req.uri().scheme << "://" << req.uri().host << normalizedUri;
        ert::tracing::Logger::debug(ss.str(), ERT_FILE_LOCATION);
    );

// Admin provision:
    const h2agent::model::AdminServerProvisionData & provisionData = getAdminData()->getServerProvisionData();

// Find mock context:
    std::string inState{};
    h2agent::model::Variables chainVariables{};
    h2agent::model::DataKey normalizedKey(method, normalizedUri);

    /*bool requestFound = */getMockServerData()->findLastRegisteredRequestState(normalizedKey, inState, chainVariables); // if not found, inState will be 'initial'

// Matching algorithm:
    h2agent::model::AdminServerMatchingData::AlgorithmType algorithmType = matchingConfig->algorithm;
    std::shared_ptr<h2agent::model::AdminServerProvision> provision(nullptr);

    LOGDEBUG(
        std::stringstream ss;
    if (algorithmType != h2agent::model::AdminServerMatchingData::FullMatchingRegexReplace) {
    ss << "Classification Uri: " << req.uri().scheme << "://" << req.uri().host << classificationUri;
        ert::tracing::Logger::debug(ss.str(), ERT_FILE_LOCATION);
    }
    );

    switch (algorithmType) {
    case h2agent::model::AdminServerMatchingData::FullMatching:
        LOGDEBUG(
            std::string msg = ert::tracing::Logger::asString("Searching 'FullMatching' provision for method '%s', classification uri '%s' and state '%s'", method.c_str(), classificationUri.c_str(), inState.c_str());
            ert::tracing::Logger::debug(msg, ERT_FILE_LOCATION);
        );
        provision = provisionData.find(inState, method, classificationUri);
        break;

    case h2agent::model::AdminServerMatchingData::FullMatchingRegexReplace:
        // In this case, our classification URI is pending to be transformed:
        classificationUri = std::regex_replace(classificationUri, matchingConfig->rgx, matchingConfig->fmt);
        LOGDEBUG(
            std::string msg = ert::tracing::Logger::asString("Classification Uri (after regex-replace transformation): %s", classificationUri.c_str());
            ert::tracing::Logger::debug(msg, ERT_FILE_LOCATION);
            msg = ert::tracing::Logger::asString("Searching 'FullMatchingRegexReplace' provision for method '%s', classification uri '%s' and state '%s'", method.c_str(), classificationUri.c_str(), inState.c_str());
            ert::tracing::Logger::debug(msg, ERT_FILE_LOCATION);
        );
        provision = provisionData.find(inState, method, classificationUri);
        break;
    case h2agent::model::AdminServerMatchingData::RegexMatching:
        LOGDEBUG(
            std::string msg = ert::tracing::Logger::asString("Searching 'RegexMatching' provision for method '%s', classification uri '%s' and state '%s'", method.c_str(), classificationUri.c_str(), inState.c_str());
            ert::tracing::Logger::debug(msg, ERT_FILE_LOCATION);
        );

        // as provision key is built combining inState, method and uri fields, a regular expression could also be provided for inState
        //  (method is strictly checked). TODO could we avoid this rare and unpredictable usage ?
        provision = provisionData.findRegexMatching(inState, method, classificationUri);
        break;
    }

    // Fall back to possible default provision (empty URI):
    if (!provision) {
        LOGDEBUG(
            std::string msg = ert::tracing::Logger::asString("No provision found for classification URI. Trying with default fallback provision for '%s'", method.c_str());
            ert::tracing::Logger::debug(msg, ERT_FILE_LOCATION);
        );

        provision = provisionData.find(inState, method, "");
    }

    if (provision) {

        LOGDEBUG(ert::tracing::Logger::debug("Provision successfully indentified !", ERT_FILE_LOCATION));
        provision->employ();

        // Per-provision metrics (provisions with an id):
        const std::string &provisionId = provision->getId();
        const ProvisionMetrics::Stage *provisionStage = provisionId.empty() ? nullptr : provision_metrics_.request(provisionId, provision->getInState());

        std::string outState;
        std::string outStateMethod;
        std::string outStateUri;
        std::vector<std::pair<std::string, std::string>> clientProvisionTriggers;

        // A stored request body is decoded anyway (event): decoding it here lets the provision
        // check a body announced as json which does not parse.
        if (server_data_) requestBodyDataPart.decode(req.header());

        // Process provision (the execution trace is only built when it will be stored):
        const bool traced = server_data_ && execution_trace_.load();
        nlohmann::json executionTrace = traced ? nlohmann::json::array() : nlohmann::json();
        nlohmann::json failures = nlohmann::json::array();
        std::optional<std::string> failReasonTemplate;  // set when a 'fail' target fired
        provision->transform(normalizedUri, uriPath, qmap, requestBodyDataPart, req.header(), receptionId,
                             statusCode, headers, responseBody, responseDelayMs, outState, outStateMethod, outStateUri, clientProvisionTriggers, chainVariables,
                             traced ? &executionTrace : nullptr, &failures, &failReasonTemplate);
        if (!failures.empty() && failed_counter_family_) {
            failed_counter_family_->Add({{"source", metrics_source_}, {"state", provision->getInState()}, {"reason", h2agent::model::metricReason(failures, failReasonTemplate)}}).Increment();
        }

        // The response and its delay are counted when it is sent (streamClose), with the final status code:
        if (provisionStage) {
            std::lock_guard<std::mutex> guard(pending_responses_mutex_);
            pending_responses_[receptionId] = {provision_metrics_.responseCounter(provisionId, provision->getInState(), statusCode), provisionStage->delay, receptionTimestampUs};
        }

        // Failures (the event state is the first one, already set by the provision):
        LOGWARNING(
        for (const auto &failure : failures) {
        const std::string state = h2agent::model::failedState(provision->getInState(), failure.value("reason", std::string("")));
            const std::string idInfo = provisionId.empty() ? "" : (" id '" + provisionId + "'");
            ert::tracing::Logger::warning(ert::tracing::Logger::asString("Failed server provision '%s %s'%s (inState '%s') -> '%s': %s", method.c_str(), normalizedUri.c_str(), idInfo.c_str(), inState.c_str(), state.c_str(), h2agent::model::failureDetail(failure).c_str()), ERT_FILE_LOCATION);
        }
        );

        // Special out-states (a failed event never purges):
        const bool failed = !failures.empty();
        if (purge_execution_ && outState == "purge" && !failed) {
            bool somethingDeleted = false;

            // Purge current key:
            getMockServerData()->clear(somethingDeleted, h2agent::model::EventKey(normalizedKey, ""));

            LOGDEBUG(
                std::string msg = ert::tracing::Logger::asString("Requested purge in out-state. Removal %s", somethingDeleted ? "successful":"failed");
                ert::tracing::Logger::debug(msg, ERT_FILE_LOCATION);
            );
            // metrics
            if(metrics_) {
                if (somethingDeleted) purged_contexts_successful_counter_->Increment();
                else purged_contexts_failed_counter_->Increment();
            }
        }
        else {
            bool hasVirtualMethod = !outStateMethod.empty();
            // A failure is the state of the current key (a foreign outState keeps its own):
            const std::string currentState = failed ? h2agent::model::stateAfterFailures(failures, provision->getInState(), outState) : (hasVirtualMethod ? provision->getOutState() : outState);

            // Store event context information
            if (server_data_) {
                normalizedKey.setProvisionUri(provision->getRequestUri()); // additional context
                auto loadedEvent = getMockServerData()->loadEvent(normalizedKey, inState, currentState, receptionTimestampUs, statusCode, req.header(), headers, requestBodyDataPart, responseBody, receptionId, responseDelayMs, server_data_key_history_ /* history enabled */, "", "", traced ? &executionTrace : nullptr, &failures, provisionId);

                // Register for sendingTimestampUs capture in streamClose:
                {
                    std::lock_guard<std::mutex> guard(pending_events_mutex_);
                    pending_events_[receptionId] = loadedEvent;
                }

                // Store chain variables for next outState link:
                getMockServerData()->storeChainVariables(normalizedKey, chainVariables);

                // Virtual storage:
                if (hasVirtualMethod) {
                    LOGWARNING(
                        if (outStateMethod == method && outStateUri.empty()) ert::tracing::Logger::warning(ert::tracing::Logger::asString("Redundant 'outState' foreign method with current provision one: '%s'", method.c_str()), ERT_FILE_LOCATION);
                    );
                    if (outStateUri.empty()) {
                        outStateUri = normalizedUri; // by default
                    }

                    h2agent::model::DataKey foreignKey(outStateMethod /* foreign method */, outStateUri /* foreign uri */);
                    foreignKey.setProvisionUri(provision->getRequestUri()); // additional context
                    getMockServerData()->loadEvent(foreignKey, inState, outState, receptionTimestampUs, statusCode, req.header(), headers, requestBodyDataPart, responseBody, receptionId, responseDelayMs, server_data_key_history_ /* history enabled */, method /* virtual method origin*/, normalizedUri /* virtual uri origin */, nullptr, nullptr, provisionId);
                }
            }
        }

        // Trigger client provisions (fire-and-forget), once the event is stored: the triggered
        // flow may read it (serverEvent source), and its first transformation runs right now
        // (a requestDelayMs only delays the sending):
        if (client_provision_trigger_) {
            for (const auto &trigger : clientProvisionTriggers) {
                client_provision_trigger_(trigger.first, trigger.second);
            }
        }

        // metrics
        if(metrics_) {
            provisioned_requests_successful_counter_->Increment();
        }
    }
    else {
        LOGDEBUG(
            std::string msg = ert::tracing::Logger::asString("Default fallback provision not found: returning status code 501 (Not Implemented).", method.c_str());
            ert::tracing::Logger::debug(msg, ERT_FILE_LOCATION);
        );

        statusCode = ert::http2comm::ResponseCode::NOT_IMPLEMENTED; // 501
        // Store even if not provision was identified (helps to troubleshoot design problems in test configuration):
        if (server_data_) {
            auto loadedEvent = getMockServerData()->loadEvent(normalizedKey, ""/* empty inState, which will be omitted in server data register */, ""/*outState (same as before)*/, receptionTimestampUs, statusCode, req.header(), headers, requestBodyDataPart, responseBody, receptionId, responseDelayMs, true /* history enabled ALWAYS FOR UNKNOWN EVENTS */);

            // Register for sendingTimestampUs capture in streamClose:
            {
                std::lock_guard<std::mutex> guard(pending_events_mutex_);
                pending_events_[receptionId] = loadedEvent;
            }
        }
        // metrics
        if(metrics_) {
            provisioned_requests_failed_counter_->Increment();
        }
    }


    LOGDEBUG(
        std::stringstream ss;
        ss << "RESPONSE TO SEND| StatusCode: " << statusCode << " | Headers: " << ert::http2comm::headersAsString(headers);
    if (!responseBody.empty()) {
    std::string output;
    h2agent::model::asAsciiString(responseBody, output);
        ss << " | Body (as ascii string, dots for non-printable): " << output;
    }
    ert::tracing::Logger::debug(ss.str(), ERT_FILE_LOCATION);
    );
}

void MyTrafficHttp2Server::streamClose(const std::uint64_t &receptionId) {

    // Per-provision response metrics (sent response):
    if (provision_metrics_.enabled()) {
        PendingResponse pending;
        bool found = false;
        {
            std::lock_guard<std::mutex> guard(pending_responses_mutex_);
            auto it = pending_responses_.find(receptionId);
            if (it != pending_responses_.end()) {
                pending = it->second;
                pending_responses_.erase(it);
                found = true;
            }
        }
        if (found) {
            const auto nowUs = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch());
            pending.responses->Increment();
            pending.delay->Observe((nowUs - pending.receptionTimestampUs).count() / 1000000.0);
        }
    }

    if (server_data_ && mock_server_events_data_) {
        std::shared_ptr<model::MockServerEvent> event;
        {
            std::lock_guard<std::mutex> guard(pending_events_mutex_);
            auto it = pending_events_.find(receptionId);
            if (it != pending_events_.end()) {
                event = it->second;
                pending_events_.erase(it);
            }
        }
        if (event) {
            auto sendingTimestampUs = std::chrono::duration_cast<std::chrono::microseconds>(
                                          std::chrono::system_clock::now().time_since_epoch());
            event->setSendingTimestampUs(sendingTimestampUs);
        }
    }
}

void MyTrafficHttp2Server::streamError(uint32_t errorCode, const std::string &serverName, const std::uint64_t &receptionId, const nghttp2::asio_http2::server::request &req) {

    // Inner class implementation (trace): "Error code: %d | Server: %s | Reception id: %llu | Request Method: %s | Request Uri: %s"
    //ert::http2comm::Http2Server::streamError(errorCode, serverName, receptionId, req);
    // For us, receptionId is the serverSequence.
    // Also, we will ignore the serverName as we have only 1 server in this application (h2agent_traffic_server), and the vault entry name itself, autoexplains.
    std::string msg = ert::tracing::Logger::asString("Error code: %d | Traffic server sequence (recvseq): %llu | Request Method: %s | Request Uri: %s", errorCode, receptionId, req.method().c_str(), req.uri().raw_path.c_str());
    ert::tracing::Logger::error(msg, ERT_FILE_LOCATION);


    // Update data map (mark response as incompleted) is costly: sequential search for receptionId, and we don't have here normalized URI to narrow the search
    // So, we will create a vault entry with key "__core:stream-error-traffic-server:<recvseq>:<method>:<uri>" and value "<error code>"
    // These variables are useful to inspect errors and discard server data (response sections), or at least interpret them as "intention to send".
    // We also have error logs for this kind of events.
    if (vault_ptr_) {
        static const std::string varPrefix = "__core:stream-error-traffic-server:";
        std::string var = varPrefix + std::to_string(receptionId) + ":" + req.method() + ":" + req.uri().raw_path;
        std::string val = std::to_string(errorCode);

        vault_ptr_->load(var, nlohmann::json(val)); // shall not exists: server sequence (reception id) is unique
        LOGDEBUG(ert::tracing::Logger::debug(ert::tracing::Logger::asString("Variable processed (%s = %s)", var.c_str(), val.c_str()), ERT_FILE_LOCATION));
    }
}

std::chrono::milliseconds MyTrafficHttp2Server::responseDelayMs(const std::uint64_t &receptionId) {

    bool exists{};
    long long ms_count{};

    if (vault_ptr_) {
        static const std::string varPrefix = "__core:response-delay-ms:";
        std::string var = varPrefix + std::to_string(receptionId);
        nlohmann::json val = vault_ptr_->get(var, exists);
        if (exists) {
            std::string valStr = h2agent::model::jsonToString(val);
            try {
                ms_count = std::stoll(valStr);
                LOGDEBUG(ert::tracing::Logger::debug(ert::tracing::Logger::asString("Variable processed successfully (%s = %s)", var.c_str(), valStr.c_str()), ERT_FILE_LOCATION));
            } catch (const std::invalid_argument& e) {
                LOGWARNING(ert::tracing::Logger::warning(ert::tracing::Logger::asString("Variable value is not a number (%s = %s)", var.c_str(), valStr.c_str()), ERT_FILE_LOCATION));
                return std::chrono::milliseconds::zero();
            } catch (const std::out_of_range& e) {
                LOGWARNING(ert::tracing::Logger::warning(ert::tracing::Logger::asString("Variable value invalid range (%s = %s)", var.c_str(), valStr.c_str()), ERT_FILE_LOCATION));
                return std::chrono::milliseconds::zero();
            }
        }
        else {
            LOGDEBUG(ert::tracing::Logger::debug(ert::tracing::Logger::asString("No additional dynamic response delay found (%s = <missing>)", var.c_str()), ERT_FILE_LOCATION));
        }
    }
    else {
        // This must not happen, that's hardcoded on main.cpp:
        ert::tracing::Logger::critical("You may need to set vault entry map to server instance: myTrafficHttp2Server->setVault(myVault);", ERT_FILE_LOCATION);
    }

    return std::chrono::milliseconds(ms_count);
}

}
}
