#include <JsonSchema.hpp>
#include <AdminSchemas.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>


const nlohmann::json ServerMatchingJson = R"({"algorithm":"FullMatching"})"_json;
const nlohmann::json ServerMatchingJson_nok = R"({"foo":"bar"})"_json; // mandatory missing: algorithm
const nlohmann::json ServerProvisionJson = R"({"requestMethod": "GET", "requestUri": "/foo/bar", "responseCode": 200})"_json;
const nlohmann::json ServerProvisionJson_nok = R"({"requestUri": "/foo/bar", "responseCode": 200})"_json; // mandatory missing: requestMethod
const nlohmann::json SchemaJson = R"({"id": "myRequestsSchema", "schema": {"$schema":"http://json-schema.org/draft-07/schema#","type":"object","additionalProperties":false,"properties":{"foo":{"type":"string"}},"required":["foo"]}})"_json;
const nlohmann::json SchemaJson_nok = R"({"id": "myRequestsSchema"})"_json; // mandatory missing: schema
const nlohmann::json VaultJson = R"({"var1": "value1", "var2": {"nested": true}})"_json;
const nlohmann::json VaultJson_nok = R"({"var.with.dots": "value"})"_json; // dots in key
const nlohmann::json VaultJson_nok2 = R"({"a.b": 1})"_json; // dots in key
const nlohmann::json ClientEndpointJson = R"({"id": "myClientEndpoint", "host": "localhost", "port": 8000, "secure": false, "permit": true})"_json;
const nlohmann::json ClientEndpointJson_nok = R"({"host": "localhost", "port": 8000, "secure": false, "permit": true})"_json; // mandatory missing: id


class jsonSchema_test : public ::testing::Test
{
public:
    h2agent::jsonschema::JsonSchema json_schema_{};
};

TEST_F(jsonSchema_test, InvalidSchema)
{
    nlohmann::json not_an_schema;
    EXPECT_FALSE(jsonSchema_test::json_schema_.setJson(not_an_schema));
    EXPECT_FALSE(jsonSchema_test::json_schema_.isAvailable());
}

TEST_F(jsonSchema_test, CheckSchemaMatching)
{
    EXPECT_TRUE(jsonSchema_test::json_schema_.setJson(h2agent::adminSchemas::server_matching));
    EXPECT_TRUE(jsonSchema_test::json_schema_.isAvailable());
    EXPECT_EQ(jsonSchema_test::json_schema_.getJson(), h2agent::adminSchemas::server_matching);
    std::string error{};
    EXPECT_TRUE(jsonSchema_test::json_schema_.validate(ServerMatchingJson, error));
    EXPECT_TRUE(error.empty());
}

TEST_F(jsonSchema_test, CheckSchemaServerProvision)
{
    EXPECT_TRUE(jsonSchema_test::json_schema_.setJson(h2agent::adminSchemas::server_provision));
    EXPECT_TRUE(jsonSchema_test::json_schema_.isAvailable());
    EXPECT_EQ(jsonSchema_test::json_schema_.getJson(), h2agent::adminSchemas::server_provision);
    std::string error{};
    EXPECT_TRUE(jsonSchema_test::json_schema_.validate(ServerProvisionJson, error));
    EXPECT_TRUE(error.empty());
    EXPECT_FALSE(jsonSchema_test::json_schema_.validate(ServerProvisionJson_nok, error));
    EXPECT_EQ(error, "At  of {\"requestUri\":\"/foo/bar\",\"responseCode\":200} - required property 'requestMethod' not found in object\n");
}

TEST_F(jsonSchema_test, CheckSchemaSchema)
{
    EXPECT_TRUE(jsonSchema_test::json_schema_.setJson(h2agent::adminSchemas::schema));
    EXPECT_TRUE(jsonSchema_test::json_schema_.isAvailable());
    EXPECT_EQ(jsonSchema_test::json_schema_.getJson(), h2agent::adminSchemas::schema);
    std::string error{};
    EXPECT_TRUE(jsonSchema_test::json_schema_.validate(SchemaJson, error));
    EXPECT_TRUE(error.empty());
    EXPECT_FALSE(jsonSchema_test::json_schema_.validate(SchemaJson_nok, error));
    EXPECT_EQ(error, "At  of {\"id\":\"myRequestsSchema\"} - required property 'schema' not found in object\n");
}

TEST_F(jsonSchema_test, CheckVaultSchema)
{
    EXPECT_TRUE(jsonSchema_test::json_schema_.setJson(h2agent::adminSchemas::vault));
    EXPECT_TRUE(jsonSchema_test::json_schema_.isAvailable());
    EXPECT_EQ(jsonSchema_test::json_schema_.getJson(), h2agent::adminSchemas::vault);
    std::string error{};
    EXPECT_TRUE(jsonSchema_test::json_schema_.validate(VaultJson, error));
    EXPECT_TRUE(error.empty());
    EXPECT_FALSE(jsonSchema_test::json_schema_.validate(VaultJson_nok, error));
    EXPECT_FALSE(error.empty());
    error.clear();
    EXPECT_FALSE(jsonSchema_test::json_schema_.validate(VaultJson_nok2, error));
    EXPECT_FALSE(error.empty());
}

TEST_F(jsonSchema_test, CheckSchemaClientEndpoint)
{
    EXPECT_TRUE(jsonSchema_test::json_schema_.setJson(h2agent::adminSchemas::client_endpoint));
    EXPECT_TRUE(jsonSchema_test::json_schema_.isAvailable());
    EXPECT_EQ(jsonSchema_test::json_schema_.getJson(), h2agent::adminSchemas::client_endpoint);
    std::string error{};
    EXPECT_TRUE(jsonSchema_test::json_schema_.validate(ClientEndpointJson, error));
    EXPECT_TRUE(error.empty());
    EXPECT_FALSE(jsonSchema_test::json_schema_.validate(ClientEndpointJson_nok, error));
    EXPECT_EQ(error, "At  of {\"host\":\"localhost\",\"permit\":true,\"port\":8000,\"secure\":false} - required property 'id' not found in object\n");
}

/*
TEST_F(jsonSchema_test, CheckSchemaClientProvision)
{
    EXPECT_TRUE(jsonSchema_test::json_schema_.setJson(h2agent::adminSchemas::client_provision));
    EXPECT_TRUE(jsonSchema_test::json_schema_.isAvailable());
    EXPECT_EQ(jsonSchema_test::json_schema_.getJson(), h2agent::adminSchemas::client_provision);
    std::string error{};
    EXPECT_TRUE(jsonSchema_test::json_schema_.validate(ClientProvisionJson, error));
    EXPECT_TRUE(error.empty());
    EXPECT_FALSE(jsonSchema_test::json_schema_.validate(ClientProvisionJson_nok, error));
    EXPECT_EQ(error, "xxxxxxxxx");
}
*/

// String formats: known ones are checked, unknown ones (OpenAPI) are annotations
const nlohmann::json FormatsSchema = R"({
  "$schema": "http://json-schema.org/draft-07/schema#",
  "type": "object",
  "properties": {
    "when": {"type": "string", "format": "date-time"},
    "where": {"type": "string", "format": "ipv4"},
    "id": {"type": "string", "format": "uuid"},
    "secret": {"type": "string", "format": "password"},
    "blob": {"type": "string", "format": "byte"},
    "count": {"type": "integer", "format": "int64"}
  }
})"_json;

TEST_F(jsonSchema_test, FormatKnownValid)
{
    EXPECT_TRUE(jsonSchema_test::json_schema_.setJson(FormatsSchema));
    std::string error{};
    EXPECT_TRUE(jsonSchema_test::json_schema_.validate(R"({"when": "2026-11-28T21:10:53+00:00", "where": "10.0.0.1", "id": "123e4567-e89b-12d3-a456-426614174000"})"_json, error));
    EXPECT_TRUE(error.empty());
}

TEST_F(jsonSchema_test, FormatKnownInvalid)
{
    EXPECT_TRUE(jsonSchema_test::json_schema_.setJson(FormatsSchema));
    std::string error{};
    EXPECT_FALSE(jsonSchema_test::json_schema_.validate(R"({"when": "tomorrow"})"_json, error));
    EXPECT_FALSE(error.empty());
    error.clear();
    EXPECT_FALSE(jsonSchema_test::json_schema_.validate(R"({"where": "10.0.0.300"})"_json, error));
    EXPECT_FALSE(error.empty());
    error.clear();
    EXPECT_FALSE(jsonSchema_test::json_schema_.validate(R"({"id": "not-a-uuid"})"_json, error));
    EXPECT_FALSE(error.empty());
}

TEST_F(jsonSchema_test, FormatUnknownIsAnnotation)
{
    EXPECT_TRUE(jsonSchema_test::json_schema_.setJson(FormatsSchema));
    std::string error{};
    EXPECT_TRUE(jsonSchema_test::json_schema_.validate(R"({"secret": "@@@", "blob": "@@@", "count": 7})"_json, error));
    EXPECT_TRUE(error.empty());
}

TEST(jsonSchemaFormatCheck, Direct)
{
    EXPECT_NO_THROW(h2agent::jsonschema::JsonSchema::formatCheck("date-time", "2026-11-29T23:59:58+00:00"));
    EXPECT_THROW(h2agent::jsonschema::JsonSchema::formatCheck("date-time", "2026-13-29"), std::invalid_argument);
    EXPECT_THROW(h2agent::jsonschema::JsonSchema::formatCheck("uuid", "anything"), std::invalid_argument);
    EXPECT_NO_THROW(h2agent::jsonschema::JsonSchema::formatCheck("password", "anything")); // unknown: annotation
    EXPECT_NO_THROW(h2agent::jsonschema::JsonSchema::formatCheck("iri", "anything")); // draft-07 built-in the library does not check
    EXPECT_NO_THROW(h2agent::jsonschema::JsonSchema::formatCheck("", ""));
}
