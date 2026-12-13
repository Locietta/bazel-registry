#!/usr/bin/env python3
"""Publish a tagged GitHub release into this Bazel module registry."""

from __future__ import annotations

import argparse
import base64
import hashlib
import io
import json
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("module", help="Module name under modules/")
    parser.add_argument("version", help="Release version (e.g. 0.6.0)")
    parser.add_argument(
        "--repo",
        help="GitHub repository as owner/name (defaults to existing metadata or Locietta/<module>)",
    )
    parser.add_argument(
        "--tag",
        help="Git tag name (defaults to v<version>)",
    )
    return parser.parse_args()


def write_lf(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(text.replace("\r\n", "\n").encode("utf-8"))


def main() -> int:
    args = parse_args()
    root = Path(__file__).resolve().parent.parent
    mod_dir = root / "modules" / args.module
    meta_path = mod_dir / "metadata.json"

    repo = args.repo
    meta: dict[str, object]
    if meta_path.is_file():
        meta = json.loads(meta_path.read_text(encoding="utf-8"))
        if not repo:
            repos = meta.get("repository") or []
            if isinstance(repos, list) and repos and str(repos[0]).startswith("github:"):
                repo = str(repos[0])[len("github:") :]
    else:
        repo = repo or f"Locietta/{args.module}"
        meta = {
            "homepage": f"https://github.com/{repo}",
            "maintainers": [{"github": "Locietta", "name": "Locietta"}],
            "repository": [f"github:{repo}"],
            "versions": [],
            "yanked_versions": {},
        }

    repo = repo or f"Locietta/{args.module}"
    tag = args.tag or f"v{args.version}"
    url = f"https://github.com/{repo}/archive/refs/tags/{tag}.tar.gz"
    print(f"Downloading {url} ...")
    data = urllib.request.urlopen(url).read()
    integrity = "sha256-" + base64.b64encode(hashlib.sha256(data).digest()).decode("ascii")

    with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as tf:
        tops = sorted({member.name.split("/", 1)[0] for member in tf.getmembers() if member.name})
        if len(tops) != 1:
            raise RuntimeError(f"Expected a single top-level directory in archive, found {tops}")
        strip_prefix = tops[0]
        mod_member = tf.extractfile(f"{strip_prefix}/MODULE.bazel")
        if mod_member is None:
            raise RuntimeError(f"Archive is missing {strip_prefix}/MODULE.bazel")
        module_bazel = mod_member.read().decode("utf-8")

    ver_dir = mod_dir / args.version
    write_lf(ver_dir / "MODULE.bazel", module_bazel)
    write_lf(
        ver_dir / "source.json",
        json.dumps(
            {
                "url": url,
                "integrity": integrity,
                "strip_prefix": strip_prefix,
            },
            indent=2,
        )
        + "\n",
    )

    versions = list(meta.get("versions") or [])
    if args.version not in versions:
        versions.append(args.version)
    meta["versions"] = versions
    write_lf(meta_path, json.dumps(meta, indent=2) + "\n")

    print(f"Published {args.module}@{args.version} ({integrity})")
    return subprocess.call([sys.executable, str(root / "scripts" / "validate_registry.py")])


if __name__ == "__main__":
    raise SystemExit(main())
