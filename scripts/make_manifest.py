#!/usr/bin/env python3
"""Write manifest.json (ESP Web Tools) and firmware/info.json for the installer site.

Usage: python scripts/make_manifest.py <site-dir> <version> <xiaozhi-ref> <repo-commit>
"""
import datetime
import hashlib
import json
import sys
from pathlib import Path


def main() -> None:
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    site, version, xz_ref, commit = Path(sys.argv[1]), *sys.argv[2:]
    fw = site / "firmware" / "walle-s3cam.bin"
    data = fw.read_bytes()

    manifest = {
        "name": "Wall-E S3 CAM",
        "version": version,
        "new_install_prompt_erase": True,
        "builds": [
            {
                "chipFamily": "ESP32-S3",
                "parts": [{"path": "firmware/walle-s3cam.bin", "offset": 0}],
            }
        ],
    }
    info = {
        "version": version,
        "built_at": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="minutes"),
        "xiaozhi_ref": xz_ref,
        "commit": commit,
        "size_bytes": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
    }
    (site / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    (site / "firmware" / "info.json").write_text(json.dumps(info, indent=2), encoding="utf-8")
    print(json.dumps(info, indent=2))


if __name__ == "__main__":
    main()
