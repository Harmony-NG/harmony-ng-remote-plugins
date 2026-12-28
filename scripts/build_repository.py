#!/usr/bin/env python3
"""Packs the remote plugins of this repository and writes repository.json.

    python3 scripts/build_repository.py pack DIST          one <id>-<version>.tar.gz per plugin
                                                           (PLUGINS="a b" limits it; "all"/unset: all)
    python3 scripts/build_repository.py index DIST URL     repository.json from the packages in
                                                           DIST, downloaded from URL/<tag>/<file>
    python3 scripts/build_repository.py list               <id> <version> <tag> <file> per plugin

A plugin is a folder with manifest.json under themes/ or apps/ ("target": "remote", see
docs/REMOTE_PLUGINS.md in Harmony-NG/harmony-ng). The package is manifest.json first, then the
other files: plain files and folders only, no hidden names, at most 1 MB. Its release tag is
<id>-v<version>. The Hub checks every package against the SHA-256 in repository.json.
"""
import hashlib
import io
import json
import os
import pathlib
import re
import sys
import tarfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
MAX_BYTES = 1024 * 1024
ID_RE = re.compile(r"^[a-z0-9](?:[a-z0-9-]{0,14}[a-z0-9])?$")
VER_RE = re.compile(r"^(\d{1,3})\.(\d{1,3})\.(\d{1,3})$")
SKIP = ("src", "build", "tests", "README.md")
SKIP_SUFFIX = (".sh", ".tar.gz", ".tgz")


def plugins() -> list[tuple[pathlib.Path, dict]]:
    out = []
    for kind in ("themes", "apps"):
        for manifest in sorted((ROOT / kind).glob("*/manifest.json")):
            meta = json.loads(manifest.read_text(encoding="utf-8"))
            folder = manifest.parent
            problems = []
            if meta.get("target") != "remote":
                problems.append('"target" must be "remote"')
            if meta.get("type") not in ("theme", "app") or (kind == "themes") != (meta.get("type") == "theme"):
                problems.append(f'"type" does not fit {kind}/')
            if not ID_RE.match(str(meta.get("id", ""))) or meta.get("id") != folder.name:
                problems.append('"id" must be the folder name, 1 to 16 of a-z 0-9 -')
            m = VER_RE.match(str(meta.get("version", "")))
            if not m or any(int(x) > 255 for x in m.groups()):
                problems.append('"version" must be x.y.z (0..255 each)')
            if "bundled" in meta:
                problems.append('"bundled" is for the firmware\'s own copies')
            if meta.get("type") == "app":
                entry = str(meta.get("entrypoint", ""))
                if not entry.startswith("bin/") or "/" in entry[4:] or not entry[4:]:
                    problems.append('"entrypoint" must be a program in bin/')
            if problems:
                raise SystemExit(f"{manifest.relative_to(ROOT)}: " + "; ".join(problems))
            out.append((folder, meta))
    return out


def pack(folder: pathlib.Path) -> bytes:
    meta = json.loads((folder / "manifest.json").read_text(encoding="utf-8"))
    if meta.get("type") == "app" and not (folder / meta["entrypoint"]).is_file():
        raise SystemExit(f"{folder.name}: {meta['entrypoint']} is not built (run {folder.name}/build.sh)")
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz", format=tarfile.USTAR_FORMAT, compresslevel=9) as tar:
        def add(path: pathlib.Path) -> None:
            rel = path.relative_to(folder).as_posix()
            if any(part.startswith(".") for part in rel.split("/")):
                return
            if path.is_symlink():
                raise SystemExit(f"{folder.name}/{rel}: links are not allowed in a package")
            info = tarfile.TarInfo(rel)
            info.uid = info.gid = 0
            info.mtime = 0
            if path.is_dir():
                info.type = tarfile.DIRTYPE
                info.mode = 0o755
                tar.addfile(info)
                for child in sorted(path.iterdir()):
                    add(child)
            else:
                data = path.read_bytes()
                info.size = len(data)
                info.mode = 0o755 if rel.startswith("bin/") else 0o644
                tar.addfile(info, io.BytesIO(data))
        add(folder / "manifest.json")
        for child in sorted(folder.iterdir()):
            if child.name != "manifest.json" and child.name not in SKIP and not child.name.endswith(SKIP_SUFFIX):
                add(child)
    # the same bytes for the same files: no name or time in the gzip header
    raw = buf.getvalue()
    data = raw[:4] + b"\0\0\0\0" + raw[8:]
    if len(data) > MAX_BYTES:
        raise SystemExit(f"{folder.name}: package is {len(data)} bytes, more than 1 MB")
    return data


def file_name(meta: dict) -> str:
    return f"{meta['id']}-{meta['version']}.tar.gz"


def tag(meta: dict) -> str:
    return f"{meta['id']}-v{meta['version']}"


def cmd_pack(dist: pathlib.Path, only: set[str] | None = None) -> None:
    dist.mkdir(parents=True, exist_ok=True)
    for folder, meta in plugins():
        if only is not None and meta["id"] not in only:
            continue
        out = dist / file_name(meta)
        out.write_bytes(pack(folder))
        print(f"{tag(meta)} {out.name}")


def cmd_list() -> None:
    for _, meta in plugins():
        print(f"{meta['id']} {meta['version']} {tag(meta)} {file_name(meta)}")


def cmd_index(dist: pathlib.Path, base_url: str) -> None:
    entries = []
    for folder, meta in plugins():
        path = dist / file_name(meta)
        if not path.is_file():
            print(f"[!] {path.name} missing: {meta['id']} left out", file=sys.stderr)
            continue
        data = path.read_bytes()
        e = {k: meta[k] for k in ("id", "type", "name", "version", "description", "author", "api",
                                  "theme_api", "min_harmony_version", "platform", "libc", "permissions",
                                  "plugins", "homepage") if k in meta}
        e["url"] = f"{base_url.rstrip('/')}/{tag(meta)}/{path.name}"
        e["sha256"] = hashlib.sha256(data).hexdigest()
        e["size"] = len(data)
        for pic in ("preview.png", "icon.png"):
            if (folder / pic).is_file():
                e[pic[:-4]] = (f"https://raw.githubusercontent.com/Harmony-NG/harmony-ng-remote-plugins/main/"
                               f"{folder.relative_to(ROOT).as_posix()}/{pic}")
        entries.append(e)
    repo = {"catalog": "remote-plugins", "version": 1, "plugins": entries}
    (ROOT / "repository.json").write_text(json.dumps(repo, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"repository.json: {len(entries)} plugins")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "pack":
        sel = os.environ.get("PLUGINS")
        only = None if sel is None or sel.strip() == "all" else set(sel.split())
        cmd_pack(pathlib.Path(sys.argv[2]), only)
    elif len(sys.argv) == 4 and sys.argv[1] == "index":
        cmd_index(pathlib.Path(sys.argv[2]), sys.argv[3])
    elif len(sys.argv) == 2 and sys.argv[1] == "list":
        cmd_list()
    else:
        raise SystemExit(__doc__)
