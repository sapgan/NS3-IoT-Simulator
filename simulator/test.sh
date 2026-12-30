#!/bin/sh
set -eu
exec ctest --test-dir /src/build --output-on-failure -j 4
