# ns-3 IoT Simulator

Run authenticated IoT experiments with ns-3.48 and C++23.

## Network studio

From the repository root with Docker Compose v2.17 or newer:

```sh
docker compose up --build -d --wait dashboard
```

Open [the dashboard](http://127.0.0.1:8088). Select a topology, connect a
parent to a sensor, set link parameters and run the experiment. Use the
timeline and ledger to inspect the recorded frames. Saved runs persist in
SQLite. Use `docker compose down` to stop the stack.

## Python and REST

Install with `python -m pip install '.[test,research]'` on Python 3.11+.
The SDK runs an installed iot binary in a fresh process. For a native build,
install the dependencies listed in simulator/Dockerfile and run
`cmake --preset release && cmake --build --preset release && ctest --preset release`.
Add build/simulator to PATH. Print the schema with `python -m iotlab.config`.

```python
from iotlab.config import load
from iotlab.sdk import run
print(run(load("scenarios/industrial.json"))["metrics"])
```

Send the same JSON configuration to POST /api/runs or WebSocket /api/live.
GET /api/runs lists recent results and GET /api/runs/{id} retrieves one.
The service is intended for local use only. No login is required.

Read [protocol limits](docs/policies.md), [sensor models](docs/links.md),
[statistical studies](docs/studies.md) and [release instructions](docs/release.md).

## Headless regression suite

```sh
docker build -f simulator/Dockerfile -t iot-baseline .
docker run --rm --network none iot-baseline
```

See [the experiment guide](simulator/README.md) for scenarios, measurements and model limitations.
The annotated tag `legacy-ns3-25` preserves the entire previous tree at 931655c.
Browse it with `git show legacy-ns3-25:README` or create a separate checkout with
`git worktree add --detach ../iot-legacy legacy-ns3-25`.
The active project uses packaged ns-3 and OpenSSL. Original attribution and license remain in AUTHORS and LICENSE.
