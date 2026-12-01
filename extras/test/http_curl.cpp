// httpGet() with curl, for live.cpp.
#include <cstdio>

#include "MTConnectHttp.h"

namespace mtconnect {

bool httpGet(const std::string& url, std::string& body, std::string& error) {
  std::string command = "curl -s -m 10 -w '\\n%{http_code}' '" + url + "'";
  FILE* pipe = popen(command.c_str(), "r");
  body.clear();
  char buf[1024];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), pipe)) > 0) body.append(buf, n);
  pclose(pipe);

  size_t newline = body.rfind('\n');
  int status = newline == std::string::npos ? 0 : atoi(body.c_str() + newline + 1);
  body.resize(newline == std::string::npos ? 0 : newline);
  if (status == 0) {
    error = "Can't reach the agent";
    return false;
  }
  if (status != 200 && body.find("<MTConnectError") == std::string::npos) {
    error = "HTTP " + std::to_string(status);
    return false;
  }
  return true;
}

}  // namespace mtconnect
