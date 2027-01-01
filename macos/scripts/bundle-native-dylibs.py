#!/usr/bin/env python3
"""Copy non-system Mach-O dylibs alongside the native wallet tools."""
import os
import pathlib
import re
import shutil
import subprocess
import sys

bindir = pathlib.Path(sys.argv[1]).resolve()
libdir = bindir / "lib"
libdir.mkdir(exist_ok=True)
executables = [bindir / name for name in ("coolcoind", "coolcoin-cli", "minerd")]
origins = {}
pending = [(p, p, True) for p in executables]
done = set()

def output(*args):
    return subprocess.check_output(args, text=True)

def rpaths(p):
    lines = output("otool", "-l", str(p)).splitlines()
    result = []
    for i, line in enumerate(lines):
        if line.strip() == "cmd LC_RPATH":
            for item in lines[i+1:i+5]:
                m = re.match(r"\s*path (.+) \(offset \d+\)", item)
                if m:
                    result.append(m.group(1))
                    break
    return result

def expand(value, origin, exe):
    return value.replace("@loader_path", str(origin.parent)).replace("@executable_path", str(exe.parent))

def resolve(name, origin, exe):
    if name.startswith("@rpath/"):
        rel = name[len("@rpath/"):]
        for rp in rpaths(origin) + rpaths(exe):
            candidate = pathlib.Path(expand(rp, origin, exe)) / rel
            if candidate.is_file():
                return candidate.resolve()
        raise RuntimeError(f"Unresolved rpath: {name} from {origin}")
    p = pathlib.Path(expand(name, origin, exe))
    if not p.is_absolute() or not p.is_file():
        raise RuntimeError(f"Unresolved dependency: {name} from {origin}")
    return p.resolve()

while pending:
    dest, origin, main = pending.pop(0)
    if dest in done:
        continue
    done.add(dest)
    # For libraries the first install-name row is their own LC_ID_DYLIB.
    rows = output("otool", "-L", str(origin)).splitlines()[1:]
    identity = None
    if not main:
        ids = output("otool", "-D", str(origin)).splitlines()
        if len(ids) > 1:
            identity = ids[1].strip()
    for row in rows:
        name = row.strip().split(" (compatibility version", 1)[0]
        if not name or name == identity or name.startswith("/usr/lib/") or name.startswith("/System/Library/"):
            continue
        exe = dest if main else next((e for e in executables if rpaths(e)), executables[0])
        src = resolve(name, origin, exe)
        if str(src).startswith("/usr/lib/") or str(src).startswith("/System/Library/"):
            continue
        filename = pathlib.Path(name).name
        target = libdir / filename
        if target in origins and origins[target] != src:
            raise RuntimeError(f"Conflicting dylib basename: {filename}")
        if target not in origins:
            origins[target] = src
            shutil.copy2(src, target)
            target.chmod(target.stat().st_mode | 0o200)
            pending.append((target, src, False))
        new_name = ("@loader_path/lib/" if main else "@loader_path/") + filename
        subprocess.run(["install_name_tool", "-change", name, new_name, str(dest)], check=True)
    if not main:
        subprocess.run(["install_name_tool", "-id", "@loader_path/" + dest.name, str(dest)], check=True)

for p in sorted(done, key=lambda x: x.parent == bindir):
    subprocess.run(["codesign", "--force", "--sign", "-", str(p)], check=True)
    for row in output("otool", "-L", str(p)).splitlines()[1:]:
        name = row.strip().split(" (compatibility version", 1)[0]
        if name.startswith("/") and not name.startswith(("/usr/lib/", "/System/Library/")):
            raise RuntimeError(f"Nonportable absolute dylib path: {name} in {p}")
        if name.startswith("@rpath/"):
            raise RuntimeError(f"Unresolved rpath after relocation: {name} in {p}")
print("Native tool dylibs relocated and ad-hoc signed")
