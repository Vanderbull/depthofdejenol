#!/usr/bin/env python3
"""Generate a comprehensive QRC file with all game resources."""
import os
import sys

RESOURCES_DIR = "resources"
QRC_FILE = "resources.qrc"

def generate_qrc(base_dir, qrc_path):
    entries = []

    # Walk the resources directory
    for dirpath, dirnames, filenames in os.walk(base_dir):
        # Skip .git and other hidden dirs
        dirnames[:] = [d for d in dirnames if not d.startswith('.')]

        for fname in filenames:
            fpath = os.path.join(dirpath, fname)
            rel_path = os.path.relpath(fpath, base_dir)
            # Add resources/ prefix since QRC is at project root
            rel_path = os.path.join("resources", rel_path).replace(os.sep, '/')
            # Skip the QRC file itself if it's inside resources
            if rel_path == QRC_FILE:
                continue
            # Normalize path separators for Qt
            rel_path = rel_path.replace(os.sep, '/')
            entries.append(rel_path)

    # Sort for deterministic output
    entries.sort()

    # Build QRC content
    lines = []
    lines.append('<!DOCTYPE RCC>')
    lines.append('<RCC version="1.0">')
    lines.append('<qresource prefix="/">')

    for entry in entries:
        lines.append(f'    <file>{entry}</file>')

    lines.append('</qresource>')
    lines.append('</RCC>')

    qrc_content = '\n'.join(lines)

    # Write to file
    with open(qrc_path, 'w') as f:
        f.write(qrc_content)

    print(f"Generated {qrc_path} with {len(entries)} entries")
    print(f"Total size: {sum(os.path.getsize(os.path.join(dirpath, f)) for dirpath, _, filenames in os.walk(base_dir) for f in filenames)} bytes")

if __name__ == '__main__':
    generate_qrc(RESOURCES_DIR, QRC_FILE)
