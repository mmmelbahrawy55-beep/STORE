"""End-to-end native app checks, using an isolated data directory and ephemeral local port.
Run after building the native binary: python tests/http_tests.py path/to/binary
"""
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
import urllib.parse

ROOT = Path(__file__).resolve().parents[1]
BINARY = Path(sys.argv[1]).resolve()
EVIDENCE = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None

def check(condition, label):
    if not condition:
        raise AssertionError(label)
    print("PASS", label)

def start(folder):
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        port = probe.getsockname()[1]
    process = subprocess.Popen([str(BINARY), "--data", str(folder), "--port", str(port)],
                               cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    for _ in range(75):
        if process.poll() is not None:
            raise RuntimeError(process.stdout.read().decode())
        try:
            if request(port, "/api/state?shop=real")[0] == 200:
                return process, port
        except OSError:
            time.sleep(.04)
    process.terminate()
    process.wait(timeout=3)
    raise RuntimeError("Startup did not complete")

def stop(process):
    process.terminate()
    process.wait(timeout=4)
    process.stdout.close()

def request(port, path, values=None, marker=True):
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
    headers = {}
    body = None
    if values is not None:
        body = urllib.parse.urlencode(values, doseq=True)
        headers["Content-Type"] = "application/x-www-form-urlencoded"
        if marker:
            headers["X-StockFlow"] = "1"
    try:
        conn.request("GET" if body is None else "POST", path, body, headers)
        response = conn.getresponse()
        data = response.read()
        return response.status, json.loads(data) if "application/json" in response.getheader("Content-Type","") else data
    finally:
        conn.close()

def state(port, shop="real"):
    return request(port, "/api/state?shop="+shop)[1]

def action(port, action_name, revision=None, **fields):
    rev = state(port)["revision"] if revision is None else revision
    return request(port, "/api/action", dict(shop="real", revision=rev, action=action_name, **fields))

with tempfile.TemporaryDirectory() as temp:
    folder = Path(temp) / "data"
    process, port = start(folder)
    try:
        demo = state(port, "demo")
        check(not state(port)["products"] and len(demo["products"]) == 7, "blank live store and stocked presentation inventory")
        check(demo["pending"] == [] and demo["history"] == [] and all(p["reserved"] == 0 for p in demo["products"]), "no prefilled customers, orders, receipts or reservations")
        if EVIDENCE:
            EVIDENCE.mkdir(parents=True, exist_ok=True)
            (EVIDENCE/"demo.json").write_text(json.dumps(demo,ensure_ascii=False),encoding="utf-8")
        names = ["/", "/js/transport.js", "/js/common.js", "/js/views.js", "/js/forms.js", "/js/app.js", "/css/style.css", "/assets/arabic.woff2", "/assets/products.webp",
                 "/assets/brand.png", "/assets/icons.png", "/assets/innovation-university.png"]
        check(all(request(port, path)[0] == 200 for path in names), "page and all local assets served")
        check(request(port, "/data/real.stock")[0] == 404, "data files unavailable as web assets")
        check(request(port, "/api/action", dict(shop="real"), marker=False)[0] == 403, "foreign form rejected")
        a = action(port, "add", id=101, name="شاحن", category="شواحن", price=35000, stock=5)
        b = action(port, "add", id=102, name="كابل", category="كابلات", price=15000, stock=2)
        check(a[0] == b[0] == 200, "add two Arabic products")
        check(action(port, "add", id=102, name="مكرر", category="بيع", price=5, stock=1)[0] == 422, "duplicate ID rejected")
        check(action(port, "place", customer="نور", channel="whatsapp", line=["101,2","102,3"])[0] == 422
              and state(port)["products"][0]["reserved"] == 0, "invalid last line leaves cart and stock unchanged")
        check(action(port, "place", customer="نور", channel="whatsapp", line=["101,2","102,1"])[1]["id"] == 1001, "confirm two-item order")
        check(action(port, "place", customer="عمر", channel="shop", line=["101,1"])[1]["id"] == 1002, "place second order")
        check(action(port, "fulfill", id=1002)[0] == 422, "later order cannot jump queue")
        check(action(port, "remove", id=101)[0] == 422, "reserved product cannot be deleted")
        old_revision = state(port)["revision"]
        check(action(port, "edit", id=101, name='شاحن "سريع"',category="شواحن",price=40000,stock=5)[0]==200, "edit with quotes")
        check(action(port, "restock", revision=old_revision, id=101,quantity=1)[0]==409,"stale write rejected")
        check(action(port, "cancel", id=1002)[0]==200, "cancel releases only this order")
        before = state(port)
        check(before["products"][0]["reserved"]==2 and before["products"][0]["available"]==3,"reservation after cancellation")
        check(before["pending"][0]["total"]==85000 and before["pending"][0]["lines"][0]["name"]=="شاحن", "snapshot price and name survive edit")
        duplicate = subprocess.run([str(BINARY),"--data",str(folder),"--console"],input=b"0\n",capture_output=True,cwd=ROOT)
        check(duplicate.returncode!=0,"second writer blocked")
    finally:
        stop(process)
    process,port=start(folder)
    try:
        check(state(port)==before,"restart restores store including pending reservations and history")
        check(action(port,"fulfill",id=1001)[0]==200,"fulfill oldest confirmed order")
        after=state(port)
        check([p["onHand"] for p in after["products"]]==[3,1] and [p["reserved"] for p in after["products"]]==[0,0], "physical inventory reduced once")
        check(after["history"][-1]["total"]==85000 and after["history"][-1]["status"]=="fulfilled","actual receipt EGP 850")
        check(action(port,"restock",id=102,quantity=3)[0]==200,"restock available inventory")
        check(request(port,"/api/products?shop=real&sort=price")[1]["products"][0]["id"]==102,"manual ascending price sort")
        check(request(port,"/api/products?shop=real&q=%23101")[1]["products"][0]["id"]==101,"search by product ID")
        check(len(request(port,"/api/products?shop=real&low=1")[1]["products"])==1,"low quantity filter")
        check(action(port,"remove",id=101)[0]==200 and state(port)["history"][-1]["lines"][0]["name"]=="شاحن","delete after fulfillment preserves receipt")
        check(state(port,"demo")==demo,"live operations isolated from demo")
    finally:
        stop(process)
    menu = subprocess.run([str(BINARY),"--console","--shop","demo","--data",str(folder)],
                          input=b"11\n0\n",capture_output=True,cwd=ROOT)
    check(menu.returncode==0 and b"BST nodes" in menu.stdout and b"FIFO front slot -1, rear slot -1" in menu.stdout, "console shows linked nodes, BST and genuinely empty queue")
    if EVIDENCE:
        (EVIDENCE/"console.txt").write_bytes(menu.stdout)

    sessions = Path(temp) / "sessions"
    def run_presentation(commands):
        result = subprocess.run([str(BINARY), "--console", "--presentation", "--data", str(sessions)],
                                input=commands, text=True, capture_output=True, check=True, cwd=ROOT)
        first_line = result.stdout.splitlines()[0]
        return Path(first_line.removeprefix("Presentation data: ")), result.stdout
    first, first_output = run_presentation("6\nAmina\nshop\n1\n104\n2\n11\n0\n")
    second, second_output = run_presentation("11\n0\n")
    check(first != second and first.is_dir() and second.is_dir(), "each presentation gets its own saved session")
    check("#1001" in first_output and "FIFO front slot -1, rear slot -1" in second_output,
          "a rehearsal order never appears in the next presentation")
    replay = subprocess.run([str(BINARY),"--console","--data",str(first)], input="7\n0\n",text=True,capture_output=True,check=True,cwd=ROOT)
    check("Amina" in replay.stdout and "EGP 700.00" in replay.stdout, "a previous presentation can be reopened by its folder")
