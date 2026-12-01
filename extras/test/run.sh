#!/bin/sh
# Runs the library's logic on this computer. Usage: ./run.sh          offline tests
#                                                  ./run.sh live [s]  watch https://demo.mtconnect.org
set -e
cd "$(dirname "$0")"
mkdir -p build
SRC="../../src/MTConnectXml.cpp ../../src/MTConnectMachine.cpp ../../src/MTConnectAgent.cpp"
if [ "$1" = live ]; then
  c++ -std=c++17 -Wall -Ishim -I../../src $SRC http_curl.cpp live.cpp -o build/live
  build/live "${2:-60}"
else
  c++ -std=c++17 -Wall -Ishim -I../../src $SRC test.cpp -o build/test
  build/test
fi
