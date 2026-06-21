"""
PlatformIO post-build script: auto-merge all flash images into firmware_merged.bin
Adapted for ESP32-WROOM-32E from Massmore boilerplate.
Add to platformio.ini:  extra_scripts = post:scripts/post_build_merge.py
"""
import os
import subprocess
import sys

Import("env")


def after_build(source, target, env):
    build_dir = env.subst("$BUILD_DIR")

    bootloader = os.path.join(build_dir, "bootloader.bin")
    partitions = os.path.join(build_dir, "partitions.bin")
    firmware = os.path.join(build_dir, "firmware.bin")
    output = os.path.join(build_dir, "firmware_merged.bin")

    # boot_app0.bin location
    framework_dir = env.PioPlatform().get_package_dir("framework-arduinoespressif32")
    boot_app0 = os.path.join(framework_dir, "tools", "partitions", "boot_app0.bin")

    # ESP32-WROOM-32E flash layout (bootloader at 0x1000, not 0x0 like S3)
    flash_images = [
        (0x1000, bootloader),
        (0x8000, partitions),
        (0xE000, boot_app0),
        (0x10000, firmware),
    ]

    for offset, path in flash_images:
        if not os.path.isfile(path):
            print(f"[MERGE] WARNING: Missing {path}, skipping merge")
            return

    esptool_path = os.path.join(
        env.PioPlatform().get_package_dir("tool-esptoolpy") or "", "esptool.py"
    )

    flash_mode = "dio"
    flash_size = env.BoardConfig().get("build.flash_size", "4MB")

    cmd = [
        env.subst("$PYTHONEXE"), esptool_path,
        "--chip", "esp32",
        "merge_bin", "--output", output,
        "--flash_mode", flash_mode,
        "--flash_size", flash_size,
        "--flash_freq", "40m",
    ]
    for offset, path in flash_images:
        cmd.extend([f"0x{offset:X}", path])

    print("[MERGE] Creating merged firmware...")
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode == 0:
        size = os.path.getsize(output)
        print(f"[MERGE] firmware_merged.bin ({size:,} bytes)")
        print(f"[MERGE] Flash: esptool.py --chip esp32 write_flash 0x0 {output}")
    else:
        print(f"[MERGE] ERROR: {result.stderr}")


env.AddPostAction("$BUILD_DIR/firmware.bin", after_build)
