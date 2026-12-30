# Repeated runs

Install the package with the research extra in a Python 3.11+ environment where
the CMake-installed iot executable is on PATH.

```sh
python -m pip install '.[research]'
python -m iotlab.study scenarios/smart-home.yaml scenarios/industrial.json --repeats 10 --jobs 2 --out recovery-results
```

6LoWPAN sample starts are staggered by 250 ms per sender for neighbor discovery on the shared channel. The experiment window includes this spacing.

Each input file defines one group and its first seed. Each repetition increments
the seed. Raw CSV and Parquet rows include parameters and failure status. Failed
runs produce a nonzero exit and are excluded from the reported means. Inspect
failure counts before comparing scenarios. Intervals use 2,000 deterministic
percentile bootstrap resamples of run-level means, with no interval for a
single run. Small sample counts and deterministic cases can give misleadingly
narrow intervals. They measure variation under these configurations only.
Use matching workload and link settings when comparing policies.
