"""Run bounded, repeated studies and export the source rows with each figure."""
import argparse
import asyncio
import csv
import json
import random
from collections import defaultdict
from html import escape
from pathlib import Path
from statistics import fmean

from .config import load
from .sdk import simulate


def interval(values):
    if len(values)<2:
        return None,None
    rng=random.Random(73)
    means=sorted(fmean(rng.choices(values,k=len(values))) for _ in range(2000))
    return means[49],means[1949]


def summarize(rows):
    groups=defaultdict(list)
    for row in rows:
        groups[row["case"]].append(row)
    summary=[]
    for name,group in groups.items():
        success=[r for r in group if r["ok"]]
        for metric in ("auth_ms","registration_ms","frame_delivery","commits_per_s","signed_bytes"):
            values=[r[metric] for r in success if metric in r]
            lo,hi=interval(values)
            summary.append(dict(case=name,metric=metric,n=len(values),failed=len(group)-len(success),
                                mean=fmean(values) if values else None,low=lo,high=hi))
    return summary


def figure(summary):
    data=[r for r in summary if r["metric"]=="auth_ms"]
    peak=max([1]+[r["high"] or r["mean"] or 0 for r in data])
    width=900
    height=130+56*len(data)
    svg=[f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" font-family="sans-serif">',
         '<rect width="100%" height="100%" fill="white"/>',
         '<text x="22" y="32" font-weight="bold" font-size="19">Authentication latency (ms)</text>',
         '<text x="22" y="60" font-size="13">Mean and 95% bootstrap interval across successful runs</text>']
    for i,r in enumerate(data):
        y=96+i*56
        def x(value):
            return 280+420*value/peak
        name=escape(r["case"][:27])
        svg.append(f'<text x="22" y="{y+4}" font-size="14">{name}</text>')
        value="no data"
        if r["mean"] is not None:
            value=f'{r["mean"]:.3f}'
            if r["low"] is not None:
                svg.append(f'<path stroke="#148473" stroke-width="3" d="M{x(r["low"])} {y}H{x(r["high"])}"/>')
            svg.append(f'<circle cx="{x(r["mean"])}" cy="{y}" r="6" fill="#143550"/>')
        svg.append(f'<text x="722" y="{y+4}" font-size="13">{value} · n={r["n"]} · failed {r["failed"]}</text>')
    return "".join(svg)+"</svg>"


async def study(paths,repeats,jobs):
    limit=asyncio.Semaphore(jobs)
    async def one(path,case):
        async with limit:
            try:
                result=await simulate(case)
                error="" if result["ok"] else str(result["events"][-2:])
                return dict(result["metrics"],case=path.stem,configuration=case.model_dump_json(),
                            seed=case.seed,ok=result["ok"],error=error)
            except TimeoutError:
                return dict(case=path.stem,configuration=case.model_dump_json(),seed=case.seed,
                            ok=False,error="timeout")
    inputs=[]
    if len({p.stem for p in paths})!=len(paths):
        raise ValueError("case names must be unique")
    for path in paths:
        case=load(path)
        for offset in range(repeats):
            inputs.append((path,type(case)(**{**case.model_dump(),"seed":case.seed+offset})))
    return await asyncio.gather(*(one(*item) for item in inputs))


def export(rows,out):
    import pyarrow as pa
    import pyarrow.parquet as pq
    out.mkdir(parents=True,exist_ok=True)
    summary=summarize(rows)
    fields=sorted(set().union(*(row.keys() for row in rows)))
    table=pa.Table.from_pylist([{k:r.get(k) for k in fields} for r in rows])
    pq.write_table(table,out/"runs.parquet")
    (out/"summary.json").write_text(json.dumps(summary,indent=2))
    (out/"latency.svg").write_text(figure(summary),encoding="utf8")
    for name,data in (("runs",rows),("summary",summary)):
        with (out/(name+".csv")).open("w",encoding="utf8",newline="") as f:
            writer=csv.DictWriter(f,fieldnames=sorted(set().union(*(r.keys() for r in data))))
            writer.writeheader()
            writer.writerows(data)


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("files",nargs="+",type=Path)
    parser.add_argument("--out",type=Path,required=True)
    parser.add_argument("--repeats",type=int,default=5)
    parser.add_argument("--jobs",type=int,default=2)
    args=parser.parse_args()
    if not 1<=args.jobs<=8 or not 1<=args.repeats<=1000:
        parser.error("jobs must be 1–8 and repeats 1–1000")
    runs=asyncio.run(study(args.files,args.repeats,args.jobs))
    export(runs,args.out)
    print(sum(r["ok"] for r in runs),"of",len(runs),"runs passed")
    raise SystemExit(int(not all(r["ok"] for r in runs)))
