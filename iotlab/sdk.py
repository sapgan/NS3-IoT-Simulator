"""One bounded simulation process per run. No shell or caller-provided command."""
import asyncio
import json
from .config import Case


async def simulate(case: Case, emit=None):
    proc = await asyncio.create_subprocess_exec(*case.command(),stdout=asyncio.subprocess.PIPE,
                                                stderr=asyncio.subprocess.STDOUT)
    metrics, log = {}, []
    try:
        async with asyncio.timeout(120):
            async for raw in proc.stdout:
                line=raw.decode(errors="replace").strip()
                if line.startswith("METRICS "):
                    metrics=json.loads(line[8:])
                else:
                    log.append(line)
                    if emit:
                        await emit(line)
            status=await proc.wait()
    finally:
        if proc.returncode is None:
            proc.kill()
            await proc.wait()
    return {"case":case.model_dump(),"ok":status==0 and metrics.get("ok") is True,
            "metrics":metrics,"events":log}


def run(case: Case):
    return asyncio.run(simulate(case))
