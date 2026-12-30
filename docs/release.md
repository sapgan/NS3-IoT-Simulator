# IoT Lab 2.0 release checklist

1. Merge M7–M16 in order after reviewing the individual diffs. Preserve branch
   ancestry or rebase the next PR before changing its base to master.
2. Run both GitHub workflows on the resulting commit. Use the manual Standalone
   lab workflow to build an offline dashboard/API image archive, source tree,
   SDK wheel and SHA-256 manifest. Verify with `sha256sum -c SHA256SUMS`.
3. Review scope in [policies](policies.md) and [radio models](links.md). Decide
   whether to publish a version tag. This repository does not publish packages
   or images to a registry automatically.
4. For an offline installation extract the source, load images with
   `docker load -i images.tar.gz` and run
   `docker compose up -d --no-build --wait dashboard`. Building the simulator
   separately still requires the dependencies in simulator/Dockerfile.

The HTTP service has no user authentication. Keep the loopback binding and
use one API process. SQLite history is stored in the results volume. Stop
services before backing up the volume. Stopping the stack preserves results.
The base image and package mirrors can change. Retain archives for exact reruns.
