import pytest
import os
import time
from conftest import (
    ADMIN_CLIENT_PROVISION_URI, ADMIN_CLIENT_DATA_URI, ADMIN_SERVER_PROVISION_URI, ADMIN_SERVER_DATA_URI,
    VALID_CLIENT_ENDPOINT__RESPONSE_BODY, INVALID_CLIENT_PROVISION_SCHEMA__RESPONSE_BODY,
    string2dict, CLIENT_ENDPOINT_TEMPLATE
)

# PATCH and OPTIONS sent by the traffic client, towards the own traffic server
# (loopback endpoint), which answers them from its provisions. The CT traffic
# server has api name 'app' and version 'v1': every uri is under /app/v1.

H2AGENT_HOST = os.environ.get('H2AGENT_SERVICE_HOST', 'h2agent')
H2AGENT_TRAFFIC_PORT = int(os.environ.get('H2AGENT_SERVICE_PORT_HTTP2_TRAFFIC', 8000))
LOOPBACK_ENDPOINT = string2dict(CLIENT_ENDPOINT_TEMPLATE, id="loopback", port=H2AGENT_TRAFFIC_PORT)
LOOPBACK_ENDPOINT["host"] = H2AGENT_HOST

SERVER_PROVISIONS = [
    {
        "requestMethod": "PATCH",
        "requestUri": "/app/v1/devices/1",
        "responseCode": 204,
        "transform": [
            {"from": {"source": "requestBody"}, "to": {"target": "vault", "key": "patchReceived"}}
        ]
    },
    {
        "requestMethod": "OPTIONS",
        "requestUri": "/app/v1/devices",
        "responseCode": 200,
        "responseHeaders": {"content-type": "application/json"},
        "responseBody": {"features": "1"}
    }
]


def sentEvent(h2ac_admin, method, uri):
    response = h2ac_admin.get(ADMIN_CLIENT_DATA_URI + "?clientEndpointId=loopback&requestMethod=" + method + "&requestUri=" + uri + "&eventNumber=-1")
    assert response["status"] == 200
    return response["body"]


@pytest.mark.admin
def test_000_cleanup(admin_cleanup):
    admin_cleanup()


@pytest.mark.admin
def test_001_configure_endpoint_and_server_provisions(h2ac_admin, admin_client_endpoint):
    admin_client_endpoint(LOOPBACK_ENDPOINT, responseBodyRef=VALID_CLIENT_ENDPOINT__RESPONSE_BODY)
    response = h2ac_admin.postDict(ADMIN_SERVER_PROVISION_URI, SERVER_PROVISIONS)
    assert response["status"] == 201


@pytest.mark.admin
def test_002_configure_client_provisions(h2ac_admin):
    provisions = [
        {   # PATCH with a body (a partial update)
            "id": "update",
            "endpoint": "loopback",
            "expectedResponseStatusCode": 204,
            "requestMethod": "PATCH",
            "requestUri": "/app/v1/devices/1",
            "requestHeaders": {"content-type": "application/json-patch+json"},
            "requestBody": [{"op": "replace", "path": "/status", "value": "ACTIVE"}]
        },
        {   # OPTIONS without body
            "id": "features",
            "endpoint": "loopback",
            "expectedResponseStatusCode": 200,
            "requestMethod": "OPTIONS",
            "requestUri": "/app/v1/devices"
        },
        {   # PATCH set by the requestMethod target over the provision method
            "id": "updateByTarget",
            "endpoint": "loopback",
            "expectedResponseStatusCode": 204,
            "requestMethod": "POST",
            "requestUri": "/app/v1/devices/1",
            "requestHeaders": {"content-type": "application/json"},
            "requestBody": {"status": "SUSPENDED"},
            "transform": [
                {"from": {"source": "literal", "value": "PATCH"}, "to": {"target": "requestMethod"}}
            ]
        }
    ]
    response = h2ac_admin.postDict(ADMIN_CLIENT_PROVISION_URI, provisions)
    assert response["status"] == 201


@pytest.mark.client
def test_003_send_patch(h2ac_admin):
    response = h2ac_admin.post(ADMIN_CLIENT_PROVISION_URI + "/update/trigger")
    assert response["status"] == 200
    time.sleep(0.5)

    event = sentEvent(h2ac_admin, "PATCH", "/app/v1/devices/1")
    assert event["clientProvisionId"] == "update"
    assert event["responseStatusCode"] == 204
    assert event["requestBody"] == [{"op": "replace", "path": "/status", "value": "ACTIVE"}]

    # The server got it with its body
    response = h2ac_admin.get(ADMIN_SERVER_DATA_URI + "?requestMethod=PATCH&requestUri=/app/v1/devices/1&eventNumber=-1&eventPath=/requestBody")
    h2ac_admin.assert_response__status_body_headers(response, 200, [{"op": "replace", "path": "/status", "value": "ACTIVE"}])


@pytest.mark.client
def test_004_send_options(h2ac_admin):
    response = h2ac_admin.post(ADMIN_CLIENT_PROVISION_URI + "/features/trigger")
    assert response["status"] == 200
    time.sleep(0.5)

    event = sentEvent(h2ac_admin, "OPTIONS", "/app/v1/devices")
    assert event["clientProvisionId"] == "features"
    assert event["responseStatusCode"] == 200
    assert event["responseBody"] == {"features": "1"}


@pytest.mark.client
def test_005_send_patch_set_by_the_request_method_target(h2ac_admin):
    response = h2ac_admin.post(ADMIN_CLIENT_PROVISION_URI + "/updateByTarget/trigger")
    assert response["status"] == 200
    time.sleep(0.5)

    # Stored under the method actually sent
    event = sentEvent(h2ac_admin, "PATCH", "/app/v1/devices/1")
    assert event["clientProvisionId"] == "updateByTarget"
    assert event["responseStatusCode"] == 204

    response = h2ac_admin.get(ADMIN_SERVER_DATA_URI + "?requestMethod=PATCH&requestUri=/app/v1/devices/1&eventNumber=-1&eventPath=/requestBody")
    h2ac_admin.assert_response__status_body_headers(response, 200, {"status": "SUSPENDED"})


@pytest.mark.admin
def test_006_unknown_client_provision_method_is_rejected(admin_client_provision):
    for method in ["TRACE", "FOO", "patch"]:
        admin_client_provision({"id": "bad", "endpoint": "loopback", "requestMethod": method, "requestUri": "/x"},
                               responseBodyRef=INVALID_CLIENT_PROVISION_SCHEMA__RESPONSE_BODY, responseStatusRef=400)
