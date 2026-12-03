from pathlib import Path
from context_pack import IGNORE_DIRS, INCLUDE_EXTS, should_ignore

root = Path(".").resolve()
files = []

for p in root.rglob("*"):
    if p.is_file() and not should_ignore(p, root) and p.suffix.lower() in INCLUDE_EXTS:
        files.append((p.stat().st_size, p.relative_to(root)))

files.sort(reverse=True)
print("=== TOP 15 LARGEST TEXT FILES ===")
for size, rel in files[:15]:
    print(f"{size / 1024:8.1f} KB  {rel.as_posix()}")
