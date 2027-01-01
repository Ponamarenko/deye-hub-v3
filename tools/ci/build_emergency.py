#!/usr/bin/env python3
"""
Build emergency firmware for Deye Hub v3.
This script builds a minimal firmware that goes into the factory partition (2 MB).
It temporarily replaces main/main.cpp with main/main_emergency.cpp, builds,
and restores the original.
"""
import os
import shutil
import subprocess
import sys
import tempfile

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

def run_cmd(cmd, cwd=None, capture=True):
    """Run a command and return (success, output)."""
    print(f"Running: {cmd}")
    try:
        if capture:
            result = subprocess.run(cmd, shell=True, cwd=cwd, capture_output=True, text=True, timeout=600)
            output = result.stdout + result.stderr
            return result.returncode == 0, output
        else:
            result = subprocess.run(cmd, shell=True, cwd=cwd, timeout=600)
            return result.returncode == 0, ""
    except subprocess.TimeoutExpired:
        return False, "Command timed out"
    except Exception as e:
        return False, str(e)

def main():
    main_cpp = os.path.join(PROJECT_ROOT, "main", "main.cpp")
    main_emergency_cpp = os.path.join(PROJECT_ROOT, "main", "main_emergency.cpp")
    backup_cpp = os.path.join(PROJECT_ROOT, "main", "main.cpp.backup")

    if not os.path.exists(main_emergency_cpp):
        print(f"ERROR: {main_emergency_cpp} not found")
        return 1

    # Backup original main.cpp
    print("Backing up main/main.cpp...")
    shutil.copy2(main_cpp, backup_cpp)

    try:
        # Replace main.cpp with emergency version
        print("Replacing main/main.cpp with emergency version...")
        shutil.copy2(main_emergency_cpp, main_cpp)

        # Build emergency firmware
        print("Building emergency firmware...")
        success, output = run_cmd("idf.py set-target esp32s3 && idf.py build", cwd=PROJECT_ROOT)
        print(output)
        if not success:
            print("ERROR: Emergency firmware build failed")
            return 1

        # Copy emergency firmware binary
        emergency_bin = os.path.join(PROJECT_ROOT, "build", "deye_hub_v3.bin")
        emergency_bin_out = os.path.join(PROJECT_ROOT, "build", "deye_hub_v3_emergency.bin")
        if os.path.exists(emergency_bin):
            shutil.copy2(emergency_bin, emergency_bin_out)
            print(f"Emergency firmware saved to {emergency_bin_out}")
        else:
            print("ERROR: Emergency firmware binary not found")
            return 1

        # Also copy bootloader and partition table (same for both)
        bootloader_bin = os.path.join(PROJECT_ROOT, "build", "bootloader", "bootloader.bin")
        partition_bin = os.path.join(PROJECT_ROOT, "build", "partition_table", "partition-table.bin")

        for src, dst_name in [(bootloader_bin, "bootloader.bin"),
                               (partition_bin, "partition-table.bin")]:
            if os.path.exists(src):
                dst = os.path.join(PROJECT_ROOT, "build", dst_name)
                shutil.copy2(src, dst)
                print(f"Copied {dst_name}")

    finally:
        # Restore original main.cpp
        print("Restoring main/main.cpp...")
        shutil.copy2(backup_cpp, main_cpp)
        os.remove(backup_cpp)

    print("Emergency firmware build complete")
    return 0

if __name__ == "__main__":
    sys.exit(main())