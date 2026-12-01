#include "MTConnectHttp.h"

#include <esp_crt_bundle.h>
#include <esp_http_client.h>

namespace mtconnect {

static const int TIMEOUT_MS = 10000;
static const size_t MAX_RESPONSE = 64 * 1024;

bool httpGet(const std::string& url, std::string& body, std::string& error) {
  esp_http_client_config_t cfg = {};
  cfg.url = url.c_str();
  cfg.crt_bundle_attach = esp_crt_bundle_attach;  // https agents
  cfg.timeout_ms = TIMEOUT_MS;

  esp_http_client_handle_t http = esp_http_client_init(&cfg);
  if (!http) {
    error = "Failed to create the HTTP client (out of memory?)";
    return false;
  }

  body.clear();
  int status = 0;
  int n = 0;
  esp_err_t err = esp_http_client_open(http, 0);
  if (err == ESP_OK) {
    esp_http_client_fetch_headers(http);
    status = esp_http_client_get_status_code(http);
    char buf[1024];
    while ((n = esp_http_client_read(http, buf, sizeof(buf))) > 0 && body.size() < MAX_RESPONSE) body.append(buf, n);
  }
  esp_http_client_cleanup(http);

  if (err != ESP_OK) {
    error = std::string("Can't reach the agent: ") + esp_err_to_name(err);
    return false;
  }
  if (n < 0) {
    error = "Connection lost while reading the response";
    return false;
  }
  if (body.size() >= MAX_RESPONSE) {
    error = "Response too large";
    return false;
  }
  // An MTConnectError (e.g. OUT_OF_RANGE) is handled by the caller through parseHeader()
  if (status != 200 && body.find("<MTConnectError") == std::string::npos) {
    error = "HTTP " + std::to_string(status);
    return false;
  }
  return true;
}

}  // namespace mtconnect
