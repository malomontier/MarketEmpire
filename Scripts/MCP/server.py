"""Local read-only MCP facade for a MarketEmpire editor snapshot (stdio, no listener)."""
import json
from pathlib import Path
import sys
import time

NAME = "marketempire-unreal"
PROJECT = Path(__file__).resolve().parents[2]
SNAPSHOT = PROJECT / "Saved" / "MarketEmpireMCP" / "scene.json"
VERSIONS = {"2024-11-05", "2025-03-26", "2025-06-18", "2025-11-25"}
VERSION = "2025-11-25"
MAX_REQUEST = 65536
MAX_AGE = 12.0
READY = False
TOOLS = [
    dict(name="scene_status", description="Read the active MarketEmpire editor level, engine version and actor count. No edits.",
         inputSchema={"type":"object","properties":{},"additionalProperties":False},
         annotations={"readOnlyHint":True,"openWorldHint":False}),
    dict(name="list_level_actors", description="Read actor names, classes, and XYZ (cm) in the active MarketEmpire editor level. No edits; optional literal filter.",
         inputSchema={"type":"object","properties":{"filter":{"type":"string","maxLength":120},"limit":{"type":"integer","minimum":1,"maximum":200}},"additionalProperties":False},
         annotations={"readOnlyHint":True,"openWorldHint":False}),
]

def reply(i, result=None, error=None):
    if i is None:
        return
    value = {"jsonrpc":"2.0", "id":i}
    value.update({"result":result} if error is None else {"error":{"code":error[0],"message":error[1]}})
    sys.stdout.write(json.dumps(value, ensure_ascii=True, separators=(",",":")) + "\n")
    sys.stdout.flush()

def read_snapshot():
    try:
        with SNAPSHOT.open("rb") as stream:
            raw = stream.read(1024 * 1024 + 1)
        if len(raw) > 1024 * 1024:
            raise ValueError()
        d = json.loads(raw)
        if not isinstance(d,dict) or d.get("schema") != 1 or d.get("project") != "MarketEmpire" or d.get("source") != "unreal_editor":
            raise ValueError()
        timestamp=d.get("sampled_at")
        if type(timestamp) not in (int,float) or not -1 <= time.time()-timestamp <= MAX_AGE:
            raise ValueError()
        if not isinstance(d.get("actors"), list) or not isinstance(d.get("level"),str) or not d["level"].startswith("/Game/"):
            raise ValueError()
        return d
    except (OSError,ValueError,TypeError):
        return None

def result(data, error=False):
    return {"content":[{"type":"text","text":json.dumps(data, ensure_ascii=False)}],"isError":error}

def dispatch(msg):
    global READY
    if not isinstance(msg,dict) or msg.get("jsonrpc") != "2.0" or not isinstance(msg.get("method"),str):
        return
    i,method,p = msg.get("id"),msg["method"],msg.get("params",{})
    if method == "notifications/initialized":
        return
    if method == "initialize":
        if not isinstance(p,dict): return reply(i,error=(-32602,"Invalid parameters"))
        offered = p.get("protocolVersion")
        if not isinstance(offered,str):
            return reply(i,error=(-32602,"Invalid protocol version"))
        READY = True
        return reply(i,{"protocolVersion":offered if offered in VERSIONS else VERSION,
                        "capabilities":{"tools":{}},"serverInfo":{"name":NAME,"version":"1.0.0"}})
    if method == "ping":
        return reply(i,{})
    if not READY:
        return reply(i,error=(-32002,"Initialize first"))
    if method == "tools/list":
        return reply(i,{"tools":TOOLS})
    if method != "tools/call":
        return reply(i,error=(-32601,"Method not found"))
    if not isinstance(p,dict) or p.get("name") not in {t["name"] for t in TOOLS}:
        return reply(i,error=(-32602,"Unknown tool"))
    name,args = p["name"],p.get("arguments",{})
    if not isinstance(args,dict) or set(args)-({"filter","limit"} if name=="list_level_actors" else set()):
        return reply(i,error=(-32602,"Invalid arguments"))
    needle,limit=args.get("filter",""),args.get("limit",40)
    if not isinstance(needle,str) or len(needle)>120 or type(limit) is not int or not 1<=limit<=200:
        return reply(i,error=(-32602,"Invalid filter or limit"))
    d=read_snapshot()
    if not d:
        return reply(i,result({"available":False,"message":"Open MarketEmpire in Unreal Editor on this computer; no fresh scene snapshot."},True))
    info={k:d[k] for k in ("project","engine","level","actor_count","sampled_at") if k in d}
    info["available"]=True
    if name=="list_level_actors":
        found=[a for a in d["actors"] if isinstance(a,dict) and any(needle.casefold() in str(a.get(k,"")).casefold() for k in ("label","object","class_name"))]
        info.update(actors=found[:limit], matches_in_snapshot=len(found), snapshot_truncated=len(d["actors"])<d.get("actor_count",0), result_truncated=len(found)>limit)
    return reply(i,result(info))

def main():
    wire=sys.stdin.buffer
    while True:
        line=wire.readline(MAX_REQUEST+1)
        if not line:
            return
        if len(line)>MAX_REQUEST:
            while line and not line.endswith(b"\n"):
                line=wire.readline(MAX_REQUEST+1)
            continue
        try:
            dispatch(json.loads(line))
        except (ValueError,TypeError,KeyError,RecursionError):
            continue

if __name__=="__main__":
    main()
