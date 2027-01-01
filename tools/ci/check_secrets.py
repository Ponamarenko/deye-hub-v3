#!/usr/bin/env python3
"""
Check for secrets, serial numbers, IP addresses, MAC addresses in code.
"""

import os
import re
import sys
from pathlib import Path

def find_secrets(root_dir):
    """Find potential secrets in the codebase."""
    issues = []
    
    # Patterns to check for
    patterns = {
        'serial_numbers': r'\b[0-9]{10}\b',
        'ip_addresses': r'\b192\.168\.\d{1,3}\.\d{1,3}\b',
        'mac_addresses': r'([0-9A-F]{2}:){5}[0-9A-F]{2}',
        'potential_secrets': r'\b(sk-|pk-|token-|secret-|key-)[a-zA-Z0-9+/]{20,}\b',
    }
    
    # Files to check (exclude binary and generated files)
    exclude_dirs = {'.git', 'build', 'node_modules', '__pycache__', 'managed_components', 'release', 'usb_recovery'}
    exclude_extensions = {'.bin', '.elf', '.map', '.png', '.jpg', '.pdf', '.zip', '.gz'}
    
    for root, dirs, files in os.walk(root_dir):
        # Remove excluded directories
        dirs[:] = [d for d in dirs if d not in exclude_dirs]
        
        for file in files:
            if any(file.endswith(ext) for ext in exclude_extensions):
                continue
            # selftest.py constructs synthetic fixtures at runtime; no raw literals
            if file in ('selftest.py', 'check_rakes.py'):
                continue
            file_path = Path(root) / file
            # Bad fixtures intentionally contain suspicious literals to prove R3/R4.
            rel = str(file_path).replace('\\', '/')
            if '/tools/ci/fixtures/bad/' in rel:
                continue
            # AGENTS.md, RELEASE_REQUIREMENTS_v3.md and release.yml document the AP
            # setup IP 192.168.4.1 (AP-IP) and the owner-approved D10 password;
            # these are intentional and live in owner docs/CI, not in code.
            # generate_flash_ru.py and FLASH_RU.md also contain 192.168.4.1 as the AP IP.
            if rel.endswith(('AGENTS.md', 'RELEASE_REQUIREMENTS_v3.md',
                             'tools/ci/check_secrets.py', 'docs/PROJECT_HANDOFF.md',
                             '.github/workflows/release.yml',
                             'generate_flash_ru.py', 'release/FLASH_RU.md')):
                continue
            try:
                with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                    content = f.read()

                # Ported 1.7.5 portal: generic IP examples in HTML input
                # placeholders (192.168.1.50 / 192.168.1.1), not owner data.
                if rel.endswith('components/deye_web/data/www/index.html'):
                    content = re.sub(r'placeholder="192\.168\.\d{1,3}\.\d{1,3}"',
                                     'placeholder=""', content)

                for category, pattern in patterns.items():
                    matches = re.findall(pattern, content, re.IGNORECASE)
                    if matches:
                        issues.append({
                            'file': str(file_path),
                            'category': category,
                            'matches': matches,
                            'line': None  # Would need line-by-line parsing for exact lines
                        })
                        
            except Exception as e:
                issues.append({
                    'file': str(file_path),
                    'category': 'read_error',
                    'matches': [str(e)],
                    'line': None
                })
    
    return issues

def main():
    root_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).parent.parent.parent
    
    print("🔍 Checking for secrets in codebase...")
    issues = find_secrets(root_dir)
    
    if issues:
        print("❌ Found potential secrets:")
        for issue in issues:
            print(f"  📁 {issue['file']}")
            print(f"     🏷️  {issue['category']}: {len(issue['matches'])} matches")
            if issue['matches']:
                print(f"     📋 Examples: {issue['matches'][:3]}")
        print(f"\n🚨 Total issues: {len(issues)}")
        return 1
    else:
        print("✅ No secrets found")
        return 0

if __name__ == '__main__':
    sys.exit(main())