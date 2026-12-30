# Protocol comparisons

Set `consensus` and `signature` on a Case or use the matching CLI options.
Each issuer has a separate append-only chain. A validator verifies the issuer,
parent and Merkle root before finalizing. Duplicate votes count once.

| Policy | Normal operation |
|---|---|
| majority | Collect a strict majority of signed votes. |
| poa | Accept the verified designated issuer for the device. |
| raft | Fixed leader per issuer chain. Replicas acknowledge to that leader, which broadcasts a commit on majority. |
| pbft | Fixed primary per issuer chain. Signed prepare and commit rounds each require more than two thirds. At least four validators. |

These last two are **normal-operation models**. They exclude leader elections,
term and view changes, log rollback and Byzantine recovery. Use majority for
the outage and membership fixtures. Each run uses one signature policy across
all stations. `rsa` uses RSA PKCS#1 v1.5 with SHA-256 and `pss` uses RSA-PSS
with SHA-256 and a digest-length salt. Neither changes the RSA-OAEP session
exchange. Provisioning is simulated. There is no hardware attestation.
