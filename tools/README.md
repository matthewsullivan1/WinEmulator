# Prepare a Windows x64 guest

`prepare_guest.py` imports the top-level DLLs from one Windows installation
image into `guest/windows/system32/`. Run it separately from CMake. Map-only
inspection does not need this step.

Use media you have permission to use. Check the [applicable Microsoft license
terms](https://www.microsoft.com/en-us/useterms) for your edition and use case
before extracting components. Keep ISOs and DLLs out of source control.

## Requirements

- Python 3.9 or later, with no third-party packages
- Full [7-Zip](https://www.7-zip.org/download.html) with UDF and WIM support.
  On Windows the script checks PATH and the default 7-Zip installation directory.
  On macOS use `brew install sevenzip`. To select a specific executable,
  pass `--seven-zip` followed by its full path.
- Free space for the ISO if downloading, the extracted installation image,
  and the DLLs. Allow roughly 15 GB for the complete workflow.

## Start with a local ISO

From the repository root in PowerShell, using your own ISO path, run

```powershell
python tools/prepare_guest.py --iso "$HOME\Downloads\win10.iso"
```

On macOS run

```sh
python3 tools/prepare_guest.py --iso ~/Downloads/win10.iso
```

The script prints the ISO SHA-256. To reproduce a guest on another machine,
use the same ISO, provide its previously verified digest with `--sha256`,
and use the same image index. The default index is 1. Edition numbering
can vary between ISOs. Select another with `--index 6`, for example.

## Download and extract

Get a fresh direct 64-bit link from [Microsoft's Windows 10 ISO page](https://www.microsoft.com/en-us/software-download/windows10ISO).
Links expire after 24 hours. If Windows shows the [Media Creation Tool](https://www.microsoft.com/en-us/software-download/windows10)
instead, save a local ISO with that tool and use `--iso`.

In PowerShell use a prompt to keep the temporary URL out of shell history.

```powershell
$url = Read-Host 'Paste the Microsoft ISO download link'
python tools/prepare_guest.py --url "$url"
```

Downloads default to Microsoft's published SHA-256 for the Windows 10 22H2
English (US) x64 direct ISO. For other languages or updated releases supply
`--sha256` with the matching hash from Microsoft. Local ISOs from the Media
Creation Tool can have different hashes. Without `--sha256`, local files
are trusted as supplied. The downloaded ISO is temporary.

## Output and limitations

The destination must **not exist**. Use `--output build/check/windows/system32`
to test alongside an existing guest. The script stages files beside the
destination, checks the core modules for AMD64, then publishes the directory.
It lowercases filenames so the same paths work on case-sensitive hosts.
The C++ guest filesystem must lowercase requested components too.

Supported media contain `sources/install.wim` or `sources/install.esd`.
The script skips SysWOW64, nested directories and non-DLL files. Some
compatibility DLLs inside x64 System32 have other architectures. The script
preserves those files. The PE loader still needs to check each image it loads.
