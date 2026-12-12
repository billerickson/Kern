"""Package a checked wave_43 lab build, retaining relative ESP-IDF flash paths."""
import hashlib
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
build = root / "build_wave_43"
config = (build / "sdkconfig").read_text().splitlines()
paths = {
    "0x2000": "bootloader/bootloader.bin",
    "0x10000": "partition_table/partition-table.bin",
    "0x1e000": "ota_data_initial.bin",
    "0x20000": "kern.bin",
}
for required in ("CONFIG_KERN_BOARD_WAVE_43=y", "CONFIG_ESP32P4_REV_MIN_FULL=1",
                 "CONFIG_ESP32P4_REV_MAX_FULL=199"):
    if required not in config:
        raise SystemExit("unexpected configuration, missing " + required)
args = (build / "flash_args").read_text().splitlines()
if args != ["--flash-mode dio --flash-freq 80m --flash-size keep",
            *(f"{k} {v}" for k, v in paths.items())]:
    raise SystemExit("review the new flash layout")
files = {p: (build / p).read_bytes() for p in [*paths.values(), "flash_args"]}
if b"SHRINCSnet lab" not in files["kern.bin"] or len(files["kern.bin"]) > 0x600000:
    raise SystemExit("unexpected application")
files["LICENSE"] = (root / "LICENSE").read_bytes()
files["SHRINCS-NOTICE.txt"] = (root / "lab/crypto/NOTICE.txt").read_bytes()
files["READ-FIRST.txt"] = (
    "Unofficial disposable test build. No hardware boot verified. No real funds.\n"
    "Only Waveshare Touch LCD 4.3 with ESP32-P4 rev 0.1 to 1.99.\n"
    "Development bootloader. Never use on enrolled or protected hardware.\n"
    "Check hashes and read the guide before any writes. No erase or eFuses.\n"
    "https://billerickson.github.io/Kern/build.html\n"
).encode()
files["SHA256SUMS"] = "".join(f"{hashlib.sha256(b).hexdigest()}  {name}\n"
                               for name, b in files.items()).encode()
output = Path("kern-shrincs-wave_43-pre-v3.zip")
with ZipFile(output, "x", ZIP_DEFLATED) as z:
    for path, data in files.items():
        z.writestr(path, data)
print(hashlib.sha256(output.read_bytes()).hexdigest(), output)
