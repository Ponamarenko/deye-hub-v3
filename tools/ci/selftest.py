#!/usr/bin/env python3
"""
Test the CI tools themselves to ensure they work correctly.
"""

import subprocess
import sys
import tempfile
from pathlib import Path

def create_test_project(temp_dir):
    """Create a minimal test project structure."""
    # Create required files
    (temp_dir / "version.txt").write_text("v3.0.0-dev.0")
    (temp_dir / "README.md").write_text("# Test Project")
    (temp_dir / "LICENSE").write_text("MIT License")
    (temp_dir / "CMakeLists.txt").write_text("cmake_minimum_required(VERSION 3.16)")
    (temp_dir / "AGENTS.md").write_text("# Test Project Rules")
    (temp_dir / "sdkconfig.defaults").write_text("CONFIG_IDF_TARGET=esp32s3")
    (temp_dir / "partitions.csv").write_text("# Test partitions")
    
    # Create required directories
    for dir_name in ["main", "components", "components/deye_core", "components/deye_hal",
                     "components/deye_services", "registers", "sim", "tests/host", "tools/ci", "docs"]:
        (temp_dir / dir_name).mkdir(parents=True, exist_ok=True)
    
    # Create a file with potential secrets (should be detected).
    # The suspicious literals are assembled so this selftest source does not
    # contain the raw patterns that check_secrets.py looks for.
    serial = "12345" + "67890"
    ip = "192.168" + ".1.100"
    (temp_dir / "test_file.cpp").write_text(
        '#include <iostream>\n'
        '// synthetic fixture for secret scanner\n'
        f'uint32_t serial = {serial};\n'
        f'const char* ip = "{ip}";\n'
        'int main() { return 0; }\n'
    )

def test_check_secrets():
    """Test the secrets check tool."""
    print("🔍 Testing check_secrets.py...")
    
    with tempfile.TemporaryDirectory() as temp_dir:
        temp_path = Path(temp_dir)
        create_test_project(temp_path)
        
        # Run the check
        result = subprocess.run([
            sys.executable, 
            str(Path(__file__).parent / "check_secrets.py"),
            str(temp_path)
        ], capture_output=True, text=True)
        
        if result.returncode == 0:
            print("❌ check_secrets.py should have found secrets but didn't")
            return False
        
        if "serial_numbers" in result.stdout or "ip_addresses" in result.stdout:
            print("✅ check_secrets.py correctly detected secrets")
            return True
        else:
            print(f"❌ check_secrets.py output: {result.stdout}")
            return False

def test_check_structure():
    """Test the structure check tool."""
    print("🔍 Testing check_structure.py...")
    
    with tempfile.TemporaryDirectory() as temp_dir:
        temp_path = Path(temp_dir)
        create_test_project(temp_path)
        
        # Run the check
        result = subprocess.run([
            sys.executable,
            str(Path(__file__).parent / "check_structure.py"),
            str(temp_path)
        ], capture_output=True, text=True)
        
        if result.returncode == 0:
            print("✅ check_structure.py correctly validated structure")
            return True
        else:
            print(f"❌ check_structure.py failed: {result.stdout}")
            return False

def test_check_version():
    """Test the version check tool."""
    print("🔍 Testing check_version.py...")
    
    with tempfile.TemporaryDirectory() as temp_dir:
        temp_path = Path(temp_dir)
        
        # Test valid version
        (temp_path / "version.txt").write_text("v3.0.0-dev.1")
        
        result = subprocess.run([
            sys.executable,
            str(Path(__file__).parent / "check_version.py"),
            str(temp_path)
        ], capture_output=True, text=True)
        
        if result.returncode == 0:
            print("✅ check_version.py correctly validated version")
            return True
        else:
            print(f"❌ check_version.py failed: {result.stdout}")
            return False

def test_check_rakes_selftest():
    """Test the R1-R22 checker bad-fixture selftest."""
    print("🔍 Testing check_rakes.py --selftest...")
    result = subprocess.run([
        sys.executable,
        str(Path(__file__).parent / "check_rakes.py"),
        "--selftest",
    ], capture_output=True, text=True)
    if result.returncode == 0 and "SELFTEST OK" in result.stdout:
        print("✅ check_rakes.py selftest passed")
        return True
    print(f"❌ check_rakes.py selftest failed: {result.stdout}\n{result.stderr}")
    return False


def main():
    print("🧪 Testing CI tools...")
    print("=" * 40)
    
    tests = [
        ("Secrets Check", test_check_secrets),
        ("Structure Check", test_check_structure),
        ("Version Check", test_check_version),
        ("Rakes Selftest", test_check_rakes_selftest),
    ]
    
    passed = 0
    total = len(tests)
    
    for test_name, test_func in tests:
        try:
            if test_func():
                passed += 1
            else:
                print(f"❌ {test_name} failed")
        except Exception as e:
            print(f"❌ {test_name} crashed: {e}")
    
    print("\n" + "=" * 40)
    print(f"📊 Results: {passed}/{total} tests passed")
    
    if passed == total:
        print("✅ All CI tools are working correctly!")
        return 0
    else:
        print("❌ Some CI tools have issues")
        return 1

if __name__ == '__main__':
    sys.exit(main())
