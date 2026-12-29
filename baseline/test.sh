#!/bin/sh
set -eu
for scenario in private-test-1 network-evolve puf-test-1; do
    echo "$scenario"
    iot "$scenario"
    iot "$scenario" --tamper
done
