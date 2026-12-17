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
#include <cassert>
#include <string>
#include <regex>

#include <nlohmann/json.hpp>

#include <ert/tracing/Logger.hpp>

#include <AdminServerProvisionData.hpp>
#include <functions.hpp>
#include <JsonDump.hpp>


namespace h2agent
{
namespace model
{

AdminServerProvisionData::AdminServerProvisionData() {
    server_provision_schema_.setJson(h2agent::adminSchemas::server_provision); // won't fail
}

std::string AdminServerProvisionData::asJsonString(bool ordered, bool getUnused) const {

    nlohmann::json result = nlohmann::json::array();

    read_guard_t guard(rw_mutex_);
    if (ordered) {
        for (const auto &element : ordered_provisions_) {
            if (getUnused && element->employed()) continue;
            result.push_back(element->getJson());
        };
    }
    else {
        this->forEach([&](const KeyType& k, const ValueType& value) {
            if (!(getUnused && value->employed())) {
                result.push_back(value->getJson());
            }
        });
    }

    // Provision is shown as an array regardless if there is 1 item, N items or none ([]):
    return (h2agent::model::dumpJson(result));
}

AdminServerProvisionData::LoadResult AdminServerProvisionData::loadSingle(const nlohmann::json &j, bool regexMatchingConfigured, const common_resources_t &cr) {

    std::string error{};
    if (!server_provision_schema_.validate(j, error)) {
        return BadSchema;
    }

    // Provision object to fill:
    auto provision = std::make_shared<AdminServerProvision>();

    if (provision->load(j, regexMatchingConfigured)) {

        // Push the key in the map:
        admin_server_provision_key_t key = provision->getKey();

        // Push the key just in case we configure ordered algorithm 'RegexMatching'.
        // So, we always have both lists available; as each algorithm finds within the proper
        // list, we don't need to drop provisions when swaping the matching mode on the fly:
        write_guard_t guard(rw_mutex_);

        // Set common resources BEFORE adding to map and ordered list, so traffic
        // threads never see a provision with null resource pointers:
        provision->setAdminData(cr.AdminDataPtr);
        provision->setConfiguration(cr.ConfigurationPtr);
        provision->setVault(cr.VaultPtr);
        provision->setFileManager(cr.FileManagerPtr);
        provision->setSocketManager(cr.SocketManagerPtr);
        provision->setMockServerData(cr.MockServerDataPtr);
        provision->setMockClientData(cr.MockClientDataPtr);

        // A provision already loaded keeps its position (replaced in place):
        auto same = std::find_if(ordered_provisions_.begin(), ordered_provisions_.end(), [&key](const std::shared_ptr<AdminServerProvision> &p) {
            return p->getKey() == key;
        });
        if (same != ordered_provisions_.end()) *same = provision;
        else ordered_provisions_.push_back(provision);

        add(key, provision);

        return Success;
    }

    return BadContent;
}

AdminServerProvisionData::LoadResult AdminServerProvisionData::load(const nlohmann::json &j, bool regexMatchingConfigured, const common_resources_t &cr) {

    if (j.is_array()) {
        for (auto it : j) // "it" is of type json::reference and has no key() member
        {
            LoadResult result = loadSingle(it, regexMatchingConfigured, cr);
            if (result != Success)
                return result;
        }

        return Success;
    }

    return loadSingle(j, regexMatchingConfigured, cr);
}

bool AdminServerProvisionData::clear()
{
    write_guard_t guard(rw_mutex_);
    ordered_provisions_.clear();
    return Map::clear();
}

std::shared_ptr<AdminServerProvision> AdminServerProvisionData::find(const std::string &inState, const std::string &method, const std::string &uri) const {
    admin_server_provision_key_t key{};
    h2agent::model::calculateStringKey(key, inState, method, uri);

    bool exists{};
    auto result = get(key, exists);
    return (exists ? result:nullptr);
}

std::shared_ptr<AdminServerProvision> AdminServerProvisionData::findRegexMatching(const std::string &inState, const std::string &method, const std::string &uri) const {
    admin_server_provision_key_t key{};
    h2agent::model::calculateStringKey(key, inState, method, uri);

    // Insertion order, first match. A key not starting with the regex literal prefix
    // cannot match: the (costly) regex engine is skipped (see RegexPrefix.hpp).
    read_guard_t guard(rw_mutex_);
    for (const auto &provision : ordered_provisions_) {
        const std::string &prefix = provision->getLiteralPrefix();
        if (key.compare(0, prefix.size(), prefix) != 0) {
            // Debug builds check the prefilter never hides a match (no cost with NDEBUG):
            assert(!std::regex_match(key, provision->getRegex()) && "regex literal prefix hides a match");
            continue;
        }
        if (std::regex_match(key, provision->getRegex())) {
            return provision;
        }
    }

    return nullptr;
}

}
}

