"""Builds the native port: the C of dw3_decomp (EU), with native/patches
applied, plus the platform layer (native/platform) and SDL3, into
native/build/dw2003.exe. Whatever the game calls that nothing implements yet
gets a stub that logs once and returns 0; native/build/report.md lists them.

    python native/build.py          incremental
    python native/build.py --clean  from scratch
    python native/build.py --exe dev.exe   link under another name (while
                                           dw2003.exe is open and playing)
    python native/build.py --sanitize      bounds/null checks (UBSan) into
                                           native/build-san, logging and going on
    python native/build.py --O0            the game's code not optimised, into native/build-o0
                                           (build-x64-o0...: to tell an optimiser's bug
                                           from the port's)
    python native/build.py --editor        the menu editor (a dev exe), into native/build-editor
    python native/build.py --x64           a 64-bit exe, into native/build-x64 (an experiment)
    python native/build.py --msvc          the 32-bit exe on the MSVC ABI (VC
                                           includes/libs, link.exe, Rich header),
                                           into native/build-msvc; needs Visual
                                           Studio's C++ x86 tools and the SDL3 VC
                                           zip in native/third_party/sdl3-vc
"""
import collections
import concurrent.futures as cf
import filecmp
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

NATIVE = Path(__file__).resolve().parent
ROOT = NATIVE.parent
DECOMP = ROOT / "dw3_decomp"
# --sanitize: array indices out of bounds and null accesses the PSX let pass,
# logged and survived. UBSan only: ASan's instrumentation pushes the game's
# memory past 16 MB, and signed overflow is left out, as the PSX wraps and
# the game counts on it
SANITIZE = "--sanitize" in sys.argv
SAN_FLAGS = ["-fsanitize=bounds,null", "-fsanitize-recover=bounds,null",
             "-DNATIVE_HEAP_SIZE=(4*1024*1024)"] if SANITIZE else []
# the checks bloat -O0 code past the 16 MB too, and -O1's exe has grown past it as well (17 MB): that build is -Os, with the
# PSX GCC's leniency on type punning and overflow kept
GAME_OPT = ["-Os", "-fno-strict-aliasing", "-fwrapv"] if SANITIZE else ["-O0"]
# -O2 unless --O0: the PSX GCC's leniency kept (type punning, overflow, reads through
# NULL), and the IR emitted unoptimised so the rewrites below see the game's
# own operations before -O2 works on them
O2 = "--O0" not in sys.argv and not SANITIZE
# (the frame pointers are for crash.c's call chain)
LENIENT = ["-fno-strict-aliasing", "-fwrapv", "-fno-delete-null-pointer-checks", "-fno-omit-frame-pointer"]
EMIT_OPT = ["-O0", "-Xclang", "-disable-O0-optnone", *LENIENT] if O2 else GAME_OPT
GAME_OPT = ["-O2", *LENIENT] if O2 else GAME_OPT
# --x64: the same game as a 64-bit exe, into native/build-x64 (an experiment: what a 64-bit port needs)
X64 = "--x64" in sys.argv  # with both renderers, platform/gl/ and platform/d3d12/ (gfx.c picks one at start)
ARCH = "x86_64" if X64 else "i686"
# --editor: the menu editor's exe (platform/menuedit*.c, menus' layout by mouse), into native/build-editor. A dev tool: not packaged
EDITOR = "--editor" in sys.argv
# --msvc: the same clang and the same IR rewrites, but the MSVC ABI and its link.exe:
# a PE shaped like what MSVC ships (Rich header, UCRT), for the ML antivirus false
# positives that keep reading the MinGW-shaped x86 exe as anomalous (#28)
MSVC = "--msvc" in sys.argv
if MSVC and (X64 or SANITIZE or EDITOR):
    sys.exit("--msvc is for the plain 32-bit build only (no --x64, no --sanitize, no --editor)")
# --testfight: a dev build that can open a test battle (tools/testfight.py), x64 only, into native/build-test. Not packaged
TESTFIGHT = "--testfight" in sys.argv
if TESTFIGHT and (not X64 or EDITOR or SANITIZE or not O2):
    sys.exit("--testfight is for the plain --x64 build only")
TEST_FLAGS = ["-DDW3_TESTFIGHT"] if TESTFIGHT else []
OUT = NATIVE / "build-test" if TESTFIGHT else NATIVE / (("build-editor" if EDITOR else "build-msvc" if MSVC else "build-x64" if X64 else "build-san" if SANITIZE else "build") + ("" if O2 or SANITIZE else "-o0"))
PATCHED = OUT / "patched"


def toolchain():
    """llvm-mingw's bin/ (github.com/mstorsjo/llvm-mingw): LLVM_MINGW=<its
    folder>, or its bin/ on the PATH, or a copy installed by a retcomm toolchain"""
    if os.environ.get("LLVM_MINGW"):
        return Path(os.environ["LLVM_MINGW"]) / "bin"
    if shutil.which("i686-w64-mingw32-clang"):
        return Path(shutil.which("i686-w64-mingw32-clang")).parent
    local = Path(os.environ.get("LOCALAPPDATA", "")) / "retcomm/toolchains/cmake-clang-v1/1.0.14/bin"
    if local.exists():
        return local
    sys.exit("no llvm-mingw: set LLVM_MINGW to its folder, or put its bin/ on the PATH (README, Building)")


TC = toolchain()
CC = [TC / f"{ARCH}-w64-mingw32-clang.exe"]
NM = TC / "llvm-nm.exe"
OBJCOPY = TC / "llvm-objcopy.exe"


def msvc_tools():
    """The MSVC ABI's x86 pieces (link.exe, rc.exe, VC and SDK include/lib dirs),
    found through vswhere, as clang's own MSVC detection does"""
    pf86 = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))
    vswhere = pf86 / "Microsoft Visual Studio/Installer/vswhere.exe"
    if not vswhere.exists():
        sys.exit("--msvc: no Visual Studio (vswhere missing); the free Build Tools with the C++ x86 workload do")
    found = subprocess.run([str(vswhere), "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                            "-property", "installationPath"], capture_output=True, text=True).stdout
    vc = next((v for root in filter(None, found.splitlines())
               for v in sorted((Path(root) / "VC/Tools/MSVC").glob("*"), reverse=True)
               if (v / "lib/x86/msvcrt.lib").exists()), None)
    if not vc:
        sys.exit("--msvc: no MSVC x86 toolset found (VC/Tools/MSVC/*/lib/x86/msvcrt.lib)")
    sdk = next((v for v in sorted((pf86 / "Windows Kits/10/Lib").glob("*"), reverse=True)
                if (v / "ucrt/x86/libucrt.lib").exists()), None)
    if not sdk:
        sys.exit("--msvc: no Windows SDK with ucrt x86 libraries found")
    inc, bin_ = sdk.parent.parent / "include" / sdk.name, sdk.parent.parent / "bin" / sdk.name
    link = next((p for p in (vc / "bin/Hostx64/x86/link.exe", vc / "bin/Hostx86/x86/link.exe") if p.exists()), None)
    rc = next((p for p in (bin_ / "x64/rc.exe", bin_ / "x86/rc.exe") if p.exists()), None)
    if not link or not rc:
        sys.exit("--msvc: link.exe or rc.exe not found next to the toolsets vswhere listed")
    return {"sysinc": [x for d in (vc / "include", inc / "ucrt", inc / "um", inc / "shared") for x in ("-isystem", str(d))],
            "libs": [vc / "lib/x86", sdk / "ucrt/x86", sdk / "um/x86"], "link": link, "rc": rc}


MSVC_SYSINC, MSVC_LIBS, LINK, RC = [], [], None, None
if MSVC:
    _T = msvc_tools()
    CC = [TC / "clang.exe", "--target=i386-pc-windows-msvc"]  # this clang's MSVC detection misses the VC includes
    MSVC_SYSINC, MSVC_LIBS, LINK, RC = _T["sysinc"], _T["libs"], _T["link"], _T["rc"]
SDL = NATIVE / ("third_party/sdl3-vc/SDL3-3.4.16" if MSVC else f"third_party/SDL3-3.4.16/{ARCH}-w64-mingw32")
SDL_LIB = SDL / ("lib/x86" if MSVC else "lib")
SDL_DLL = SDL_LIB / "SDL3.dll" if MSVC else SDL / "bin/SDL3.dll"
STAGE = re.compile(r"(wstag\d+)(_head)?\.c$")

GAME_CFLAGS = [
    "-std=gnu89", *EMIT_OPT, "-g", "-fcommon", "-Wno-everything", "-fsigned-char", "-fno-builtin", "-nostdinc",
    # the MSVC target defaults to -fms-extensions, which reads sound.c's flexible-array
    # initializers as excess; GNU parsing is the mingw build's, and the one the decomp expects
    *(["-fno-ms-extensions"] if MSVC else []),
    "-ferror-limit=0", "-DNATIVE", "-Werror=excess-initializers", "-Dmain=psx_main", "-include", "native.h",
    # K&R-style calls through `()` pointers and loose casts the PSX GCC took
    "-Wno-error=incompatible-function-pointer-types", "-Wno-error=incompatible-pointer-types",
    f"-I{NATIVE / 'include'}", f"-I{PATCHED / 'include'}",
    f"-I{DECOMP / 'external/psyq_headers/psyq_lib47/include'}", f"-I{PATCHED / 'src/field/stages'}", f"-I{DECOMP / 'src/field/stages'}", f"-I{PATCHED / 'src'}", f"-I{DECOMP / 'src'}",
    "-DVERSION_EU", "-D_LANGUAGE_C", "-DLANGUAGE_C", "-DSKIP_ASM", '-DASM_DIR="asm/eu"', *SAN_FLAGS, *(["-DMENU_EDITOR"] if "--editor" in sys.argv else []), *TEST_FLAGS,
]
# the UCRT marks the C's fopen/strcpy/... deprecated; the platform is written against the C library.
# stb_image skips its SIMD by itself under mingw but not under _MSC_VER, where its SSE2 path calls
# MSVC's <emmintrin.h> functions as externs; STBI_NO_SIMD keeps postcards.c (screenshots) off it
PLATFORM_CFLAGS = ["-std=c11", "-c", "-O2", "-g", "-Wall", "-Wno-unused-parameter", f"-I{SDL / 'include'}", f"-I{OUT}", *SAN_FLAGS,
                   *MSVC_SYSINC, *(["-D_NO_CRT_STDIO_INLINE", "-D_CRT_SECURE_NO_WARNINGS", "-DSTBI_NO_SIMD"] if MSVC else []),
                   *(["-DMENU_EDITOR"] if EDITOR else []), *TEST_FLAGS]
# fixed image base (no ASLR): the GPU tags keep 24-bit addresses, so the
# game's memory has to stay below 16 MB (main.c checks it at startup)
# -mwindows: a window's program, not a console's (started from the launcher or Explorer, no console window opens)
LDFLAGS = ["-g", "-mwindows", "-Wl,--no-dynamicbase",
           f"-L{SDL_LIB}", "-lSDL3", "-lbcrypt", *SAN_FLAGS]
if X64:
    LDFLAGS += ["-ldxguid"]  # the interfaces' ids; Direct3D 12's DLLs are loaded at run time (platform/d3d12/device.c)
    # a low image base, and an address space cut to 2 GB (no large-address-aware): the stack and the heap stay below
    # 2 GB too, so a pointer the game passes through an int still reaches what it pointed at
    LDFLAGS += ["-Wl,--image-base=0x400000", "-Wl,--disable-high-entropy-va"]


def run(cmd, **kw):
    return subprocess.run([str(c) for c in cmd], capture_output=True, text=True, **kw)


def apply_patches():
    """native/patches/<path in dw3_decomp>.patch -> build/patched/<path>. The
    whole include/ is mirrored there, since a quoted #include looks in the
    including header's own directory first and would miss a patched copy.
    A patch deleted leaves no trace: its source's copy goes (with its object,
    which the older original would not make stale), its header's is the
    original again (copied fresh, so what includes it is rebuilt)."""
    for h in (DECOMP / "include").rglob("*"):
        out = PATCHED / "include" / h.relative_to(DECOMP / "include")
        if h.is_file() and not (NATIVE / "patches" / f"{out.relative_to(PATCHED).as_posix()}.patch").exists():
            if not out.exists() or not filecmp.cmp(h, out, shallow=False):
                out.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(h, out)
    for out in (PATCHED / "src").rglob("*"):
        if out.is_file() and not (NATIVE / "patches" / f"{out.relative_to(PATCHED).as_posix()}.patch").exists():
            out.unlink()
            (OUT / "obj" / out.relative_to(PATCHED / "src")).with_suffix(".o").unlink(missing_ok=True)
    for patch in (NATIVE / "patches").rglob("*.patch"):
        rel = patch.relative_to(NATIVE / "patches").with_suffix("")
        out = PATCHED / rel
        if out.exists() and out.stat().st_mtime >= max(patch.stat().st_mtime, (DECOMP / rel).stat().st_mtime):
            continue
        out.parent.mkdir(parents=True, exist_ok=True)
        r = run(["patch", "-s", "-o", out, DECOMP / rel, patch])
        if r.returncode != 0:
            out.unlink(missing_ok=True) # a partial copy would look up to date next time
            sys.exit(f"patch {patch} failed:\n{r.stdout}{r.stderr}")


def game_sources():
    """mk/version/eu.mk's C_SRC: every .c under src/ but the shared *.inc.c"""
    return sorted(p for p in (DECOMP / "src").rglob("*.c") if not p.name.endswith(".inc.c"))


RET_DEFINE = re.compile(r"^(define [^@]*?)\b(zeroext|signext) (i8|i16) @")
RET = re.compile(r"^(\s*)ret (i8|i16) (.+?)(, !dbg !\d+)?$")


def widen_returns(ll):
    """MIPS callees extend a u8/s16/... result to 32 bits, and the game relies
    on it: it calls `u8 f()` through `s32 (*)()` pointers and prototypes.
    x86 leaves the upper bits as garbage, so every game function returning
    i8/i16 is made to return the extended i32; callers reading 8 or 16 bits
    of it still get the same value."""
    out, ext, n = [], None, 0
    for line in ll.splitlines():
        m = RET_DEFINE.match(line)
        if m:
            ext = "zext" if m.group(2) == "zeroext" else "sext"
            line = RET_DEFINE.sub(r"\1i32 @", line, count=1)
        if line.startswith("define "):
            # the same for parameters: a MIPS callee masks a u8/s16 argument
            # itself, and the game passes full ints through `()` pointers;
            # without zeroext/signext LLVM doesn't trust the upper bits either
            name, at, params = line.partition("@")
            line = name + at + re.sub(r"\b(?:zeroext|signext) ", "", params)
        elif line == "}":
            ext = None
        elif ext and (m := RET.match(line)):
            n += 1
            out.append(f"{m.group(1)}%__ret{n} = {ext} {m.group(2)} {m.group(3)} to i32")
            line = f"{m.group(1)}ret i32 %__ret{n}{m.group(4) or ''}"
        out.append(line)
    return "\n".join(out) + "\n"


GLOBAL = re.compile(r"^(@\S+ = (?:[a-z_]+ )*global .*?)(, align \d+.*)$")
SUB_OVERLAYS = ("field/stages", "battle/normal_battle", "debug/battle_test")  # the stages, WFIGHTMN, WFIGHTTS


def overlay_sections(ll, group):
    """An overlay's variables go to .data$dw3<group>1, between the markers of
    platform/memory.c, so a load can put them back to their initial values
    as the PSX did by copying the file again. .bss too: zeros in the file.
    Group g is main's, m the mode overlays', s the stages'. A common symbol
    (main's game_bss.c, sound.c: each defined once) would ignore the section,
    so it becomes a plain definition."""
    sect = f', section ".data$dw3{group}1"'
    return "".join(m.group(1).replace(" = common ", " = ", 1) + sect + m.group(2) + "\n" if (m := GLOBAL.match(line)) and " external " not in line
                   and " section " not in line else line + "\n" for line in ll.splitlines())


DIV = re.compile(r"^(\s*%\S+ = )(sdiv|srem|udiv|urem)(?: exact)? i32 (\S+), (\S+?)(, !dbg !\d+)?$")


def mips_divisions(ll):
    """x86 traps on a division by zero (or INT_MIN / -1); the game, built for
    the PSX, can get there (a zeroed .bss where the PSX left old bytes), so a
    division by a variable calls platform/etc.c's native_<op>, which gives the
    R3000's result instead and logs it. A nonzero constant divisor stays."""
    out, used = [], set()
    for line in ll.splitlines():
        m = DIV.match(line)
        if m and (not re.fullmatch(r"-?\d+", m.group(4)) or m.group(4) in ("0", "-1")):
            used.add(m.group(2))
            line = f"{m.group(1)}call i32 @native_{m.group(2)}(i32 {m.group(3)}, i32 {m.group(4)}){m.group(5) or ''}"
        out.append(line)
    out += [f"declare i32 @native_{op}(i32, i32)" for op in sorted(used)]
    return "\n".join(out) + "\n"


def deps(d):
    """The files a clang -MD dependency file lists (spaces escaped as a
    backslash and a space, lines continued by a backslash)"""
    text = d.read_text(errors="replace").replace("\\\n", " ")
    text = text[text.index(": ") + 2:] if ": " in text else ""
    return [Path(p.replace("\\ ", " ")) for p in re.split(r"(?<!\\)\s+", text.strip()) if p]


def stale(obj, real, d):
    """Whether obj is older than its source, any header it included, or this
    script (whose IR rewrites go into every object)"""
    if not obj.exists() or not d.exists():
        return True
    t = obj.stat().st_mtime
    return any(not p.exists() or p.stat().st_mtime > t for p in [real, Path(__file__), *deps(d)])


def compile_game(src, force):
    rel = src.relative_to(DECOMP / "src")
    real = PATCHED / "src" / rel
    if not real.exists():
        real = src
    obj = OUT / "obj" / rel.with_suffix(".o")
    d = obj.with_suffix(".d")
    if not force and not stale(obj, real, d):
        return rel, obj, None, False
    obj.parent.mkdir(parents=True, exist_ok=True)
    ll = obj.with_suffix(".ll")
    r = run([*CC, *GAME_CFLAGS, "-S", "-emit-llvm", "-MD", "-MF", d, f"-I{src.parent}", real, "-o", ll])
    if r.returncode != 0:
        return rel, None, r.stderr, True
    ll_text = mips_divisions(widen_returns(ll.read_text()))
    # main's variables in .data$dw3g1: with the overlays' after them, the
    # game's whole state is one range (platform/state.c's savestates)
    ll_text = overlay_sections(ll_text, "g" if rel.parts[0] == "engine" else "s" if rel.as_posix().startswith(SUB_OVERLAYS) else "m")
    ll.write_text(ll_text)
    r = run([*CC, "-c", *GAME_OPT, "-g", "-Wno-override-module", *SAN_FLAGS, ll, "-o", obj])
    return rel, obj if r.returncode == 0 else None, r.stderr, True


def prefix_stages(objs):
    """Each stage's own symbols get its name as a prefix (WSTAG931_startStage),
    as the decomp's link does, so the 294 stages share one executable. A
    stage's _head.c and main file are renamed together, references included."""
    stages = collections.defaultdict(list)
    for obj in objs:
        m = STAGE.match(obj.with_suffix(".c").name)
        if m:
            stages[m.group(1)].append(obj)
    for stage, group in stages.items():
        names = set()
        for obj in group:
            names.update(run([NM, "--format=just-symbols", "--defined-only", "--extern-only", obj]).stdout.split())
        pairs = OUT / "obj" / f"{stage}.syms"
        pre = "" if X64 else "_"  # i686's cdecl symbols carry an underscore, x64's don't
        pairs.write_text("".join(f"{n} {pre}{stage.upper()}_{n.lstrip('_')}\n" for n in sorted(names)))
        for obj in group:
            run([OBJCOPY, f"--redefine-syms={pairs}", obj])


def cname(sym):
    """The C name of an i686 symbol: cdecl adds one underscore. Only one goes,
    so the compiler's runtime (___divdi3 = __divdi3) stays apart from the game's."""
    return sym if X64 or not sym.startswith("_") else sym[1:]


def symbols(obj):
    """(defined, undefined) external symbols, from one nm: "name type ..." lines"""
    defined, undefined = set(), set()
    for line in run([NM, "--format=posix", "--extern-only", obj]).stdout.splitlines():
        name, kind = line.split()[:2]
        (undefined if kind in "Uw" else defined).add(cname(name))
    return defined, undefined


# The dw3_decomp commit the patches and checks were made against. To move on:
# git pull in dw3_decomp, python native/build.py (patches that no longer apply
# fail here, by name), tools/layout_check.py, a smoke boot, then bump this.
DECOMP_COMMIT = "791932b757b358bb8228f851ce96f4d22ae112dd"
# The PsyQ functions known to be stubbed (one a line): a new one fails the build, so a stub that appears
# by accident (a decomp update, a new call) isn't missed. A real one: add it with --update-stub-baseline
STUB_BASELINE = NATIVE / "tools/stubs.baseline"


def decomp_changes():
    """dw3_decomp's own tracked files changed since its commit, and external/psyq_headers (the headers the game is compiled against) moved or changed.
    The other submodules (m2c, maspsx, decomp-permuter) are the decompilation's tools, not the code built: they are not looked at."""
    own = run(["git", "-C", DECOMP, "status", "--short", "--untracked-files=no", "--ignore-submodules=all"]).stdout
    headers = run(["git", "-C", DECOMP, "status", "--short", "--untracked-files=no", "--", "external/psyq_headers"]).stdout
    return (own + headers).strip()


def provenance(head):
    """What this build was made of, for the report: a bug report says which build it came from."""
    def git(*a, cwd=NATIVE):
        return run(["git", "-C", cwd, *a]).stdout.strip()
    dirty = " (with changes not committed)" if git("status", "--short", "--", ".") else ""
    flags = "sanitized (-Os, UBSan bounds/null)" if SANITIZE else "-O2 (game IR rewritten first)" if O2 else "-O0"
    return [f"- dw3-native-port: {git('rev-parse', 'HEAD')[:12] or 'not a git checkout'}{dirty}",
            f"- dw3_decomp: {head[:12] or 'not a git checkout'}" + ("" if head == DECOMP_COMMIT else f" (the port expects {DECOMP_COMMIT[:12]})") +
            (" (with changes not committed)" if decomp_changes() else ""),
            f"- compiler: {(run([*CC, '--version']).stdout.splitlines() or ['unknown'])[0]}" + (" (MSVC ABI, link.exe)" if MSVC else ""),
            f"- SDL: {SDL.parent.name}",
            f"- game code: {flags}"]


def check_stub_baseline(missing):
    """Fail on a stub the baseline doesn't list; --update-stub-baseline rewrites it from this build."""
    known = set(STUB_BASELINE.read_text().split()) if STUB_BASELINE.exists() else set()
    if "--update-stub-baseline" in sys.argv:
        STUB_BASELINE.write_text("".join(f"{n}\n" for n in missing))
        print(f"stub baseline: {len(missing)} written to {STUB_BASELINE.name}")
        return
    if gone := sorted(known - set(missing)):
        print(f"stub baseline: {', '.join(gone)} no longer stubbed (run --update-stub-baseline to drop them)")
    if new := sorted(set(missing) - known):
        sys.exit("ERROR: PsyQ functions stubbed that the baseline doesn't list:\n" + "".join(f"  {n}\n" for n in new) +
                 "Implement them, or run --update-stub-baseline if the stub is meant to stay.")


def main():
    clean = "--clean" in sys.argv
    head = run(["git", "-C", DECOMP, "rev-parse", "HEAD"]).stdout.strip()
    changes = decomp_changes() if head else ""
    if head != DECOMP_COMMIT or changes:
        if "--allow-decomp-mismatch" not in sys.argv:
            sys.exit(f"ERROR: incompatible dw3_decomp revision\n\nExpected: {DECOMP_COMMIT}\nFound:    {head or 'not a git checkout'}"
                     + (f", with changes not committed:\n{changes}" if changes else "") + "\n\nUse --allow-decomp-mismatch to override.")
        print(f"warning: dw3_decomp is at {head[:7] or '?'}{' with changes' if changes else ''}, the port was made against {DECOMP_COMMIT[:7]} (see DECOMP_COMMIT)")
    if clean and OUT.exists():
        shutil.rmtree(OUT, ignore_errors=True)
    OUT.mkdir(parents=True, exist_ok=True)
    manifest = OUT / "launch_manifest.h"
    r = run([sys.executable, NATIVE / "tools/generate_launch_manifest.py", manifest])
    if r.returncode != 0:
        sys.exit(f"launch inventory failed:\n{r.stdout}{r.stderr}")
    apply_patches()

    srcs = game_sources()
    # a stage's files are renamed together, so when one changes both rebuild
    stale_stages = set()
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        results = list(ex.map(lambda s: compile_game(s, clean), srcs))
    for rel, obj, err, built in results:
        m = STAGE.match(rel.name)
        if built and m:
            stale_stages.add(m.group(1))
    redo = [s for s in srcs if (m := STAGE.match(s.name)) and m.group(1) in stale_stages]
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        again = {r[0]: r for r in ex.map(lambda s: compile_game(s, True), redo)}
    results = [again.get(r[0], r) for r in results]
    prefix_stages([obj for rel, obj, err, built in results if obj is not None and STAGE.match(rel.name) and STAGE.match(rel.name).group(1) in stale_stages])

    failed = [(rel, err) for rel, obj, err, _ in results if obj is None]
    for rel, err in failed:
        print(f"FAILED {rel}\n{err[:2000]}")
    if failed:
        sys.exit(f"{len(failed)} game files failed")

    platform = []
    renderer = sorted(p for d in (("gl", "d3d12") if X64 else ("gl",)) for p in (NATIVE / "platform" / d).glob("*.c"))  # behind renderer.h, gfx.c
    texts = sorted((NATIVE / "launcher").glob("lang_*.c"))  # the launcher's strings: the options menu reads them
    for src in sorted((NATIVE / "platform").glob("*.c")) + renderer + texts:
        rel = src.relative_to(NATIVE / "launcher" if src in texts else NATIVE / "platform")
        obj = OUT / "platform" / rel.with_suffix(".o")
        obj.parent.mkdir(parents=True, exist_ok=True)
        deps = [src, *(NATIVE / "platform").glob("*.h"), *(NATIVE / "include").glob("*.h"), *src.parent.glob("*.h")]
        if src.name == "launch_slots.c":
            deps.append(manifest)
        if clean or not obj.exists() or obj.stat().st_mtime < max(h.stat().st_mtime for h in deps):
            r = run([*CC, *PLATFORM_CFLAGS, src, "-o", obj])
            if r.returncode != 0:
                sys.exit(f"FAILED {rel}\n{r.stderr}")
            if r.stderr:
                print(r.stderr)
        platform.append(obj)

    # the stages' setups, by name, for --dump-stages (platform/stagedump.c)
    stage_list = OUT / "stage_list.c"
    names = sorted(p.stem for p in (OUT / "obj").glob("wstag*.syms") if re.search(r"^_?setupStage ", p.read_text(), re.M))  # i686 symbols carry an underscore
    # and each one's battle list with its length, which FIELDSTG_findBattles reads no further than (patches: field_mode/state.c)
    battles = {}
    for n in names:
        src = next((p for p in (PATCHED / "src/field/stages").glob(f"*/{n}.c")), None) or next((DECOMP / "src/field/stages").glob(f"*/{n}.c"), None)
        m = src and re.search(r"^FieldBattles stageBattles\[\] = \{\n(.*?)^\};", src.read_text(encoding="utf-8"), re.M | re.S)
        if m:
            battles[n] = len(re.findall(r"^\s*\{", m.group(1), re.M))
    with open(stage_list, "w") as f:
        f.writelines(f"void {n.upper()}_setupStage(void); void {n.upper()}_startStage(void);\n" for n in names)
        f.writelines(f"extern char {n.upper()}_stageBattles[];\n" for n in battles)
        f.write("struct { const char *name; void (*setup)(void); void *start; void *battles; int battle_count; } native_stage_list[] = {\n")
        f.writelines(f'    {{"{n}", {n.upper()}_setupStage, (void *){n.upper()}_startStage, {n.upper() + "_stageBattles" if n in battles else 0}, {battles.get(n, 0)}}},\n' for n in names)
        f.write("    {0, 0, 0, 0, 0},\n};\n")
    stage_list_obj = OUT / "stage_list.o"
    r = run([*CC, *PLATFORM_CFLAGS, stage_list, "-o", stage_list_obj])
    if r.returncode != 0:
        sys.exit(r.stderr)
    platform.append(stage_list_obj)

    game_objs = [obj for _, obj, _, _ in results]
    defined, undefined = set(), collections.defaultdict(int)
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        syms = list(ex.map(symbols, game_objs + platform))
    for d, u in syms:
        defined |= d
        for s in u:
            undefined[s] += 1
    # platform/utf8.manifest: paths in UTF-8 whatever the system's code page; platform/version.rc: the tag's version
    sys.path.insert(0, str(NATIVE / "tools"))
    import pe_release
    manifest_obj = OUT / "utf8_res.o"
    r = run([RC, "/nologo", *pe_release.version_defines(NATIVE, rc=True), "/fo", manifest_obj, NATIVE / "platform/utf8.rc"]) if MSVC else \
        run([TC / f"{ARCH}-w64-mingw32-windres.exe", *pe_release.version_defines(NATIVE), "-O", "coff", "-i",
             NATIVE / "platform/utf8.rc", "-o", manifest_obj])
    if r.returncode != 0:
        sys.exit(f"{r.stdout}{r.stderr}")  # rc.exe reports on stdout

    if MSVC:
        # the compiler runtime clang calls into for 64-bit divisions and TLS. The VC toolset ships one
        # built for its own ABI, which is the one clang --target=i386-pc-windows-msvc emits calls to;
        # the llvm-mingw archive is built for windows-gnu (___alldiv, emutls) and misses most of it,
        # so it is only the fallback.
        builtins = next((p for p in (MSVC_LIBS[0] / "clang_rt.builtins-i386.lib",
                                     OUT / "clang_rt.builtins-i386.lib") if p.exists()), None)
        if builtins is None:
            sys.exit("--msvc: no clang_rt.builtins-i386.lib in the VC toolset")

    CRT_ENTRY = "mainCRTStartup"  # the platform's entry is a plain main(); only msvcrt.lib (the /MD
    # startup lib) and libcmt.lib (the static CRT) define it - a stub here would build green and run as nothing

    def link(out):
        """Links the objects listed in objs.rsp into out. /DYNAMICBASE:NO is --no-dynamicbase (the
        fixed image base the 24-bit GPU tags need); /ENTRY: the platform's entry is a plain main(),
        not the WinMain the WINDOWS subsystem asks for by default.

        libcmt.lib (the static CRT, what cl.exe /MT uses) rather than the import libs: the game is
        compiled -nostdinc against the PsyQ headers, so its printf/snprintf/sscanf/vfprintf are
        plain external calls, and UCRT only offers those as __inline wrappers in its headers (its
        import libs do not carry them). With the dynamic libs the link passed only because main.o
        happened to materialise an inline copy for the whole program - which is how every %s of the
        game's own output came out as (null). The static CRT has them, and _chkstk, _fltused, the
        64-bit helpers and the TLS support the MSVC model wants; legacy_stdio_definitions.lib adds
        the printf family the headers stopped inlining, with the legacy (non-ANSI %f) behaviour the
        port already asks mingw for through __USE_MINGW_ANSI_STDIO=0. As under mingw the exe owns
        its CRT and SDL3.dll keeps the dynamic one; nothing crosses the boundary but strings.
        /BASE:0x10000 because the static CRT's .data is ~14 MB and at the default 0x400000 the
        6 MB heap ended above 16 MB, where the GPU's 24-bit tags can't reach it (main.c checks)."""
        if MSVC:
            return run([LINK, "/NOLOGO", f"@{OUT / 'objs.rsp'}", f"/OUT:{out}", "/SUBSYSTEM:WINDOWS",
                        "/ENTRY:" + CRT_ENTRY, "/DYNAMICBASE:NO", "/BASE:0x00010000",
                        *[f"/LIBPATH:{p}" for p in (SDL_LIB, *MSVC_LIBS)],
                        "SDL3.lib", "bcrypt.lib", "libcmt.lib", "oldnames.lib",
                        "legacy_stdio_definitions.lib", "kernel32.lib", builtins],
                       env={**os.environ, "VSLANG": "1033"})  # the unresolved names are read back below
        return run([*CC, f"@{OUT / 'objs.rsp'}", "-o", out, *LDFLAGS])

    def write_objs(objs):
        (OUT / "objs.rsp").write_text("\n".join('"%s"' % str(o).replace("\\", "/") for o in objs))

    def stubs_for(names):
        """stubs.c: one function per name that says once what it was and returns 0."""
        stubs = OUT / "stubs.c"
        with open(stubs, "w") as f:
            f.write('#include <stdio.h>\nvoid log_once(const char *what);\n')
            for n in sorted(names):
                f.write(f'int {n}(void) {{ log_once("stub: {n}"); return 0; }}\n')
        obj = OUT / "stubs.o"
        r = run([*CC, *PLATFORM_CFLAGS, stubs, "-o", obj])
        if r.returncode != 0:
            sys.exit(r.stderr)
        return obj

    exe = OUT / (sys.argv[sys.argv.index("--exe") + 1] if "--exe" in sys.argv else "dw2003-menuedit.exe" if EDITOR else "dw2003.exe")
    if MSVC:
        # What the host libraries don't have is the linker's own answer: llvm-nm lists none of what a
        # COFF import lib resolves (msvcrt.lib does not even show memcpy), so reading them would stub
        # working symbols. Link, stub what comes back unresolved, link again - each pass reaches
        # deeper, and it ends when a pass adds nothing new.
        missing, objs = [], game_objs + platform + [manifest_obj]
        while True:
            write_objs(objs + ([stubs_for(missing)] if missing else []))
            r = link(exe)
            if r.returncode == 0:
                break
            # VSLANG=1033 above, but link.exe answers in the system's language anyway, so both wordings
            # go into the pattern. The name must start with cdecl's underscore (or a C++/stdcall mark):
            # LNK1120's summary, "1 externos sin resolver", is not a symbol.
            new = {cname(a or b) for a, b in re.findall(r"([?@_]\S*) sin resolver|unresolved external symbol ([?@_]\S*)",
                                                        r.stdout + r.stderr)} - {""}
            new = {n for n in new if not n.startswith(("SDL_", "_"))}  # as in the mingw pass
            if CRT_ENTRY in new:
                sys.exit(f"--msvc: {CRT_ENTRY} did not resolve, so the CRT startup library is not on "
                         "the link. It is not stubbable: the exe would build and do nothing.")
            if not new - set(missing):
                sys.exit(f"link failed:\n{(r.stderr + r.stdout)[:4000]}")  # link.exe reports on stdout
            missing = sorted(set(missing) | new)
    else:
        host_libs = [TC.parent / f"{ARCH}-w64-mingw32/lib" / f"lib{name}.a"
                     for name in ("msvcrt", "bcrypt", *(("dxguid",) if X64 else ()))]
        host = set(run([NM, "--format=just-symbols", "--defined-only", "--extern-only", *host_libs]).stdout.split())
        host = {cname(s) for s in host}
        missing = sorted(s for s in undefined if s not in defined and s not in host
                         and not s.startswith(("SDL_", "_")))  # _x: the C runtime's and compiler's
        # memory.o first: the zeroed variables go in the objects' order, and the heap has to end below 16 MB
        write_objs(sorted(game_objs + platform, key=lambda o: o.name != "memory.o") + [stubs_for(missing), manifest_obj])
        r = link(exe)
        if r.returncode != 0:
            sys.exit(f"link failed:\n{(r.stderr + r.stdout)[:4000]}")
    # main.c refuses to start with the heap past 16 MB (the GPU's 24-bit tags): said here, not at the player's
    heap = re.search(r"^([0-9a-f]+) \w _?HEAP_BASE$", run([NM, exe]).stdout, re.M)
    if heap and not SANITIZE:
        left = 0x1000000 - 0x600000 - int(heap.group(1), 16)  # NATIVE_HEAP_SIZE
        if left < 0:
            sys.exit(f"the game's heap ends {-left} bytes above 16 MB: the exe would not start")
        print(f"{left // 1024} KB left below 16 MB")
    # the game's own tables out of the exe, read back from the player's disc (platform/fill.c)
    import asset_scan
    stripped = asset_scan.strip(exe)
    # --2gb: not large-address-aware, so no pointer at all needs more than 31 bits (to tell a truncated host
    # pointer from another bug). Not by default: the card's driver runs out of memory at render_scale 8
    if X64 and "--2gb" in sys.argv:
        import struct
        with open(exe, "r+b") as f:
            f.seek(0x3C)
            pe = struct.unpack("<I", f.read(4))[0]
            f.seek(pe + 22)
            chars = struct.unpack("<H", f.read(2))[0]
            f.seek(pe + 22)
            f.write(struct.pack("<H", chars & ~0x20))
    dll = OUT / "SDL3.dll"
    if not dll.exists() or dll.read_bytes() != SDL_DLL.read_bytes():  # a running game locks it
        shutil.copy2(SDL_DLL, dll)
    shutil.copy2(NATIVE / "config/technique_visuals.ini", OUT / "technique_visuals.ini")

    with open(OUT / "report.md", "w", encoding="utf-8") as f:
        f.write(f"# Native build\n\n{len(srcs)} game files, {len(platform)} platform files, "
                f"{len(missing)} PsyQ functions still stubbed\n\n## Stubbed\n\n")
        f.writelines(f"- {n}\n" for n in missing)
        f.write("\n## Made with\n\n" + "\n".join(provenance(head)) + "\n")
    check_stub_baseline(missing)
    print(f"OK {exe} ({len(missing)} stubs left, see build/report.md; {stripped} bytes of the game's tables "
          f"left to the player's disc)")


def selftest():
    ll = ("define dso_local zeroext i8 @f(ptr noundef %0) #0 !dbg !5 {\n  ret i8 -1, !dbg !9\n}\n"
          "define dso_local signext i16 @g() #0 {\n  ret i16 %3\n}\n"
          "define dso_local i32 @h() #0 {\n  ret i32 0\n}\n")
    want = ("define dso_local i32 @f(ptr noundef %0) #0 !dbg !5 {\n  %__ret1 = zext i8 -1 to i32\n"
            "  ret i32 %__ret1, !dbg !9\n}\ndefine dso_local i32 @g() #0 {\n  %__ret2 = sext i16 %3 to i32\n"
            "  ret i32 %__ret2\n}\ndefine dso_local i32 @h() #0 {\n  ret i32 0\n}\n")
    assert widen_returns(ll) == want, widen_returns(ll)
    ll = "define dso_local i32 @k(i8 noundef zeroext %0, i16 noundef signext %1) #0 {\n  ret i32 0\n}\n"
    want = "define dso_local i32 @k(i8 noundef %0, i16 noundef %1) #0 {\n  ret i32 0\n}\n"
    assert widen_returns(ll) == want, widen_returns(ll)
    ll = ("@a = dso_local global i32 1, align 4, !dbg !0\n@b = internal global [2 x i8] zeroinitializer, align 1\n"
          "@c = dso_local constant i32 2, align 4\n@d = external dso_local global i32, align 4\n"
          "@e = common dso_local global [2 x i32] zeroinitializer, align 4\n")
    want = ('@a = dso_local global i32 1, section ".data$dw3m1", align 4, !dbg !0\n'
            '@b = internal global [2 x i8] zeroinitializer, section ".data$dw3m1", align 1\n'
            "@c = dso_local constant i32 2, align 4\n@d = external dso_local global i32, align 4\n"
            '@e = dso_local global [2 x i32] zeroinitializer, section ".data$dw3m1", align 4\n')
    assert overlay_sections(ll, "m") == want, overlay_sections(ll, "m")
    ll = "  %5 = srem i32 %3, %4, !dbg !7\n  %6 = sdiv i32 %3, 10\n  %7 = udiv exact i32 %3, 0\n"
    want = ("  %5 = call i32 @native_srem(i32 %3, i32 %4), !dbg !7\n  %6 = sdiv i32 %3, 10\n"
            "  %7 = call i32 @native_udiv(i32 %3, i32 0)\ndeclare i32 @native_srem(i32, i32)\n"
            "declare i32 @native_udiv(i32, i32)\n")
    assert mips_divisions(ll) == want, mips_divisions(ll)
    import tempfile
    d = Path(tempfile.mkdtemp()) / "t.d"
    d.write_text("F:\\a\\b\\ c\\x.ll: F:\\a\\b\\ c\\x.c \\\n  F:\\inc\\game.h F:\\inc\\heap\\ h.h\n")
    assert [str(p) for p in deps(d)] == ["F:\\a\\b c\\x.c", "F:\\inc\\game.h", "F:\\inc\\heap h.h"], deps(d)
    global STUB_BASELINE
    keep, STUB_BASELINE = STUB_BASELINE, d.with_name("stubs.baseline")  # a baseline: a known stub passes, a new one fails
    STUB_BASELINE.write_text("A\nB\n")
    check_stub_baseline(["A"])
    try:
        check_stub_baseline(["A", "C"])
        raise AssertionError("a new stub passed")
    except SystemExit as e:
        assert "  C\n" in str(e) and "  A\n" not in str(e), e
    STUB_BASELINE = keep
    print("selftest OK")


if __name__ == "__main__":
    selftest() if "--selftest" in sys.argv else main()
