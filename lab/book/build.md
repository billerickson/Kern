# Build and boot a Kern development image

**Use a spare, unlocked ESP32-P4 that has never held secrets.** Keep real recovery words, wallet backups and funded keys away from this experiment. Save a verified recovery image for the board before you start. Firmware writes can replace the bootloader and application, and existing storage may survive a reflash. Skip PIN provisioning and Secure Boot setup. [Kern's PIN provisioning](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/main/core/nvs_secure.h#L25-L34) can permanently program an eFuse and erase settings.

This procedure follows [Kern at 11743e4](https://github.com/odudex/Kern/tree/11743e414d84c2b9cfa39f5a490d62d5bfd89b14). The upstream revision establishes a baseline. The development build below uses [the lab source](https://github.com/billerickson/Kern/tree/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7). The instructions alone establish neither a hardware boot nor a successful signature.

## Download the experimental build

[Release 0.2](https://github.com/billerickson/Kern/releases/tag/shrincs-lab-0.2) targets **Waveshare 4.3, wave_43, ESP32-P4 revision 0.1 through 1.99 only**. This includes revision 1.3. Hardware boot is open in [issue 5](https://github.com/billerickson/Kern/issues/5). The 4B has a different panel. The v3 image is incompatible. A firmware update can leave data behind.

Look for **Lab 0.2 / U1** on the experiment screen. The base app version still reads 0.0.23. [Lab 0.1 used an older signing rule](identity.html) and is retained for regression only. Avoid mixing the identically named archives.

Download the [ZIP](https://github.com/billerickson/Kern/releases/download/shrincs-lab-0.2/kern-shrincs-wave_43-pre-v3.zip) into an empty directory. In Bash, verify before extraction. Stop if either check fails. Use a separate working directory for the optional source build.

```bash
set -e
echo 'ccaa565eb8be50ca0a7b9d793c21a7e2a6e9087f407729792b5e47928dca6feb  kern-shrincs-wave_43-pre-v3.zip' | sha256sum -c -
python3 -m zipfile -e kern-shrincs-wave_43-pre-v3.zip lab-image
cd lab-image
sha256sum -c SHA256SUMS
```

The app SHA-256 is `96de401925e44c20bee753e1b53079a85a036325089a657bd03ecf72e5d6dde8`. The 2,101,248-byte signed application uses one block signed with a development key. Espressif image and signature checks passed locally. This does not confer upstream trust. The reported image size before padding grew from 2,042,304 to 2,067,856 bytes. Both signed images occupy the same space after padding.

## Identify the board and silicon separately

Match the printed product name against [Kern's hardware list](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/README.md#L26-L46). Attach a supported OV5647 or SC2336 MIPI CSI camera while powered off. Two boards with the same resolution can require different power and touch drivers.

| Product | Base target | Display in pixels |
| --- | --- | --- |
| Waveshare Touch-LCD-4B | `wave_4b` | 720 × 720 |
| Waveshare Touch-LCD-3.5 | `wave_35` | 320 × 480 |
| Waveshare Touch-LCD-4.3 | `wave_43` | 480 × 800 |
| Waveshare Touch-LCD-5 | `wave_5` | 720 × 1280 |
| Waveshare Touch-LCD-7B | `wave_7b` | 1024 × 600 |
| Elecrow CrowPanel Advanced 7 or 10.1 inch | `crowpanel` | 1024 × 600 |
| Waveshare P4-Pico with 5-DSI-TOUCH-A | `p4_pico` | 720 × 1280 |

Connect only the test board by USB data cable. Use its programming port and replace the example serial path below. The [flash-id command](https://docs.espressif.com/projects/esptool/en/latest/esp32p4/esptool/basic-commands.html#read-spi-flash-id-flash-id) opens the device and may reset it without writing firmware.

```bash
python3 -m venv .venv-flash
source .venv-flash/bin/activate
python -m pip install 'esptool>=5,<6'
PORT=/dev/ttyACM0
esptool --chip esp32p4 --port "$PORT" flash-id
```

Read the silicon revision from the connection banner. Verify the expected flash capacity for your board. The 16 MB layout can fit a 32 MB device. Run `esptool --chip esp32p4 --port "$PORT" get-security-info` and stop if flash encryption, Secure Boot or download restrictions are enabled or uncertain. Stop on a model, flash size or revision mismatch.

- Revisions v0.1 through v1.99 use the base target. Kern's [default minimum of 1](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/sdkconfig.defaults#L40-L41) means v0.1, which excludes v0.0.
- Revisions v3.0 through v3.99 require the [revision overlay](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/sdkconfig.rev3). Append `_v3`, for example `wave_5_v3`.
- [ESP-IDF's target definitions](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_hw_support/port/esp32p4/Kconfig.hw_support#L1-L75) specify both ranges. Stop if the reported revision falls outside them.

## Optional source build

Skip to the [inspection step](#inspect-the-files-before-writing) if you downloaded the checked ZIP.

```bash
git clone https://github.com/billerickson/Kern.git kern-lab
cd kern-lab
git switch --detach d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7
```

From the fork's repository root, record the selected commit, initialize [the pinned submodules](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/.gitmodules), and set the exact board name. This example adapts the [upstream CI build](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/.github/workflows/test-all-builds.yml#L10-L39) for a Linux host with [Docker](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32p4/api-guides/tools/idf-docker-image.html). Use a new checkout when changing toolchain or overlay settings to avoid stale configuration. The build container has no USB access.

```bash
(
  set -eu
  git rev-parse HEAD
  git submodule update --init --recursive
  git submodule status --recursive
  board=wave_43
  defaults="sdkconfig.defaults;sdkconfig.defaults.${board%_v3}"
  if [[ "$board" == *_v3 ]]; then
    defaults="$defaults;sdkconfig.rev3"
  fi
  image=espressif/idf:v6.1.1@sha256:2b4f966c37eaedc19542b0637a5f850b2eff9478d8e858192aa0073d92c2dc91
  docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp \
    -v "$PWD:/work" -w /work "$image" \
    idf.py -B "build_$board" -D "SDKCONFIG=build_$board/sdkconfig" \
    -D "SDKCONFIG_DEFAULTS=$defaults" -D KERN_SHRINCS_LAB=ON build size
  cd "build_$board"
  grep -E '^CONFIG_(KERN_BOARD_.*=y|ESP32P4_REV_(MIN|MAX)_FULL=)' sdkconfig
  sha256sum bootloader/bootloader.bin partition_table/partition-table.bin \
    ota_data_initial.bin kern.bin flash_args
)
```

The [first configure step](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/CMakeLists.txt#L10-L26) generates a private development key in `dev_signing_key.pem`. Keep that file local. Fresh clones produce different signatures. Use the signed `kern.bin` even on a development board because [the running image must have a signature block](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/sdkconfig.defaults#L19-L32). An official release and this development image use different update keys. Plan to switch between them by USB.

## Inspect the files before writing

Enter the chosen build directory, for example `cd build_wave_43`. For a published development bundle, verify its digest against the release record before extracting, then enter the directory containing `flash_args`. This lab bundle retains the build subdirectories. The upstream [CI packaging step](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/.github/workflows/test-all-builds.yml#L40-L56) flattens paths. Keep the arguments and binaries from the same build together.

```bash
cat flash_args
esptool image-info kern.bin
```

Expect the bootloader at `0x2000`, partition table at `0x10000`, OTA metadata at `0x1e000` and signed app at `0x20000`. Each [application partition](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/partitions.csv#L1-L6) has 6 MiB. Stop if offsets, file paths or the image's revision bounds disagree. Never override a compatibility or flash protection warning.

The next command **writes firmware**. Use it only after the checks pass on an expendable board. Espressif supports [reading arguments from a file](https://docs.espressif.com/projects/esptool/en/latest/esp32p4/esptool/advanced-options.html#specifying-arguments-via-file).

```bash
esptool --chip esp32p4 --port "$PORT" --baud 460800 write-flash @flash_args
```

Wait for write verification. Disconnect data, power-cycle, and confirm that the display, touch, camera and experimental entry point work. Stop if the device asks for an existing PIN, shows unexpected wallet data or repeatedly resets. To return to stock, use the board-matched [verified upstream release and USB procedure](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/README.md#L249-L322). This restores software and cannot undo eFuse changes.

## Evidence to collect

1. **Host** — Run [the existing test suite](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/scripts/test.sh) and the experiment's positive and rejection tests. Use an isolated environment for [simulator runs](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/simulator/README.md#L7-L22). A screenshot alone leaves signing untested.
2. **Build** — Record source commit, submodule IDs, IDF digest, board, revision bounds, application size, remaining partition space and signed image SHA-256.
3. **Device** — Record boot result, review and cancel behavior, elapsed key generation and signing time, minimum free heap, worker stack margin, watchdog resets and export size. [Kern's worker API](https://github.com/odudex/Kern/blob/11743e414d84c2b9cfa39f5a490d62d5bfd89b14/main/utils/worker_task.h#L1-L41) offers a separate task for expensive cryptography. Join it before releasing input buffers.
4. **Network** — Verify the exported test transaction independently. Record node revision, acceptance result and, if broadcast, confirmation separately. Keep private material, device identifiers and unredacted logs out of public reports.
