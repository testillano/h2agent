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

#include <nghttp2/asio_http2_server.h>

#include <atomic>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <regex>
#include <cstdint>

#include <nlohmann/json.hpp>

#include <AdminSchema.hpp>
#include <TypeConverter.hpp>
#include <DataPart.hpp>
#include <Variables.hpp>


namespace h2agent
{
namespace engine
{
class Pipeline;
}
}

namespace h2agent
{
namespace model
{

// Provision key:
typedef std::string admin_server_provision_key_t; // <inState>#<method>#<uri>

class MockServerData;
class MockClientData;
class AdminData;
class Configuration;
class Vault;
class FileManager;
class SocketManager;


class AdminServerProvision
{
    std::atomic<bool> employed_{}; // set by traffic workers, read by admin (unused provisions)

    nlohmann::json json_{}; // provision reference

    admin_server_provision_key_t key_{}; // calculated in every load()
    std::regex regex_{}; // precompile key as possible regex for RegexMatching algorithm
    std::string literal_prefix_{}; // necessary prefix of every key the regex matches (RegexMatching prefilter)

    // Cached information:
    std::string in_state_{};
    std::string request_method_{};
    std::string request_uri_{};
    std::string id_{}; // optional, informative (events, per-provision metrics): not part of the key

    std::string out_state_{};
    unsigned int response_code_{};
    nghttp2::asio_http2::header_map response_headers_{};

    nlohmann::json response_body_{};
    std::string response_body_string_{};
    /* Tatsuhiro sends strings in response:
    int response_body_integer_{};
    double response_body_number_{};
    bool response_body_boolean_{};
    bool response_body_null_{};
    */

    unsigned int response_delay_ms_{};

    // Schemas:
    std::string request_schema_id_{};
    std::string response_schema_id_{};
    std::shared_ptr<h2agent::model::AdminSchema> request_schema_{};
    std::shared_ptr<h2agent::model::AdminSchema> response_schema_{};

    model::MockServerData *mock_server_events_data_{}; // just in case it is used
    model::MockClientData *mock_client_events_data_{}; // just in case it is used
    model::AdminData *admin_data_{}; // just in case it is used
    model::Configuration *configuration_{}; // just in case it is used
    model::Vault *vault_{}; // just in case it is used
    model::FileManager *file_manager_{}; // just in case it is used
    model::SocketManager *socket_manager_{}; // just in case it is used

    std::shared_ptr<h2agent::engine::Pipeline> engine_pipeline_{};  // 'transform' lowered + parsed once at load
    bool uses_request_body_source_{};  // some rule reads the request body (it must be decoded)
    bool uses_json_body_target_{};     // some rule writes the response json body (it is cloned)
    bool needs_storage_{};             // some rule reads or purges stored events

    // ':' (the reserved states level separator) is not allowed in a user state: an outState
    // written by a transformation with it is ignored (provision outState kept, with a warning)
    void keepUserStates(std::string &outState) const;


public:

    AdminServerProvision();

    // transform logic

    /**
     * Applies transformations vector over request received and ongoing response built
     * Also checks optional schema validation for incoming and/or outgoing traffic
     *
     * @param requestUri Request URI
     * @param requestUriPath Request URI path part
     * @param requestQueryParametersMap Query Parameters Map (if exists)
     * @param requestBodyDataPart Request Body data received (could be decoded if needed as source)
     * @param requestHeaders Request Headers Received
     * @param generalUniqueServerSequence HTTP/2 server monotonically increased sequence for every reception (unique)
     *
     * @param responseStatusCode Response status code filled by reference (if any transformation applies)
     * @param responseHeaders Response headers filled by reference (if any transformation applies)
     * @param responseBody Response body filled by reference (if any transformation applies)
     * @param responseDelayMs Response delay milliseconds filled by reference (if any transformation applies)
     * @param outState out-state for request context created, filled by reference (if any transformation applies)
     * @param outStateMethod method inferred towards a virtual server data entry created through a foreign out-state, filled by reference (if any transformation applies)
     * @param outStateUri uri inferred towards a virtual server data entry created through a foreign out-state, filled by reference (if any transformation applies)
     * @param executionTrace when given, the pipeline execution trace is appended there (json array)
     * @param failures when given, one entry is appended per failure, in evaluation order
     *        ({"reason": ..., <detail fields>}); then 'outState' is '__core:failed:<inState>:<reason>' (first one)
     * @param failReasonTemplate when given and a 'fail' target fires, its reason as written in the
     *        provision (unsubstituted, "" when none) is set there (failure metric label)
     */
    void transform( const std::string &requestUri,
                    const std::string &requestUriPath,
                    const std::map<std::string, std::string> &requestQueryParametersMap,
                    DataPart &requestBodyDataPart,
                    const nghttp2::asio_http2::header_map &requestHeaders,
                    std::uint64_t generalUniqueServerSequence,

                    unsigned int &responseStatusCode,
                    nghttp2::asio_http2::header_map &responseHeaders,
                    std::string &responseBody,
                    unsigned int &responseDelayMs,
                    std::string &outState,
                    std::string &outStateMethod,
                    std::string &outStateUri,
                    std::vector<std::pair<std::string, std::string>> &clientProvisionTriggers,
                    Variables &variables,
                    nlohmann::json *executionTrace = nullptr,
                    nlohmann::json *failures = nullptr,
                    std::optional<std::string> *failReasonTemplate = nullptr
                  );

    // setters:

    /**
     * Load provision information
     *
     * @param j Json provision object
     * @param regexMatchingConfigured provision load depends on matching configuration (priority regexp)
     *
     * @return Operation success
     */
    bool load(const nlohmann::json &j, bool regexMatchingConfigured);

    /**
     * Sets the internal mock server data,
     * just in case it is used in event source
     */
    void setMockServerData(model::MockServerData *p) {
        mock_server_events_data_ = p;
    }

    /**
     * Sets the internal mock client data,
     * just in case it is used in event source
     */
    void setMockClientData(model::MockClientData *p) {
        mock_client_events_data_ = p;
    }

    /**
     * Sets the admin data reference,
     * just in case it is used in SchemaId filter
     */
    void setAdminData(model::AdminData *p) {
        admin_data_ = p;
    }

    /**
     * Sets the configuration reference,
     * just in case it is used in event target
     */
    void setConfiguration(model::Configuration *p) {
        configuration_ = p;
    }

    /**
     * Sets the vault data reference,
     * just in case it is used in event source
     */
    void setVault(model::Vault *p) {
        vault_ = p;
    }

    /**
     * Sets the file manager reference,
     * just in case it is used in event target
     */
    void setFileManager(model::FileManager *p) {
        file_manager_ = p;
    }

    /**
     * Sets the socket manager reference,
     * just in case it is used in event target
     */
    void setSocketManager(model::SocketManager *p) {
        socket_manager_ = p;
    }

    /**
     * Provision is being employed
     */
    void employ() {
        employed_ = true;
    }

    // getters:

    /**
     * Gets the provision request uri which could be a regular expression
     * or a full-matched URI string
     *
     * @return Provision request URI
     */
    const admin_server_provision_key_t &getRequestUri() const {
        return request_uri_;
    }

    /**
     * Gets the provision id: optional, informative and non contractual (it may
     * repeat, to group provisions); empty when not provided
     *
     * @return Provision id
     */
    const std::string &getId() const {
        return id_;
    }

    /**
     * Gets the provision key as '<in-state>|<request-method>|<request-uri>'
     *
     * @return Provision key
     */
    const admin_server_provision_key_t &getKey() const {
        return key_;
    }

    /**
     * Json for class information
     *
     * @return Json object
     */
    const nlohmann::json &getJson() const {
        return json_;
    }

    /**
     * Precompiled regex for provision key
     *
     * @return regex
     */
    const std::regex &getRegex() const {
        return regex_;
    }

    /**
     * Literal prefix of the precompiled regex: every key it matches starts with it,
     * so a key not starting with it cannot match (the regex is skipped). Empty when
     * nothing is known (or without RegexMatching): no prefilter.
     *
     * @return literal prefix
     */
    const std::string &getLiteralPrefix() const {
        return literal_prefix_;
    }

    /** Provisioned out state
     *
     * @return Out state
     */
    const std::string &getOutState() const {
        return out_state_;
    }

    /** Provisioned in state
     *
     * @return In state
     */
    const std::string &getInState() const {
        return in_state_;
    }

    /** Provisioned response code
     *
     * @return Response code
     */
    unsigned int getResponseCode() const {
        return response_code_;
    }

    /** Provisioned response headers
     *
     * @return Response headers
     */
    const nghttp2::asio_http2::header_map &getResponseHeaders() const {
        return response_headers_;
    }

    /** Provisioned response body as json representation
     *
     * @return Response body as json representation
     */
    const nlohmann::json &getResponseBody() const {
        return response_body_;
    }

    /** Provisioned response body as string.
     *
     * This is useful as cached response data when the provision
     * response is not modified with transformation items.
     *
     * When the object is not a valid json, the data is
     * assumed as a readable string (TODO: refactor for multipart support)
     *
     * @return Response body string
     */
    const std::string &getResponseBodyAsString() const {
        return response_body_string_;
    }

    /** Provisioned response delay milliseconds
     *
     * @return Response delay milliseconds
     */
    unsigned int getResponseDelayMilliseconds() const {
        return response_delay_ms_;
    }

    /** Provisioned request schema reference
     *
     * @return Request schema to validate incoming traffic, nullptr if missing
     */
    std::shared_ptr<h2agent::model::AdminSchema> getRequestSchema();

    /** Provisioned response schema reference
     *
     * @return Response schema to validate outgoing traffic, nullptr if missing
     */
    std::shared_ptr<h2agent::model::AdminSchema> getResponseSchema();

    /** Provision was employed
     *
     * @return Boolean about if this provision has been used
     */
    bool employed() const {
        return employed_;
    }

    /**
     * Checks if this provision references event-dependent transformation types
     * (serverEvent/clientEvent as source or target — target with eraser source deletes events)
     *
     * @return True if any transformation requires stored events
     */
    bool needsStorage() const {
        return needs_storage_;
    }
};

}
}

