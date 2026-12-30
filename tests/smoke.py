"""End-to-end Compose check against a running local dashboard."""
import json
import urllib.request
from websockets.sync.client import connect

url="http://127.0.0.1:8088"
def get(path):
    with urllib.request.urlopen(url+path,timeout=10) as response:
        return json.load(response)

assert get("/api/health")["status"]=="ready"
with connect("ws://127.0.0.1:8088/api/live",origin=url,open_timeout=10) as socket:
    socket.send(json.dumps({"scenario":"network-evolve","attachments":{"5":7},"samples":3}))
    events=[]
    while True:
        msg=json.loads(socket.recv(timeout=60))
        if "result" in msg:
            result=msg["result"]
            break
        events.append(msg["event"])
assert result["ok"] and events==result["events"]
assert "edge 5 7" in events
assert any(e.startswith("frame ") for e in events)
assert sum(e.startswith("commit ") for e in events)==9
assert get("/api/runs/"+str(result["id"]))==result
print("WebSocket, live events, 9 commits and persisted history verified")
