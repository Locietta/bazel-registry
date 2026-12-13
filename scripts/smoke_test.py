#!/usr/bin/env python3
"""Run the smoke workspace against this local registry checkout."""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
from pathlib import Path


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", default=None, help="Optional Bazel --config (e.g. release, asan)")
    parser.add_argument("--repository-cache", default=None, help="Optional --repository_cache path")
    parser.add_argument("targets", nargs="*", default=["//:all"], help="Targets to test")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    root = Path(__file__).resolve().parent.parent
    smoke_dir = root / "smoke"

    cmd = [
        "bazelisk",
        "test",
        f"--registry={root.as_uri()}",
        "--registry=https://raw.githubusercontent.com/engrave-music/bazel-registry/main",
        "--registry=https://bcr.bazel.build/",
    ]
    if args.config:
        cmd.append(f"--config={args.config}")
    if args.repository_cache:
        cmd.append(f"--repository_cache={args.repository_cache}")
    cmd.extend(args.targets)

    env = os.environ.copy()
    if sys.platform != "win32":
        conda_prefix = env.get("CONDA_PREFIX")
        if conda_prefix:
            lib_dir = str(Path(conda_prefix) / "lib")
            existing = env.get("LD_LIBRARY_PATH", "")
            env["LD_LIBRARY_PATH"] = f"{lib_dir}:{existing}" if existing else lib_dir

    print("Running:", " ".join(cmd))
    return subprocess.call(cmd, cwd=smoke_dir, env=env)


if __name__ == "__main__":
    raise SystemExit(main())
