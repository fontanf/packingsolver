"""Download the data.

The archives listed in data/data.json are downloaded from the GitHub releases
of the repository. The manifest pins the URL and the SHA-256 checksum of each
archive, so each version of the repository downloads the data it has been
tested with. An archive is only downloaded again when its checksum in the
manifest changes. The archives are created with
'scripts/create_data_archives.py'.

The other data are downloaded from Google Drive.

Usage:
    python3 scripts/download_data.py [--data <name> ...]

'--data onedimensional' downloads both the 'onedimensional' and the
'onedimensional_raw' archives.
"""

import argparse
import hashlib
import json
import os
import pathlib
import shutil
import sys
import tarfile
import time
import urllib.request


DATA_DIRECTORY = pathlib.Path("data")
MANIFEST_PATH = DATA_DIRECTORY / "data.json"


def sha256sum(path):
    hasher = hashlib.sha256()
    with open(path, "rb") as file:
        for chunk in iter(lambda: file.read(1 << 20), b""):
            hasher.update(chunk)
    return hasher.hexdigest()


def safe_extract(archive_path, destination):
    """Extract a tar archive, refusing members that would be written outside
    of the destination directory."""
    destination = destination.resolve()
    with tarfile.open(archive_path, "r:*") as archive:
        for member in archive.getmembers():
            if not (member.isfile() or member.isdir()):
                raise ValueError(f"Unexpected member type: {member.name}")
            member_path = (destination / member.name).resolve()
            if destination not in member_path.parents and member_path != destination:
                raise ValueError(f"Unsafe member path: {member.name}")
        archive.extractall(destination)


def download_archive(archive):
    """Download and extract an archive of the manifest."""
    name = archive["name"]

    # The checksum of the last extracted version of the archive is stored in
    # a marker file.
    marker_path = DATA_DIRECTORY / f".{name}.sha256"
    if marker_path.exists() and marker_path.read_text().strip() == archive["sha256"]:
        print(f"{name}: up to date")
        return

    archive_path = DATA_DIRECTORY / pathlib.Path(archive["url"]).name
    print(f"{name}: downloading {archive['url']}")
    with urllib.request.urlopen(archive["url"]) as response, open(archive_path, "wb") as file:
        shutil.copyfileobj(response, file)

    checksum = sha256sum(archive_path)
    if checksum != archive["sha256"]:
        archive_path.unlink()
        raise ValueError(
                f"{name}: wrong checksum; "
                f"expected {archive['sha256']}; "
                f"got {checksum}.")

    print(f"{name}: extracting")
    safe_extract(archive_path, DATA_DIRECTORY)
    archive_path.unlink()
    marker_path.write_text(archive["sha256"] + "\n")


def download(url, dest, file_format="7z"):
    """Download and extract an archive from Google Drive."""
    import gdown
    import py7zr
    for attempt in range(3):
        print(f"Downloading {url} (attempt {attempt + 1}/3)...")
        try:
            if file_format == "7z":
                gdown.download(url=url, output="data.7z")
                print(f"Download complete. Extracting to {dest}...")
                with py7zr.SevenZipFile("data.7z", mode="r") as z:
                    z.extractall(path=dest)
                pathlib.Path("data.7z").unlink()
            elif file_format == "tar.gz":
                gdown.download(url=url, output="data.tar.gz")
                print(f"Download complete. Extracting to {dest}...")
                dest.mkdir(parents=True, exist_ok=True)
                os.system(f"tar zxf data.tar.gz -C '{dest}'")
                pathlib.Path("data.tar.gz").unlink()
        except Exception as e:
            print(f"Error: {e}")
            time.sleep(10)
            continue
        print(f"Done.")
        return
    print(f"Failed to download {url} after 3 attempts.")
    sys.exit(1)


parser = argparse.ArgumentParser(description="Download the data.")
parser.add_argument(
        "-d", "--data",
        type=str,
        nargs='*',
        help="names of the data to download (default: all)")
args = parser.parse_args()


# Archives of the manifest.
with open(MANIFEST_PATH, "r") as manifest_file:
    manifest = json.load(manifest_file)
for archive in manifest["archives"]:
    name = archive["name"]
    if (args.data is None
            or name in args.data
            or (name.endswith("_raw") and name[:-len("_raw")] in args.data)):
        download_archive(archive)


# Google Drive.
if args.data is None or "imahori2010" in args.data:
    download(
            "https://drive.google.com/file/d/1Wt72KVUSD_WrRUgWgEkSofpQR2pswsrv/view?usp=drive_link",
            pathlib.Path("data") / "rectangle_raw")
    download(
            "https://drive.google.com/file/d/1YPjpvDJzZRPzWjh0bhmu77fv-eWB1KoJ/view?usp=drive_link",
            pathlib.Path("data") / "rectangle")


if args.data is None or "roadef2022_2024-04-25_kp" in args.data:
    download(
        "https://drive.google.com/file/d/1HbK0QJQyDk7fII8jF9nBMP0sD-D1E3N-/view?usp=drive_link",
        pathlib.Path("data") / "boxstacks")

if args.data is None or "roadef2022_2024-04-25_bpp" in args.data:
    download(
        "https://drive.google.com/file/d/1U2MefX8UeCWn0ohFCDpxiCNwRHkAPvFP/view?usp=drive_link",
        pathlib.Path("data") / "boxstacks")


if args.data is None or "irregular" in args.data:
    download(
            "https://drive.google.com/file/d/1aqZlTL1bm1AFs6LNhYGy8fH3Pp4MHFjh/view?usp=drive_link",
            pathlib.Path("data") / "irregular_raw")
    download(
            "https://drive.google.com/file/d/1Qjjp_PifGrSrZSbjAlZsYwWgTIo89kf1/view?usp=drive_link",
            pathlib.Path("data") / "irregular")

if args.data is None or "cgshop2024" in args.data:
    download(
            "https://drive.google.com/file/d/10isw3-gmA0C47Yih9D3HQmdeFiQD2RCw/view?usp=drive_link",
            pathlib.Path("data") / "irregular_raw")
    download(
            "https://drive.google.com/file/d/19zVUpEcxldp6mU6to1Ry1WUl68h71UIk/view?usp=drive_link",
            pathlib.Path("data") / "irregular")
