"""Single-machine API. Bind only to loopback unless protected by an authenticated proxy."""
import asyncio
import json
import os
import sqlite3
from contextlib import closing
from urllib.parse import urlparse

from fastapi import FastAPI, HTTPException, WebSocket, WebSocketDisconnect
from pydantic import ValidationError
from .config import Case
from .sdk import simulate

app=FastAPI(title="IoT Lab",version="2.0")
capacity=asyncio.Semaphore(2)


def db():
    con=sqlite3.connect(os.getenv("IOT_DB","runs.sqlite"))
    con.execute("CREATE TABLE IF NOT EXISTS runs(id INTEGER PRIMARY KEY, result TEXT NOT NULL)")
    return con


@app.get("/api/health")
def health():
    return {"status":"ready"}


@app.get("/api/runs")
def history():
    with closing(db()) as con:
        return [{"id":i,"scenario":s,"ok":bool(ok)} for i,s,ok in con.execute(
            "SELECT id,json_extract(result,'$.case.scenario'),json_extract(result,'$.ok') FROM runs ORDER BY id DESC LIMIT 100")]


@app.get("/api/runs/{run_id}")
def fetch(run_id:int):
    with closing(db()) as con:
        row=con.execute("SELECT result FROM runs WHERE id=?",(run_id,)).fetchone()
    if not row:
        raise HTTPException(404,"Unknown run")
    return {"id":run_id,**json.loads(row[0])}


async def execute(case,emit=None):
    if capacity.locked():
        raise HTTPException(429,"Both simulation slots are busy")
    async with capacity:
        try:
            result=await simulate(case,emit)
        except TimeoutError:
            raise HTTPException(504,"Simulation exceeded 120 seconds")
        with closing(db()) as con:
            uid=con.execute("INSERT INTO runs(result) VALUES (?)",(json.dumps(result),)).lastrowid
            con.commit()
        return {"id":uid,**result}


@app.post("/api/runs")
async def submit(case:Case):
    return await execute(case)


@app.websocket("/api/live")
async def live(ws:WebSocket):
    if ws.headers.get("origin") and urlparse(ws.headers["origin"]).netloc!=ws.headers.get("host"):
        return await ws.close(code=1008)
    await ws.accept()
    try:
        case=Case.model_validate(await asyncio.wait_for(ws.receive_json(),15))
        async def event(line):
            await ws.send_json({"event":line})
        result=await execute(case,event)
        await ws.send_json({"result":result})
    except (ValidationError,ValueError,HTTPException,TimeoutError) as exc:
        await ws.send_json({"error":str(exc)[:500]})
    except WebSocketDisconnect:
        return
    await ws.close()
