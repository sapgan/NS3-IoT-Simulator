# Chapter 5 packet-level reconstruction

Run from the repository root with Docker Desktop in Linux container mode.
The build downloads Debian dependencies. Simulation uses only the ns-3 network.

```powershell
docker build -f baseline/Dockerfile -t iot-baseline .
docker run --rm --network none iot-baseline
```

The default command runs each experiment twice and stops on failure. To run one
experiment, use its name from the table. Rebuild after editing the source.

```powershell
docker run --rm --network none iot-baseline iot private-test-1
docker run --rm --network none iot-baseline iot network-evolve --tamper
```

| Scenario | Nodes / links | Confirmed pairs | Additional checks |
|---|---|---|---|
| private-test-1 | 15 / 24 | 10 → 7, 11 → 15 | Validator 1 certifies 2–6. Node 13 gets a miss for 14 before its delayed enrollment. |
| network-evolve | 11 / 10 | 4 → 6, 10 → 8 | Gateways 3, 7 and 9 verify and forward six child enrollments. |
| puf-test-1 | 12 / 12 | 100 → 107, 102 → 101 | Four validators replicate eight logical identities. |

Each endpoint requests a peer key from its validator. The recipient resolves
the sender's key, verifies the signature, unwraps a fresh RSA-OAEP session secret
and returns a signed confirmation derived from that secret. A confirmation line
is printed only on successful receipt and verification at the initiator.
The negative run changes both session packet signatures and requires two
rejections, zero deliveries and zero confirmations. Both runs check every
validator's key records and per-issuer chain heads after two simulated seconds.

## Scope and assumptions

The historical experiments in commit e656a84 printed exchanges before the
simulator ran. This implementation uses those traces and thesis sections
5.1–5.3 as expected behavior. It builds independently with Debian's ns-3.37
and OpenSSL 3. It does not compile or validate the original ns-3.25 fork.

* IPv4/UDP on 10 Mbps, 2 ms point-to-point links replaces the legacy IPv6/TCP
  path. Gateways relay enrollment at application level and route sessions at IP
  level. Host cryptography consumes no simulated time. Timings are illustrative.
* Enrollment keys are provisioned out of band. Validators publish signed,
  hash-linked records in separate issuer chains. This models key distribution
  without mining, distributed consensus, fork resolution or revocation.
* The PUF model assumes a provisioned signing identity. Physical protection
  and ID exhaustion are outside this test. Thesis page 58 lists Validator 7
  for Node 107 despite having four validators. The subsequent public-key trace assigns it to Validator 4, used here.
* Device assignments absent from the trace are fixed for repeatability.
  RSA keys and secrets are regenerated on every run. No sensor workload or
  attack suite is implied by these checks.
