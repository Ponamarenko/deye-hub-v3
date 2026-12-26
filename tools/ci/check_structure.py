#!/usr/bin/env python3
"""
Check project structure compliance.
"""

import os
from pathlib import Path

def check_structure(root_dir):
    """Check if required directories and files exist."""
    required = {
        'files': [
            'README.md',
            'LICENSE', 
            'AGENTS.md',
            'version.txt',
            'CMakeLists.txt',
            'sdkconfig.defaults',
            'partitions.csv'
        ],
        'dirs': [
            'main',
            'components',
            'components/deye_core',
            'components/deye_hal', 
            'components/deye_services',
            'registers',
            'sim',
            'tests/host',
            'tools/ci',
            'docs'
        ]
    }
    
    issues = []
    
    # Check required files
    for file_path in required['files']:
        full_path = Path(root_dir) / file_path
        if not full_path.exists():
            issues.append(f"Missing file: {file_path}")
    
    # Check required directories
    for dir_path in required['dirs']:
        full_path = Path(root_dir) / dir_path
        if not full_path.exists() or not full_path.is_dir():
            issues.append(f"Missing directory: {dir_path}")
    
    # Check for forbidden files/directories
    forbidden = [
        'firmware',
        'old', 
        'ESP-IDF',
        '.github/workflows'  # Should exist but be empty for now
    ]
    
    for forbidden_path in forbidden:
        full_path = Path(root_dir) / forbidden_path
        if full_path.exists():
            issues.append(f"Forbidden path exists: {forbidden_path}")
    
    return issues

def main():
    root_dir = Path(__file__).parent.parent.parent
    
    print("🏗️  Checking project structure...")
    issues = check_structure(root_dir)
    
    if issues:
        print("❌ Structure issues found:")
        for issue in issues:
            print(f"  🚨 {issue}")
        print(f"\n📋 Total issues: {len(issues)}")
        return 1
    else:
        print("✅ Project structure is correct")
        return 0

if __name__ == '__main__':
    exit(main())