from fastapi.testclient import TestClient
from iotlab import api

def test_run(tmp_path,monkeypatch):
    monkeypatch.setenv("IOT_DB",str(tmp_path/"test.sqlite"))
    async def sample(case,emit):
        if emit:
            await emit("edge 1 2")
        return dict(ok=True,case=case.model_dump(),events=[],metrics={})
    monkeypatch.setattr(api,"simulate",sample)
    with TestClient(api.app) as client:
        assert client.get("/api/runs/1").status_code==404
        assert client.post("/api/runs",json={"scenario":"unknown"}).status_code==422
        case={"scenario":"network-evolve"}
        assert client.post("/api/runs",json=case).json()["id"]==1
        with client.websocket_connect("/api/live") as ws:
            ws.send_json(case)
            assert ws.receive_json()=={"event":"edge 1 2"}
            assert ws.receive_json()["result"]["id"]==2
        assert len(client.get("/api/runs").json())==2
        assert client.get("/api/runs/2").json()["ok"]
