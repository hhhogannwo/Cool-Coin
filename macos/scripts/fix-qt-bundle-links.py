#!/usr/bin/env python3
"""Resolve macdeployqt's Qt framework and plug-in links inside the shipped app.

Do not fall back to Homebrew at runtime. Use concrete loader-relative paths
so the Cocoa plug-in loads the same Qt libraries as the main executable.
"""
import os
import pathlib
import re
import subprocess
import sys

app = pathlib.Path(sys.argv[1]).resolve()
contents = app / "Contents"
frameworks = contents / "Frameworks"
paths = [contents / "MacOS" / "CoolWallet"]
for directory in (frameworks, contents / "PlugIns"):
    paths.extend(path for path in directory.rglob("*")
                 if path.is_file() and not path.is_symlink())

def command(*args):
    return subprocess.check_output(args, text=True)

for path in paths:
    if "Mach-O" not in command("file", "-b", str(path)):
        continue
    ids = command("otool", "-D", str(path)).splitlines()
    own_id = ids[1].strip() if len(ids) > 1 else None
    for line in command("otool", "-L", str(path)).splitlines()[1:]:
        if " (compatibility version " not in line:
            continue
        old = line.strip().split(" (compatibility version ", 1)[0]
        if old == own_id or old.startswith(("/usr/lib/", "/System/Library/")):
            continue
        match = re.search(r"(?:^|/)([^/]+\.framework/.+)$", old)
        if match:
            target = frameworks / match.group(1)
        elif old.endswith(".dylib"):
            target = frameworks / pathlib.Path(old).name
        else:
            raise RuntimeError(f"Unrecognized Qt dependency {old} in {path}")
        if not target.is_file():
            raise RuntimeError(f"Missing bundled Qt dependency {old} in {path}: {target}")
        target = target.resolve()
        if not target.is_relative_to(frameworks):
            raise RuntimeError(f"Dependency escapes app bundle: {target}")
        new = "@loader_path/" + os.path.relpath(target, path.parent)
        if new != old:
            print(f"{path.relative_to(contents)}: {old} -> {new}")
            subprocess.run(["install_name_tool", "-change", old, new, str(path)], check=True)
print("Bundled Qt load commands normalized; final app signing follows")
