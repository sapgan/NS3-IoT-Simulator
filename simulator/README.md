# Recovered NS-3 IoT simulator

Run from the repository root in PowerShell with Linux containers enabled.
The image builds the original Block and Blockchain classes alongside the recovered
station applications. It runs the suite as an unprivileged user without network access.

```powershell
docker build -f simulator/Dockerfile -t iot-baseline .
docker run --rm --network none iot-baseline
docker run --rm --network none iot-baseline iot private-test-1 --tcp6
docker run --rm --network none iot-baseline iot network-evolve --radio=zigbee --tcp6 --samples=3
docker run --rm --network none iot-baseline iot puf-test-1 --extra=48 --tcp6
```

A failed experiment exits nonzero. The default command runs CTest. Run one test with
`docker run --rm --network none iot-baseline ctest --test-dir build -V -R chapter5`.
Rebuild after code changes. The Linux build uses CMake, C++23, libns3-dev 3.48-1
from Debian forky and OpenSSL. Forky is a moving repository. Retain the built image
for repeat runs if the pinned package revision leaves the mirror.

## Results and custom experiments

```powershell
New-Item -ItemType Directory -Force recovery-results
docker run --rm --network none -v "${PWD}/recovery-results:/out" iot-baseline python3 simulator/sweep.py simulator/experiments.json /out
```

The output directory receives report.html, runs.json and runs.csv. Each row in
[experiments.json](experiments.json) starts a fresh process. To use another file
without rebuilding, add a read-only volume such as
`-v "${PWD}/custom.json:/cases.json:ro"` before the image name and substitute
`/cases.json` for `simulator/experiments.json`. The sweep returns nonzero if a
run fails and includes the error in the report. The CI workflow also uses this runner.

| Option | Meaning |
|---|---|
| --tcp6 | Signed frames over TCP/IPv6, forwarded by station applications along shortest paths. Default is routed UDP/IPv4. |
| --delay-ms, --rate-mbps | Per-link delay and data rate. Defaults 2 and 10. Use --delay-ms=5 syntax. |
| --seed, --loss-ppm | Seed for ns-3 and proposal timing, and per-packet receive loss in parts per million. Defaults 1 and 0. |
| --extra, --samples | Add 0–48 endpoints, paired in order. An odd last endpoint only registers. Send 1–100 synthetic samples per session, 10 ms apart. |
| --radio | lte, zigbee or 6lowpan. Without this flag a local sensor generates values. |
| --block-ms, --mean-block-ms | Choose fixed or geometric proposal delays, 0–100 ms. Zero defaults to immediate proposals. |
| --crypto-us | Fixed outbound signed-frame processing delay, default 0. |
| --tx-nj-byte, --rx-nj-byte | Optional energy assumptions in nJ per signed byte. Both default to zero and energy is then null. |
| --tamper, --replay | Separate negative tests. Change session signatures or repeat encrypted readings. |
| --outage | Application outage for Validator 1 or Gateway 3 in the original private or layered scenario. No extra nodes. |
| --lifecycle | Private fixture with removal and readmission of Validator 6, negative enrollment checks, revocation and replacement of Node 12's key. Run without extra nodes or outage. |

## Chapter 5 reference

| Experiment | Stations / links | Initiator → peer | Checks |
|---|---|---|---|
| private-test-1 | 15 / 24 | 10 → 7, 11 → 15 | Five CCA certificates. Node 13 misses 14 before 14 enrolls. |
| network-evolve | 11 / 10 | 4 → 6, 10 → 8 | Gateways 3, 7 and 9 verify and forward six child enrollments. |
| puf-test-1 | 12 / 12 | 100 → 107, 102 → 101 | Four validators replicate eight device identities. |

The independent [fixture](parity.py) checks 39 events and six confirmations
from sections 5.1–5.3. It checks the ordering of the missing-key event, not the
entire transcript. Page 58 gives Validator 7 for Node 107 despite having four
validators. We use Validator 4 from the subsequent public-key log. The historical
e656a84 drivers printed exchanges before Simulator::Run. No historical run-time
measurements can be inferred from those lines.

## Architecture and extension points

* [Topology](topology.h) defines edges, ownership and sessions. [Stations](stations.h)
  defines the three Node subclasses. Extend Sensor::sample in [sensor.h](sensor.h).
  Sample fields are ID, sequence, temperature in tenths of °C, relative humidity
  percent and a motion bit.
* [Radio](radio.h) connects a transducer to its station by LTE/EPC, IEEE 802.15.4
  with IPv6/6LoWPAN, or a dedicated [Zigbee](zigbee.h) network using direct join
  and NWK delivery. This first hop carries plaintext synthetic readings. The
  station-to-station path uses point-to-point links. Counts in reports exclude
  radio peripherals. Zigbee APS profiles and physical PUFs are outside the model.
* [Protocol](protocol.cc) coordinates signed enrollment, certificate changes, key
  lookup, RSA-OAEP session setup and AES-256-GCM readings. Enrollment trust
  is provisioned out of band. Keys are fresh for every run. The receiver checks
  sequence numbers and the experiment compares decrypted values with sent samples.
* [Ledger](ledger.h) checks cumulative Merkle roots and one vote per issuer
  and parent. Each validator stores one original ns3::Blockchain per issuer.
  A strict majority of the configured validators finalizes a record. Conflicting
  children are rejected. Offline Validator 1 requests journal replay. Children
  retry enrollment after a scheduled gateway recovery. These are bounded fixtures.
  CCA membership changes occur during a quiet interval with fixed quorum size.
  This is a simulation of permissioned publication, not proof of Byzantine
  fault tolerance. Proposal timing follows the legacy fixed/geometric approach.
* [Metrics](metrics.h) reports average simulated milliseconds to local registration,
  proposal-to-replica commit, key reply and confirmed session. Registration uses
  the most recent attempt. Frame delivery counts arrivals before signature checks.
  Byte and energy figures cover signed application frames only, excluding transport
  headers, forwarding hops, radio and idle power. Host CPU seconds and peak RSS
  in KiB describe the process. Commits per second divides local commits by the
  scheduled experiment window, excluding transport startup. The window scales
  with rate, delay, processing costs and batch size. Compare matching settings.
  High loss can cause a run to fail. Missing measurements are not evidence of
  successful delivery.

## Compatibility

The supported entry point is the CMake target above. The Waf tree, old scratch
drivers, custom ns-3.25 helpers, legacy Crypto++ applications and attacker
prototypes are archived under the legacy-ns3-25 tag. This recovery ports behavior and shares
the original ledger classes. It does not validate those old executables or
claim equivalent mining, energy, hardware or timing results. The scenarios
test functional outcomes. Use independently calibrated inputs for research.
