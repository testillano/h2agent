import pytest
import json
from conftest import ADMIN_SERVER_DATA_URI, VALID_SERVER_PROVISIONS__RESPONSE_BODY, INVALID_SERVER_PROVISION_SCHEMA__RESPONSE_BODY


# PATCH and OPTIONS on the traffic server: served as any other method, the
# provision deciding the answer (no automatic semantics): e.g. a partial update
# of a device (PATCH) and the options of a collection (OPTIONS). The CT traffic
# server has api name 'app' and version 'v1': every uri is under /app/v1 (else 400).

PROVISIONS = [
  {
    "requestMethod": "PATCH",
    "requestUri": "/app/v1/devices/1",
    "responseCode": 204
  },
  {
    "requestMethod": "PATCH",
    "requestUri": "/app/v1/devices/2",
    "responseCode": 200,
    "responseHeaders": {"content-type": "application/json"},
    "responseBody": {"deviceId": "2", "status": "ACTIVE"}
  },
  {
    "requestMethod": "OPTIONS",
    "requestUri": "/app/v1/devices",
    "responseCode": 200,
    "responseHeaders": {"content-type": "application/json"},
    "responseBody": {"features": "1"}
  },
  # PATCH as a JSON merge patch (RFC 7386) of a stored document: the mergePatch filter
  {
    "requestMethod": "PUT",
    "requestUri": "/app/v1/pets/rex",
    "responseCode": 201,
    "transform": [
      {"from": {"source": "requestBody"}, "to": {"target": "vault", "key": "pet-rex"}}
    ]
  },
  {
    "requestMethod": "PATCH",
    "requestUri": "/app/v1/pets/rex",
    "responseCode": 204,
    "transform": [
      {"from": {"source": "requestBody"}, "to": {"target": "var", "name": "change"}},
      {"from": {"source": "vault", "key": "pet-rex"}, "filter": [{"op": "mergePatch", "value": "@{change}"}], "to": {"target": "vault", "key": "pet-rex"}}
    ]
  },
  {
    "requestMethod": "GET",
    "requestUri": "/app/v1/pets/rex",
    "responseCode": 200,
    "responseHeaders": {"content-type": "application/json"},
    "transform": [
      {"from": {"source": "vault", "key": "pet-rex"}, "to": {"target": "responseBody"}}
    ]
  }
]

MERGE_PATCH_HEADERS = {"content-type": "application/merge-patch+json"}


def allowHeaderMethods(response):
  # The allow header may come as one value or split by commas, depending on the client:
  return [m.strip() for v in response["headers"]["allow"] for m in v.decode("utf-8").split(",") if m.strip()]


@pytest.mark.admin
def test_000_cleanup(admin_cleanup):

  admin_cleanup()


@pytest.mark.admin
def test_001_i_want_to_provision_patch_and_options(admin_server_provision):

  admin_server_provision(PROVISIONS, responseBodyRef = VALID_SERVER_PROVISIONS__RESPONSE_BODY)


@pytest.mark.server
def test_002_i_want_to_answer_patch_without_body(h2ac_traffic):

  response = h2ac_traffic.request("PATCH", "/app/v1/devices/1", json.dumps([{"op": "replace", "path": "/status", "value": "ACTIVE"}]), {"content-type": "application/json-patch+json"})
  assert response["status"] == 204
  assert response["body"] == ""


@pytest.mark.server
def test_003_i_want_to_answer_patch_with_body(h2ac_traffic):

  response = h2ac_traffic.request("PATCH", "/app/v1/devices/2", json.dumps({"status": "ACTIVE"}), MERGE_PATCH_HEADERS)
  h2ac_traffic.assert_response__status_body_headers(response, 200, {"deviceId": "2", "status": "ACTIVE"})


@pytest.mark.server
def test_004_i_want_to_answer_options(h2ac_traffic):

  response = h2ac_traffic.request("OPTIONS", "/app/v1/devices")
  h2ac_traffic.assert_response__status_body_headers(response, 200, {"features": "1"})


@pytest.mark.admin
def test_005_i_want_to_find_patch_and_options_in_server_data(h2ac_admin):

  # The event key is method + uri, as for any other method:
  response = h2ac_admin.get(ADMIN_SERVER_DATA_URI + "?requestMethod=PATCH&requestUri=/app/v1/devices/2&eventNumber=-1&eventPath=/requestBody")
  h2ac_admin.assert_response__status_body_headers(response, 200, {"status": "ACTIVE"})

  response = h2ac_admin.get(ADMIN_SERVER_DATA_URI + "?requestMethod=OPTIONS&requestUri=/app/v1/devices")
  assert response["status"] == 200
  assert response["body"]["method"] == "OPTIONS"
  assert response["body"]["events"][0]["responseStatusCode"] == 200

  # Same uri, another method: a different key
  response = h2ac_admin.get(ADMIN_SERVER_DATA_URI + "?requestMethod=GET&requestUri=/app/v1/devices/2")
  assert response["status"] == 204


@pytest.mark.server
def test_006_i_want_to_merge_patch_a_stored_document(h2ac_traffic):

  response = h2ac_traffic.request("PUT", "/app/v1/pets/rex", json.dumps({"name": "Rex", "kind": "dog", "vet": {"name": "Dr. Who", "phone": "555"}}), {"content-type": "application/json"})
  assert response["status"] == 201
  response = h2ac_traffic.request("PATCH", "/app/v1/pets/rex", json.dumps({"age": 3, "kind": None, "vet": {"phone": "556"}}), MERGE_PATCH_HEADERS)
  assert response["status"] == 204
  response = h2ac_traffic.get("/app/v1/pets/rex")
  h2ac_traffic.assert_response__status_body_headers(response, 200, {"name": "Rex", "age": 3, "vet": {"name": "Dr. Who", "phone": "556"}})


@pytest.mark.server
def test_007_i_want_other_methods_to_be_not_allowed(h2ac_traffic):

  response = h2ac_traffic.request("TRACE", "/app/v1/devices")
  assert response["status"] == 405
  assert sorted(allowHeaderMethods(response)) == sorted(["POST", "GET", "PUT", "DELETE", "HEAD", "PATCH", "OPTIONS"])


@pytest.mark.server
def test_008_i_want_an_unprovisioned_patch_to_be_not_implemented(h2ac_traffic):

  # Allowed method, no provision for it: 501 as for any other method
  response = h2ac_traffic.request("PATCH", "/app/v1/devices/3", json.dumps({"status": "SUSPENDED"}), MERGE_PATCH_HEADERS)
  assert response["status"] == 501


@pytest.mark.admin
def test_009_i_want_an_unknown_provision_method_to_be_rejected(admin_server_provision):

  for method in ["TRACE", "FOO", "patch"]:
    admin_server_provision({"requestMethod": method, "requestUri": "/app/v1/x", "responseCode": 200},
                           responseBodyRef = INVALID_SERVER_PROVISION_SCHEMA__RESPONSE_BODY, responseStatusRef = 400)
