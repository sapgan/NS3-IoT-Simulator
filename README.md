# ns-3 IoT Simulator

Run authenticated IoT experiments with ns-3.48 and C++23.

```sh
docker build -f simulator/Dockerfile -t iot-baseline .
docker run --rm --network none iot-baseline
```

See [the experiment guide](simulator/README.md) for scenarios, measurements and model limitations.
The annotated tag `legacy-ns3-25` preserves the entire previous tree at 931655c.
Browse it with `git show legacy-ns3-25:README` or create a separate checkout with
`git worktree add --detach ../iot-legacy legacy-ns3-25`.
The active project uses packaged ns-3 and OpenSSL. Original attribution and license remain in AUTHORS and LICENSE.
