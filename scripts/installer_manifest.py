#!/usr/bin/env python3
"""Packages a firmware build for the web installer (installer/).

Writes the build's flash images and a manifest.json describing them into an
output folder, which the installer workflow (.github/workflows/installer.yml)
deploys next to the installer page. The offsets come from PlatformIO's own
project metadata, the same ones `pio run -t upload` writes to, so the installer
always matches how the firmware is flashed by hand.

The images are written one by one at their own offsets rather than as one
merged image from 0x0: NVS (droids, calibration, settings, diagnostics) sits
between the partition table and the app, and a merged image would wipe it.

Usage:
  installer_manifest.py --project DIR --env esp32s3 --tag v1.1.0 \
      --release-url URL --out DIR
  installer_manifest.py --none --out DIR   # no release published yet
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys

# ESP image header byte 3, high nibble: the flash size the bootloader was
# built for (esptool's image format).
FLASH_SIZE_CODES_MB = {0: 1, 1: 2, 2: 4, 3: 8, 4: 16, 5: 32, 6: 64, 7: 128}
ESP_IMAGE_MAGIC = 0xE9


class ManifestError(Exception):
    pass


def semver_from_header(text):
    """FIRMWARE_SEMVER from include/firmware_version.h."""
    match = re.search(r'#define\s+FIRMWARE_SEMVER\s+"([^"]+)"', text)
    if not match:
        raise ManifestError("FIRMWARE_SEMVER not found in firmware_version.h")
    return match.group(1)


def check_tag(tag, semver):
    """The release tag must name the version the firmware reports."""
    if tag not in (semver, "v" + semver):
        raise ManifestError(
            f"Release tag {tag} doesn't match FIRMWARE_SEMVER {semver}: "
            f"bump include/firmware_version.h or retag as v{semver}"
        )


def flash_size_mb(bootloader):
    """The flash size in MB that a bootloader image's header declares."""
    if len(bootloader) < 4 or bootloader[0] != ESP_IMAGE_MAGIC:
        raise ManifestError("bootloader.bin is not an ESP image")
    code = bootloader[3] >> 4
    if code not in FLASH_SIZE_CODES_MB:
        raise ManifestError(f"Unknown flash size code {code} in bootloader.bin")
    return FLASH_SIZE_CODES_MB[code]


def flash_parts(metadata):
    """(name, source path, offset) for every image, in flash order.

    `metadata` is one environment's entry from
    `pio project metadata --json-output`: its extra.flash_images, then the
    app (prog_path's .bin) at extra.application_offset.
    """
    extra = metadata.get("extra") or {}
    images = extra.get("flash_images")
    app_offset = extra.get("application_offset")
    prog_path = metadata.get("prog_path")
    if not images or not app_offset or not prog_path:
        raise ManifestError("PlatformIO metadata has no flash images")
    parts = []
    for image in images:
        name = os.path.splitext(os.path.basename(image["path"]))[0]
        parts.append((name, image["path"], int(image["offset"], 16)))
    parts.append(("firmware", os.path.splitext(prog_path)[0] + ".bin",
                  int(app_offset, 16)))
    parts.sort(key=lambda part: part[2])
    names = [part[0] for part in parts]
    if len(set(names)) != len(names):
        raise ManifestError(f"Two flash images share a name: {names}")
    return parts


def build_manifest(version, tag, commit, release_url, flash_mb, parts, sizes):
    """The manifest the installer page reads. Files are under `version`/."""
    return {
        "available": True,
        "version": version,
        "tag": tag,
        "commit": commit,
        "releaseUrl": release_url,
        "chip": "ESP32-S3",
        "flashSizeMB": flash_mb,
        "parts": [
            {
                "name": name,
                "file": f"{version}/{name}.bin",
                "offset": offset,
                "size": sizes[name],
            }
            for name, _, offset in parts
        ],
    }


def write_json(path, data):
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2)
        f.write("\n")


def run_metadata(project, env):
    result = subprocess.run(
        ["pio", "project", "metadata", "-d", project, "-e", env,
         "--json-output"],
        check=True, stdout=subprocess.PIPE)
    return json.loads(result.stdout)[env]


def git_commit(project):
    result = subprocess.run(["git", "-C", project, "rev-parse", "--short",
                             "HEAD"], check=True, stdout=subprocess.PIPE)
    return result.stdout.decode().strip()


def package(args):
    with open(os.path.join(args.project, "include", "firmware_version.h"),
              encoding="utf-8") as f:
        version = semver_from_header(f.read())
    check_tag(args.tag, version)

    parts = flash_parts(run_metadata(args.project, args.env))
    out_dir = os.path.join(args.out, version)
    os.makedirs(out_dir, exist_ok=True)
    sizes = {}
    flash_mb = None
    for name, source, _ in parts:
        with open(source, "rb") as f:
            data = f.read()
        if name == "bootloader":
            flash_mb = flash_size_mb(data)
        sizes[name] = len(data)
        shutil.copyfile(source, os.path.join(out_dir, name + ".bin"))
    if flash_mb is None:
        raise ManifestError("No bootloader image in the build")

    manifest = build_manifest(version, args.tag, git_commit(args.project),
                              args.release_url, flash_mb, parts, sizes)
    write_json(os.path.join(args.out, "manifest.json"), manifest)
    for part in manifest["parts"]:
        print(f"{part['offset']:#07x} {part['file']} ({part['size']} bytes)")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--out", required=True)
    parser.add_argument("--none", action="store_true",
                        help="no release yet: write an empty manifest")
    parser.add_argument("--project")
    parser.add_argument("--env", default="esp32s3")
    parser.add_argument("--tag")
    parser.add_argument("--release-url", default="")
    args = parser.parse_args(argv)

    os.makedirs(args.out, exist_ok=True)
    if args.none:
        write_json(os.path.join(args.out, "manifest.json"),
                   {"available": False})
        return 0
    if not args.project or not args.tag:
        parser.error("--project and --tag are required unless --none")
    try:
        package(args)
    except ManifestError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
