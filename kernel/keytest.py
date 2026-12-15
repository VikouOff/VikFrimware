# Holds each of the 46 keys in an N0120 QEMU simulator (set N0120=path/to/its tools/n0120; state /tmp/s-key)
# and checks that the kernel key state (Ion::Keyboard::sState, see build/kernel.map) shows exactly that key.
import subprocess, time, re, sys
T = ["python3", __import__("os").environ.get("N0120", "tools/n0120")]; S = ["-s", "/tmp/s-key"]
EXPECTED = [("left",0),("up",1),("down",2),("right",3),("back",5),("home",6),("shift",12),("alpha",13),
  ("xnt",14),("var",15),("toolbox",16),("backspace",17),("exp",18),("ln",19),("log",20),("imag",21),
  ("comma",22),("power",23),("sin",24),("cos",25),("tan",26),("pi",27),("sqrt",28),("square",29),
  ("7",30),("8",31),("9",32),("(",33),(")",34),("4",36),("5",37),("6",38),("*",39),("/",40),
  ("1",42),("2",43),("3",44),("+",45),("-",46),("0",48),(".",49),("ee",50),("ans",51),("exe",52),
  ("ok",4),("onoff",8)]
def state():
    out = subprocess.run(T + ["hmp"] + S + ["xp /2wx 0x20000610"], capture_output=True, text=True).stdout
    lo, hi = [int(x, 16) for x in re.findall(r"0x([0-9a-f]{8})", out)[-2:]]
    return lo | hi << 32
bad = 0
def until(cond, limit=15):
    t = time.time()
    while time.time() - t < limit:
        v = state()
        if cond(v): return v
        time.sleep(0.1)
    return None
for name, index in EXPECTED:
    until(lambda v: v == 0)
    p = subprocess.Popen(T + ["key"] + S + [name, "1500"])
    s = until(lambda v: v != 0) or 0
    p.wait()
    bits = [i for i in range(64) if s >> i & 1]
    ok = bits == [index]
    verdict = "OK" if ok else "WRONG"
    bad += not ok
    print(f"{name:10} expected {index:2}  got {bits}  {verdict}", flush=True)
print("keys checked:", len(EXPECTED), "wrong:", bad)
