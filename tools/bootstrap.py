#!/usr/bin/env python3
import argparse
import os
import platform
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
GAME_PIN = "19eadb0fde3d8bea419fabcfb1ce4ab561b1bca2"
LIBRW_PINS = {
    "aap": "18532c2e13efbc1aa43f0b00b4459831f9414de0",
    "nosro1": "b34f2947d72a237ab9402f079a5f0dd9cbcafa33",
}
LIBRW_PATCHES = {
    "aap": "librw",
    "nosro1": "librw-nosro1",
}


def git(repo, *args, check=True):
    return subprocess.run(["git", "-C", repo, *args], check=check, capture_output=True, text=True)


def is_git(repo):
    return os.path.isdir(repo) and git(repo, "rev-parse", "--is-inside-work-tree", check=False).returncode == 0


def head(repo):
    r = git(repo, "rev-parse", "HEAD", check=False)
    return r.stdout.strip() if r.returncode == 0 else ""


def patches(directory):
    if not os.path.isdir(directory):
        return []
    return [os.path.join(directory, name) for name in sorted(os.listdir(directory)) if name.endswith(".patch")]


def state(repo, patch):
    applies = git(repo, "apply", "--check", patch, check=False).returncode == 0
    applied = git(repo, "apply", "--reverse", "--check", patch, check=False).returncode == 0
    return applies, applied


def ensure_patch(repo, patch, check):
    applies, applied = state(repo, patch)
    if applied:
        print("applied:", os.path.basename(patch))
        return True
    if not applies:
        print("conflict:", patch, file=sys.stderr)
        return False
    if check:
        print("pending:", os.path.basename(patch))
        return True
    r = git(repo, "apply", patch, check=False)
    if r.returncode != 0:
        print(r.stderr, file=sys.stderr)
        return False
    print("patched:", os.path.basename(patch))
    return True


def verify_pin(repo, pin, name):
    if not is_git(repo):
        print("missing", name, "tree:", repo, file=sys.stderr)
        return False
    current = head(repo)
    if current != pin:
        print(f"{name} is at {current}, expected {pin}", file=sys.stderr)
        return False
    return True


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--game-dir", default=os.path.join(ROOT, "vendor", "gtasa-pc-matching"))
    ap.add_argument("--librw-dir")
    ap.add_argument("--flavor", choices=sorted(LIBRW_PINS), default="aap")
    ap.add_argument("--arch", choices=("x86_64", "aarch64"),
                    default="aarch64" if platform.machine() in ("aarch64", "arm64") else "x86_64")
    ap.add_argument("--eax-header")
    ap.add_argument("--no-librw-patches", action="store_true")
    args = ap.parse_args()
    if args.librw_dir is None:
        args.librw_dir = os.path.join(ROOT, "vendor", "librw" if args.flavor == "aap" else "librw-nosro1")

    game = os.path.abspath(args.game_dir)
    librw = os.path.abspath(args.librw_dir)

    if not args.check and (not is_git(game) or not is_git(librw)):
        r = subprocess.run(["git", "-C", ROOT, "submodule", "update", "--init", "--recursive"])
        if r.returncode != 0:
            return 1

    ok = verify_pin(game, GAME_PIN, "gtasa-pc-matching")
    ok = verify_pin(librw, LIBRW_PINS[args.flavor], "librw") and ok
    if not ok:
        return 1

    eax_dst = os.path.join(game, "deps", "eax40", "include", "eax.h")
    if not os.path.exists(eax_dst):
        if args.eax_header and not os.path.isfile(args.eax_header):
            print("eax header not found:", args.eax_header, file=sys.stderr)
            ok = False
        elif args.check:
            if args.eax_header:
                print("pending: deps/eax40 symlink", file=sys.stderr)
            else:
                print("missing deps/eax40/include/eax.h in the gtasa-pc-matching checkout", file=sys.stderr)
                print("pass --eax-header PATH if the checkout does not provide it", file=sys.stderr)
                ok = False
        elif args.eax_header:
            os.makedirs(os.path.dirname(eax_dst), exist_ok=True)
            os.symlink(os.path.abspath(args.eax_header), eax_dst)
        else:
            print("missing deps/eax40/include/eax.h in the gtasa-pc-matching checkout", file=sys.stderr)
            print("pass --eax-header PATH if the checkout does not provide it", file=sys.stderr)
            ok = False

    game_patches = patches(os.path.join(ROOT, "patches", "gtasa-pc-matching"))
    arch_patches = []
    if args.arch != "x86_64":
        arch_patches = patches(os.path.join(ROOT, "patches", "gtasa-pc-matching", args.arch))
    arch_applied = bool(arch_patches) and all(state(game, patch)[1] for patch in arch_patches)
    librw_patches = [] if args.no_librw_patches else patches(os.path.join(ROOT, "patches", LIBRW_PATCHES[args.flavor]))
    for patch in game_patches:
        if arch_applied:
            applies, applied = state(game, patch)
            if not applies and not applied:
                print("applied (with", args.arch, "overlay):", os.path.basename(patch))
                continue
        ok = ensure_patch(game, patch, args.check) and ok
    for patch in arch_patches:
        ok = ensure_patch(game, patch, args.check) and ok
    for patch in librw_patches:
        ok = ensure_patch(librw, patch, args.check) and ok
    if not ok:
        return 1
    if args.check:
        print("bootstrap check: ready")
    else:
        print("bootstrap: ready")
    return 0


if __name__ == "__main__":
    sys.exit(main())
