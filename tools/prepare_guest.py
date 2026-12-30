"""Populate an empty guest System32 from Windows installation media."""

import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
from urllib.parse import urlsplit
from urllib.request import HTTPRedirectHandler, build_opener
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_OUTPUT = ROOT / "guest/windows/system32"
# Microsoft Windows 10 22H2 English (US), 64-bit, direct ISO (not Media Creation Tool).
# https://www.microsoft.com/en-us/software-download/windows10ISO
ENGLISH_X64_SHA256 = "a6f470ca6d331eb353b815c043e327a347f594f37ff525f17764738fe812852e"
CORE_DLLS = ("ntdll.dll", "kernel32.dll", "kernelbase.dll", "apisetschema.dll")


def check_url(url):
    address = urlsplit(url)
    if address.scheme != "https" or address.netloc.lower() not in {
        "software.download.prss.microsoft.com",
        "software-download.microsoft.com",
        "download.microsoft.com",
    }:
        raise ValueError("Expected a direct HTTPS download link from Microsoft.")


class MicrosoftRedirects(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        check_url(newurl)
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def download(url, path):
    check_url(url)
    print("Downloading Windows ISO from Microsoft...", flush=True)
    with build_opener(MicrosoftRedirects()).open(url, timeout=90) as response:
        if response.headers.get_content_type() == "text/html":
            raise ValueError("Received a web page. Get a fresh direct ISO link.")
        with path.open("xb") as dest:
            shutil.copyfileobj(response, dest, 1024 * 1024)


def verify_iso(path, expected):
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    print(f"ISO SHA-256: {digest.hexdigest()}", flush=True)
    if expected and digest.hexdigest() != expected.lower():
        raise ValueError("ISO SHA-256 mismatch. Check the edition, language and source.")


def extract(seven_zip, archive, directory, *patterns):
    # Flatten only the requested files. Match Windows names case-insensitively on macOS.
    subprocess.run(
        [seven_zip, "e", "-r-", "-ssc-", "-bd", "-bso0", "-aos",
         f"-o{directory}", str(archive), *patterns],
        stdin=subprocess.DEVNULL, check=True,
    )


def stage_dlls(raw, staged):
    staged.mkdir()
    count = 0
    for source in raw.iterdir():
        name = source.name.lower()
        if not name.endswith(".dll"):
            continue
        if source.is_symlink() or not source.is_file() or not name.isascii():
            raise ValueError(f"Unexpected System32 entry: {source.name}")
        target = staged / name
        if target.exists():
            raise ValueError(f"Duplicate normalized DLL name: {name}")
        source.rename(target)
        count += 1

    # Some compatibility DLLs in x64 System32 are x86. Check the core modules only.
    for name in CORE_DLLS:
        if not (staged / name).is_file():
            raise ValueError(f"Missing {name}. Check the image index and 7-Zip version.")
        with (staged / name).open("rb") as dll:
            dll.seek(0x3C)
            dll.seek(int.from_bytes(dll.read(4), "little"))
            if dll.read(6) != b"PE\0\0\x64\x86":
                raise ValueError(f"{name} is not an AMD64 PE. Use x64 installation media.")
    return count


def prepare(args):
    output = args.output.absolute()
    if output.exists() or output.is_symlink():
        raise ValueError(f"{output} already exists. Use --output with a new directory.")
    seven_zip = args.seven_zip or shutil.which("7zz") or shutil.which("7z")
    if not seven_zip and os.name == "nt":
        seven_zip = Path(os.environ["ProgramFiles"]) / "7-Zip/7z.exe"
    if not seven_zip or not Path(seven_zip).is_file():
        raise ValueError("Install full 7-Zip or pass --seven-zip with its executable path.")

    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent, prefix=".prepare-") as temp:
        work = Path(temp)
        iso = args.iso
        if args.url:
            iso = work / "windows.iso"
            download(args.url, iso)
        verify_iso(iso, args.sha256 or (ENGLISH_X64_SHA256 if args.url else None))

        print("Extracting the Windows installation image...", flush=True)
        extract(seven_zip, iso.absolute(), work, "sources/install.wim", "sources/install.esd")
        images = [p for p in work.iterdir() if p.name.lower() in ("install.wim", "install.esd")]
        if len(images) != 1:
            raise ValueError("Expected sources/install.wim or install.esd in the ISO.")

        print(f"Extracting image {args.index} System32 DLLs...", flush=True)
        raw = work / "raw"
        patterns = [f"{args.index}/Windows/System32/*.dll"]
        if args.index == 1:
            # 7-Zip omits the index directory for some single-image WIMs.
            patterns.append("Windows/System32/*.dll")
        extract(seven_zip, images[0], raw, *patterns, "[1].xml")
        metadata = raw / "[1].xml"
        if metadata.exists():
            image = ET.parse(metadata).find(f"IMAGE[@INDEX='{args.index}']")
            if image is None:
                raise ValueError(f"Image index {args.index} does not exist.")
            print("Edition:", image.findtext("NAME"))

        staged = work / "system32"
        count = stage_dlls(raw, staged)
        staged.rename(output)
        print(f"Prepared {count} lowercase DLLs in {output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--iso", type=Path, help="Trusted local Windows x64 ISO")
    source.add_argument("--url", help="Fresh Microsoft direct ISO URL (defaults to English US 22H2 x64 hash)")
    parser.add_argument("--sha256", help="Expected ISO SHA-256 from a trusted source")
    parser.add_argument("--index", type=int, default=1, help="Windows image index (default 1)")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT, help="New System32 directory")
    parser.add_argument("--seven-zip", type=Path, help="Path to 7z.exe or 7zz")
    args = parser.parse_args()
    if args.index < 1:
        parser.error("--index must be at least 1")
    if args.sha256 is not None and not re.fullmatch("[0-9a-fA-F]{64}", args.sha256):
        parser.error("--sha256 requires 64 hexadecimal digits")
    try:
        prepare(args)
    except (OSError, ValueError, ET.ParseError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Error: {error}\n")


if __name__ == "__main__":
    main()
