"""Local stand-in for remote_ui and the proposed sonos-upnp browse handler."""
import json
import os
from pathlib import Path
import socket
import subprocess
import unicodedata

DEMO = {"Favourites": ["Morning radio", "Jazz café", "Indie mix", "Quiet piano", "Soul classics"],
        "Playlists": ["Sunday jazz", "Kitchen disco", "Dinner party", "Late night", "Road trip"]}
def digits(name):
    chars = unicodedata.normalize("NFKD", name.casefold()).encode("ascii", "ignore").decode()
    table = str.maketrans("abcdefghijklmnopqrstuvwxyz", "22233344455566677778889999")
    return "".join(c for c in chars.translate(table) if c.isdigit())


def encode(obj):
    return json.dumps(obj, ensure_ascii=False, separators=(",", ":")).encode()


def answer(data, call):
    args = call["args"]
    assert call["call"] == "plugin.call" and args["plugin"] == "sonos-upnp" and args["action"] == "browse"
    params = args["params"]
    start = params["page"] * 4
    section = params["section"]
    if section == "Search":
        rows = [s for names in data.values() for s in names if params["digits"] in digits(s)]
    else:
        rows = data[section]
    reply = {"more": int(len(rows) > start+4)}
    for i, name in enumerate(rows[start:start+4]):
        label = " ".join(name.split())
        while len(encode(label)) > 80:
            label = label[:-1]
        reply[f"t{i}"] = label + ("…" if len(label) < len(" ".join(name.split())) else "")
    return {"id": call["id"], "ok": True, "result": reply}


class Remote:
    def __init__(self, data):
        self.data = data
        self.sock, child = socket.socketpair(type=socket.SOCK_SEQPACKET)
        self.sock.settimeout(7)
        with child:
            self.proc = subprocess.Popen([str(Path(__file__).parent.parent.joinpath("build/browser").resolve())],
                                         env=dict(os.environ, HNG_APP_FD=str(child.fileno())),
                                         pass_fds=(child.fileno(),))
        hello = self.sock.recv(2)
        assert hello == bytes([1, 1]), hello

    def view(self, key=None):
        if key:
            event = {"event": "select", "id": key}
            if key == "back":
                event = {"event": "back"}
            if key.startswith("/"):
                event = {"event": "pin", "id": "q", "value": key[1:]}
            self.sock.send(b"\x89"+encode(event))
        while True:
            msg = self.sock.recv(4096)
            if not msg or msg[0] == 5:
                return None
            if msg[0] == 3:
                req = json.loads(msg[1:])
                if callable(self.data):
                    result = self.data(req)
                else:
                    result = answer(self.data, req) if self.data is not None else {"id":req["id"],"ok":False}
                assert len(encode(result)) <= 450
                self.sock.send(b"\x84"+encode(result))
            elif msg[0] == 6:
                view = json.loads(msg[1:])
                if view["items"][0]["type"] != "progress" and view["items"][0].get("text") != "Starting playback...":
                    return view

    def close(self):
        self.sock.close()
        self.proc.wait(timeout=3)
