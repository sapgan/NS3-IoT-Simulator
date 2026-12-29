"""Check Chapter 5 outcomes independently of the simulator's success flag."""
import re
import subprocess
import sys
from collections import Counter

# (node, owning validator). The PUF public-key trace resolves the conflicting
# signing-key issuer for 107. Check outcomes, not wall times or print ordering.
cases = {
    "private-test-1": (15, 24, 7, [2,2,2,3,6,6,5,5,4], [(10,7),(11,15)]),
    "network-evolve": (11, 10, 3, [1,1,1,1,1,1,2,2,2], [(4,6),(10,8)]),
    "puf-test-1": (12, 12, 100, [3,2,1,1,4,3,4,4], [(100,107),(102,101)]),
}
for name, (nodes, links, first, issuers, pairs) in cases.items():
    events = [f"enroll {i} {v}" for i,v in enumerate(issuers,first)]
    events += [f"secret {a} {b}" for a,b in pairs]
    if name == "private-test-1":
        events.append("miss 13 14")
    if name == "network-evolve":
        events.extend(f"gateway {i} {g}" for i,g in [(4,3),(5,3),(6,3),(8,7),(10,9),(11,9)])
    out = subprocess.check_output([sys.argv[1],name,"--tcp6"], text=True)
    observed = Counter(re.findall(r"^(?:enroll|gateway|secret|miss) \d+ \d+$",out,re.M))
    confirmations = Counter(re.findall(r"confirmed (\d+ -> \d+)",out))
    if (observed != Counter(events) or confirmations != Counter(f"{a} -> {b}" for a,b in pairs)
        or f"nodes={nodes} links={links} " not in out
        or (name=="private-test-1" and out.index("miss 13 14")>out.index("enroll 14 5"))):
        raise SystemExit(f"{name} differs from chapter 5\n{out}")
    print(name, len(events), "events and both confirmations verified")
