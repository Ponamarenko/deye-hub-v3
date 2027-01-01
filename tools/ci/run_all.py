#!/usr/bin/env python3
"""
Run all CI checks.
"""

import subprocess
import sys
from pathlib import Path

def run_check(check_name, check_script):
    """Run a single check and return result."""
    print(f"\n🔍 Running {check_name}...")
    try:
        result = subprocess.run([check_script], capture_output=True, text=True)
        return result.returncode == 0, result.stdout, result.stderr
    except Exception as e:
        return False, "", str(e)

def main():
    ci_dir = Path(__file__).parent
    project_root = ci_dir.parent.parent
    
    print("🚀 Starting Deye Hub v3 CI checks...")
    print("=" * 50)
    
    # Define checks to run
    checks = [
        ("Structure Check", str(ci_dir / "check_structure.py")),
        ("Secrets Check", str(ci_dir / "check_secrets.py")),
        ("Version Check", str(ci_dir / "check_version.py")),
        ("Rakes R1-R22 Check", str(ci_dir / "check_rakes.py")),
        ("Portal API Contract", str(ci_dir / "test_portal_api.py")),
    ]
    
    failed_checks = []
    
    for check_name, check_script in checks:
        success, stdout, stderr = run_check(check_name, check_script)
        
        if success:
            print(f"✅ {check_name} passed")
        else:
            print(f"❌ {check_name} failed")
            if stdout:
                print(f"   Output: {stdout}")
            if stderr:
                print(f"   Error: {stderr}")
            failed_checks.append(check_name)
    
    print("\n" + "=" * 50)
    
    if failed_checks:
        print(f"❌ {len(failed_checks)} checks failed:")
        for check in failed_checks:
            print(f"   - {check}")
        return 1
    else:
        print("✅ All CI checks passed!")
        return 0

if __name__ == '__main__':
    sys.exit(main())