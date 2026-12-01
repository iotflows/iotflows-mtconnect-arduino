#pragma once

#include <string>

namespace mtconnect {

/** GET a URL. False if it can't be reached or returns an HTTP error that isn't an MTConnectError. */
bool httpGet(const std::string& url, std::string& body, std::string& error);

}  // namespace mtconnect
