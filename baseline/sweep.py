"""Run a JSON array of experiments with a fresh ns-3 process per configuration."""
import csv
import json
import pathlib
import subprocess
import sys
from report import render

def run(case):
    if not isinstance(case,dict) or set(case) != {"scenario","args"}:
        raise ValueError("expected scenario and args")
    args=case["args"]
    if not isinstance(args,list) or not all(isinstance(a,str) for a in args):
        raise ValueError("args must be a list of strings")
    proc=subprocess.run(["iot",case["scenario"],*args],capture_output=True,text=True)
    row=dict(scenario=case["scenario"],args=" ".join(args),ok=False,error=proc.stderr.strip())
    for line in proc.stdout.splitlines():
        if line.startswith("METRICS "):
            row.update(json.loads(line[8:]))
    if proc.returncode:
        row["ok"]=False
        row["error"]=row["error"] or "scenario assertions failed"
    return row,proc.stdout

def main():
    config=pathlib.Path(sys.argv[1])
    out=pathlib.Path(sys.argv[2])
    cases=json.loads(config.read_text())
    if not isinstance(cases,list) or not cases:
        raise ValueError("expected a nonempty array")
    rows,traces=zip(*(run(case) for case in cases))
    out.mkdir(parents=True,exist_ok=True)
    (out/"report.html").write_text(render(rows,traces),encoding="utf-8")
    (out/"runs.json").write_text(json.dumps(rows,indent=2)+"\n")
    with (out/"runs.csv").open("w",newline="") as f:
        writer=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for row in rows for k in row)))
        writer.writeheader()
        writer.writerows(rows)
    print(sum(row["ok"] for row in rows),"of",len(rows),"passed")
    return int(not all(row["ok"] for row in rows))

if __name__=="__main__":
    sys.exit(main())
