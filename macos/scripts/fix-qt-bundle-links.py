#!/usr/bin/env python3
"""Resolve macdeployqt's Qt framework and plug-in links inside the shipped app.

Do not fall back to Homebrew at runtime. Use concrete loader-relative paths
so the Cocoa plug-in loads the same Qt libraries as the main executable.
"""
import os
import pathlib
import re
import shutil
import subprocess
import sys

app = pathlib.Path(sys.argv[1]).resolve()
contents = app / "Contents"
frameworks = contents / "Frameworks"
brew = pathlib.Path(subprocess.check_output(["brew", "--prefix"], text=True).strip()).resolve()
paths = [contents / "MacOS" / "CoolWallet"]
for directory in (frameworks, contents / "PlugIns"):
    paths.extend(path for path in directory.rglob("*")
                 if path.is_file() and not path.is_symlink())

def command(*args):
    return subprocess.check_output(args, text=True)

def copy_missing_dylib(old, loader, target):
    """Complete the dependency closure macdeployqt sometimes leaves at @rpath."""
    if not target.resolve().is_relative_to(frameworks):
        raise RuntimeError(f"Dependency escapes app bundle: {target}")

    candidates = []
    if old.startswith("/"):
        candidates.append(pathlib.Path(old))
    elif old.startswith("@rpath/"):
        # Prefer the actual LC_RPATH of the referring binary.
        for match in re.finditer(r"cmd LC_RPATH\s+cmdsize \d+\s+path (.+?) \(offset \d+\)",
                                 command("otool", "-l", str(loader))):
            base = match.group(1).replace("@loader_path", str(loader.parent))
            base = base.replace("@executable_path", str(contents / "MacOS"))
            candidates.append(pathlib.Path(base) / old[len("@rpath/"):])
    # Homebrew's versioned library links identify the exact installed ABI.
    # Resolve symlinks and fail rather than arbitrarily choosing between versions.
    def installed(paths):
        return {p.resolve() for p in paths if p.is_file()
                and p.resolve().is_relative_to(brew)}

    sources = installed(candidates)
    if not sources:
        sources = installed([brew / "lib" / target.name,
                             *brew.glob(f"opt/*/lib/{target.name}")])
    if len(sources) != 1:
        raise RuntimeError(f"Expected one installed Homebrew dependency for {old} in {loader}; found {sorted(map(str, sources))}")
    source = sources.pop()
    required_archs = set(command("lipo", "-archs", str(contents / "MacOS" / "CoolWallet")).split())
    available_archs = set(command("lipo", "-archs", str(source)).split())
    if not required_archs.issubset(available_archs):
        raise RuntimeError(f"Wrong architecture for {source}: {available_archs}, expected {required_archs}")
    shutil.copy2(source, target)
    target.chmod(target.stat().st_mode | 0o200)
    print(f"Bundling missing transitive dependency: {source} -> {target.name}")
    paths.append(target)  # Relocate the copied library's own dependencies too.


seen = set()
for path in paths:
    if path in seen:
        continue
    seen.add(path)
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
        if not target.is_file() and old.endswith(".dylib"):
            copy_missing_dylib(old, path, target)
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
