#!/usr/bin/env python3
"""
Check version.txt consistency.
"""

import re
from pathlib import Path

def validate_version(version_str):
    """Validate version format according to project rules."""
    # Pattern: v3.<minor>.<patch>[-<stage>.<N>]
    pattern = r'^v3\.\d+\.\d+(?:-dev\.\d+|-rc\.\d+)?$'
    
    if not re.match(pattern, version_str):
        return False, f"Version '{version_str}' doesn't match pattern {pattern}"
    
    # Check stage format
    if '-dev.' in version_str or '-rc.' in version_str:
        if version_str.count('.') < 3:
            return False, f"Development version '{version_str}' invalid format"
    
    return True, "Valid"

def main():
    version_file = Path(__file__).parent.parent.parent / 'version.txt'
    
    print("📝 Checking version.txt...")
    
    if not version_file.exists():
        print("❌ version.txt not found")
        return 1
    
    try:
        with open(version_file, 'r') as f:
            version = f.read().strip()
        
        if not version:
            print("❌ version.txt is empty")
            return 1
        
        is_valid, message = validate_version(version)
        
        if is_valid:
            print(f"✅ Version is valid: {version}")
            return 0
        else:
            print(f"❌ Version validation failed: {message}")
            return 1
            
    except Exception as e:
        print(f"❌ Error reading version.txt: {e}")
        return 1

if __name__ == '__main__':
    exit(main())