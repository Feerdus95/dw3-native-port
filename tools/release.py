"""Publishes a release, start to end: python tools/release.py 1.9.2

    the CHANGELOG's Unreleased becomes v1.9.2, committed and tagged (the exes take their version from the last tag); main
    is pushed, so that CI runs while the game, the launcher and the Studio are built, 32 and 64-bit; the four zips are made
    and checked; and only with CI green is the tag pushed and the release published.

It stops at the first thing wrong. Run again with the same version, it goes on from there: the commit and the tag are kept
while they are the last commit's.

    --dry-run    builds, packs and checks alone: nothing is committed, tagged or pushed (the exes say the last tag)
    --selftest   checks this file's own parts"""
import io
import json
import re
import struct
import subprocess
import sys
import time
import zipfile
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
DIST = NATIVE / "dist"
REPO = "Feerdus95/dw3-native-port"
EXES = ("dw2003.exe", "dw3launcher.exe", "dw3uiedit.exe")
# zip: package.py's arguments, the exes in it, their PE machine
ZIPS = {
    "dw2003-native": ([], EXES[:2], 0x14C),
    "dw2003-native-x64": (["--x64"], EXES[:2], 0x8664),
    "dw2003-studio": (["--studio"], EXES[2:], 0x14C),
    "dw2003-studio-x64": (["--studio", "--x64"], EXES[2:], 0x8664),
}
# what a change not committed doesn't stop: tools/ and docs/, but for the tools a release goes through
RELEASE_TOOLS = {f"tools/{n}" for n in ("release.py", "package.py", "pe_release.py", "asset_scan.py", "build_launcher.py", "build_uiedit.py",
                                        "generate_launch_manifest.py", "stubs.baseline", "discord_release.py")}


def stop(why):
    sys.exit(f"\nSTOPPED: {why}")


def out(*cmd, ok=False):
    """A command's output; its failure stops the release (ok: gives None)"""
    r = subprocess.run([str(c) for c in cmd], cwd=NATIVE, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode != 0:
        return None if ok else stop(f"{' '.join(map(str, cmd))}\n{(r.stdout + r.stderr)[-3000:]}")
    return r.stdout.rstrip()  # git status's lines begin with a space


def step(what, *cmd):
    print(f"- {what}", flush=True)
    t = time.time()
    out(*cmd)
    print(f"  {time.time() - t:.0f} s", flush=True)


def number(version):
    return tuple(map(int, version.lstrip("v").split(".")))


def cut(changelog, version):
    """The changelog with Unreleased's entries under the version, or None without any"""
    m = re.search(r"^## Unreleased\n(.*?)(?=^## |\Z)", changelog, re.S | re.M)
    if not m or not m[1].strip():
        return None
    return f"{changelog[:m.start()]}## Unreleased\n\n## {version}\n\n{m[1].strip()}\n\n{changelog[m.end():]}"


def notes(changelog, version):
    m = re.search(rf"^## {re.escape(version)}\n(.*?)(?=^## |\Z)", changelog, re.S | re.M)
    return m[1].strip() + "\n" if m and m[1].strip() else None


def in_release(status):
    """git status --porcelain's paths that a release would carry"""
    paths = [line[3:].split(" -> ")[-1].strip('"') for line in status.splitlines()]
    return [p for p in paths if p in RELEASE_TOOLS or not p.startswith(("tools/", "docs/"))]


def zip_faults(data, exes, machine, version):
    faults = []
    z = zipfile.ZipFile(io.BytesIO(data))
    if z.testzip():
        faults.append(f"damaged: {z.testzip()}")
    found = sorted(n for n in z.namelist() if n.lower().endswith(".exe"))
    if found != sorted(exes):
        faults.append(f"exes: {found}")
    for name in found:
        exe = z.read(name)
        pe = struct.unpack_from("<I", exe, 0x3C)[0]
        if struct.unpack_from("<H", exe, pe + 4)[0] != machine:
            faults.append(f"{name}: not of these bits")
        # the Studio has no version of its own
        if name != "dw3uiedit.exe" and version.lstrip("v").encode("utf-16-le") + b"\0\0" not in exe:
            faults.append(f"{name}: its version is not {version}")
    return faults


def check_tree(version, dry):
    # tasklist is refused to a session without WMI (one over SSH); PowerShell's names have no .exe
    names = out("tasklist", "/fo", "csv", "/nh", ok=True) or out("powershell", "-NoProfile", "-Command", "(Get-Process).Name")
    running = [e for e in EXES if e[:-4] in names.lower()]
    if running:
        stop(f"{', '.join(running)} open: close it and run this again")
    dirty = in_release(out("git", "status", "--porcelain"))
    if dirty and dry:
        print(f"  not committed: {', '.join(dirty)}")
    if dry:
        return
    if dirty:
        stop(f"not committed: {', '.join(dirty)}")
    if out("git", "branch", "--show-current") != "main":
        stop("not on main")
    out("gh", "auth", "status")
    out("git", "fetch", "origin", "main")
    if out("git", "merge-base", "--is-ancestor", "origin/main", "HEAD", ok=True) is None:
        stop("origin/main has commits that main doesn't: bring them first")
    if out("gh", "release", "view", version, "-R", REPO, ok=True) is not None:
        stop(f"{version} is already published")


def commit(version):
    """The release's commit and its tag, or those of the run before"""
    path = NATIVE / "CHANGELOG.md"
    if out("git", "tag", "-l", version):
        if out("git", "rev-parse", f"{version}^{{commit}}") != out("git", "rev-parse", "HEAD"):
            stop(f"{version} is the tag of another commit")
        print(f"- {version}: already committed and tagged")
        return
    last = out("git", "describe", "--tags", "--abbrev=0")
    if number(version) <= number(last):
        stop(f"{version} is not after {last}")
    if out("git", "log", "-1", "--format=%s") != f"chore: release {version}":
        text = cut(path.read_text(encoding="utf-8"), version)
        if text is None:
            stop("nothing under Unreleased in CHANGELOG.md")
        tmp = path.with_suffix(".tmp")
        tmp.write_text(text, encoding="utf-8", newline="\n")
        tmp.replace(path)
        out("git", "commit", "-m", f"chore: release {version}", "--", "CHANGELOG.md")
    out("git", "tag", version)
    print(f"- {version}: committed and tagged")


def build():
    for script, what in ("build.py", "the game"), ("tools/build_launcher.py", "the launcher"), ("tools/build_uiedit.py", "the Studio"):
        for bits in [], ["--x64"]:
            step(f"{what}, {'64' if bits else '32'}-bit", sys.executable, NATIVE / script, *bits)
    for folder in "build", "build-x64":
        step(f"the launcher's texts ({folder})", NATIVE / folder / "dw3launcher.exe", "--check")


def pack(version, named):
    """The four zips, checked"""
    zips = []
    for name, (args, exes, machine) in ZIPS.items():
        step(name, sys.executable, NATIVE / "tools/package.py", *args, *(["--version", version] if named else []))
        path = DIST / (f"{name}-{version}.zip" if named else f"{name}.zip")
        faults = zip_faults(path.read_bytes(), exes, machine, version)
        if faults:
            stop(f"{path.name}: {'; '.join(faults)}")
        zips.append(path)
    return zips


def wait_run(workflow, *where, tries=20):
    """The id of the workflow's run, once GitHub has it"""
    for _ in range(tries):
        runs = json.loads(out("gh", "run", "list", "-R", REPO, "--workflow", workflow, *where, "--limit", "1", "--json", "databaseId"))
        if runs:
            return runs[0]["databaseId"]
        time.sleep(6)
    return None


def publish(version, zips):
    head = out("git", "rev-parse", "HEAD")
    run = wait_run("tests.yml", "--commit", head, "--branch", "main")
    if run is None:
        stop("no CI run of this commit on GitHub")
    step("CI", "gh", "run", "watch", run, "-R", REPO, "--exit-status", "--interval", "15")
    text = notes((NATIVE / "CHANGELOG.md").read_text(encoding="utf-8"), version) or stop(f"no {version} in CHANGELOG.md")
    path = DIST / f"notes-{version}.md"
    path.write_text(text, encoding="utf-8", newline="\n")
    step("the tag", "git", "push", "origin", version)
    step("the release", "gh", "release", "create", version, "-R", REPO, "--verify-tag", "--title", version, "--notes-file", path, *zips)
    got = json.loads(out("gh", "release", "view", version, "-R", REPO, "--json", "assets,isDraft,isPrerelease,url"))
    if {a["name"]: a["size"] for a in got["assets"]} != {z.name: z.stat().st_size for z in zips} or got["isDraft"] or got["isPrerelease"]:
        stop(f"published, but not as it should be: look at {got['url']}")
    discord = wait_run("discord.yml", "--branch", version)
    if discord is None or out("gh", "run", "watch", discord, "-R", REPO, "--exit-status", ok=True) is None:
        print("  WARNING: the Discord post failed or didn't start (gh run list --workflow discord.yml)")
    print(f"\nOK {version}: {got['url']}")


def selftest():
    log = "# Changelog\n\n## Unreleased\n\n- a\n- b\n\n## v1.0.0\n\n- old\n"
    new = cut(log, "v1.0.1")
    assert new == "# Changelog\n\n## Unreleased\n\n## v1.0.1\n\n- a\n- b\n\n## v1.0.0\n\n- old\n", new
    assert cut(new, "v1.0.2") is None  # nothing left to release
    assert notes(new, "v1.0.1") == "- a\n- b\n" and notes(new, "v1.0.0") == "- old\n" and notes(new, "v1.0") is None
    assert number("v1.10.0") > number("1.9.9")
    assert in_release(" M tools/art2sprite.py\n M tools/package.py\n?? docs/x.md\nR  a.c -> platform/b.c\n?? include/n.h") == ["tools/package.py", "platform/b.c", "include/n.h"]
    exe = bytearray(0x80) + "1.0.1\0".encode("utf-16-le")
    struct.pack_into("<I", exe, 0x3C, 0x40)
    struct.pack_into("<H", exe, 0x44, 0x8664)
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as z:
        z.writestr("dw2003.exe", bytes(exe))
    assert zip_faults(data.getvalue(), ["dw2003.exe"], 0x8664, "v1.0.1") == []
    assert len(zip_faults(data.getvalue(), EXES[:2], 0x14C, "v1.0.2")) == 3
    print("selftest OK")


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    flags = set(sys.argv[1:]) - set(args)
    if flags == {"--selftest"}:
        return selftest()
    dry = flags == {"--dry-run"}
    if flags - {"--dry-run"} or len(args) != (0 if dry else 1) or (args and not re.fullmatch(r"v?\d+\.\d+\.\d+", args[0])):
        sys.exit(__doc__)
    version = out("git", "describe", "--tags", "--abbrev=0") if dry else "v" + args[0].lstrip("v")
    check_tree(version, dry)
    if not dry:
        commit(version)
        step("main", "git", "push", "origin", "main")
    build()
    zips = pack(version, not dry)
    if dry:
        print(f"\nOK, nothing published: {', '.join(z.name for z in zips)} in {DIST}")
    else:
        publish(version, zips)


if __name__ == "__main__":
    main()
