from pathlib import Path
import json
import subprocess
import sys
import time

server=Path(__file__).with_name("server.py")
root=server.parents[2]
snapshot=root/"Saved"/"MarketEmpireMCP"/"scene.json"
deadline=time.monotonic()+50
while time.monotonic()<deadline:
    if snapshot.is_file() and time.time()-snapshot.stat().st_mtime<8:
        break
    time.sleep(.5)

def req(i,m,p=None):
    d=dict(id=i,jsonrpc="2.0",method=m)
    if p is not None:d["params"]=p
    return d

r=[
    req(1,"initialize",{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"marketempire-smoke","version":"1"}}),
    {"jsonrpc":"2.0","method":"notifications/initialized"},
    req(2,"tools/list"),
    req(3,"tools/call",{"name":"scene_status","arguments":{}}),
    req(4,"tools/call",{"name":"list_level_actors","arguments":{"filter":"Chauss","limit":5}}),
    req(5,"tools/call",{"name":"execute_python","arguments":{}}),
    req(6,"tools/call",{"name":"list_level_actors","arguments":{"limit":0}}),
]
wire="\n".join(json.dumps(x) for x in r)+"\n"
p=subprocess.run([sys.executable,"-I","-B",str(server)],input=wire,text=True,capture_output=True,encoding="utf-8",check=True,timeout=10)
out={d["id"]:d for d in map(json.loads,p.stdout.splitlines())}
assert out[1]["result"]["protocolVersion"]=="2025-11-25",out
assert [x["name"] for x in out[2]["result"]["tools"]]==["scene_status","list_level_actors"],out
assert "error" in out[5] and "error" in out[6],out
status=json.loads(out[3]["result"]["content"][0]["text"])
actors=json.loads(out[4]["result"]["content"][0]["text"])
assert status.get("available"),status
assert status.get("actor_count",0)>0,status
print(json.dumps({"protocol_ok":True,"scene":status,"filtered":actors,"write_tool_rejected":True},ensure_ascii=True))
