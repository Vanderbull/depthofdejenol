import argparse
from pathlib import Path

# Folders to skip completely
IGNORE_DIRS = {
    ".git", ".svn", ".hg",
    "__pycache__", ".pytest_cache", ".mypy_cache", ".ruff_cache",
    "node_modules", "venv", ".venv", "env",
    "graphify-out",                 # Generated graph & AST cache
    ".godot", ".import",           # Godot
    "Library", "Temp", "Obj", "Logs", "UserSettings",  # Unity
    "Binaries", "Intermediate", "Saved", "DerivedDataCache",  # Unreal
    "build", "dist", "target", "out", ".idea", ".vscode"
}

# Specific repo-relative or filename targets to exclude from packing
IGNORE_FILES = {
    "game_context.txt",
    "test/selftest.cpp",
}

# Text/code file extensions whose contents should be included
INCLUDE_EXTS = {
    # General programming
    ".py", ".cs", ".cpp", ".c", ".h", ".hpp", ".rs", ".go", ".java", ".kt",
    ".js", ".ts", ".jsx", ".tsx", ".lua", ".rb", ".swift",
    # Game engine text scenes / resources / shaders
    ".gd", ".tscn", ".tres", ".gdshader",
    ".shader", ".hlsl", ".glsl", ".wgsl", ".cginc",
    ".unity", ".prefab", ".mat", ".asmdef",
    # Data, config & docs
    ".json", ".yaml", ".yml", ".toml", ".xml", ".ini", ".cfg", ".csv",
    ".md", ".txt", ".env.example"
}

# Specific filenames without extensions to always include
INCLUDE_NAMES = {"Makefile", "Dockerfile", "CMakeLists.txt"}

# Skip individual files larger than this
MAX_FILE_BYTES = 250_000  # 250 KB

# Default max characters per output chunk (~625k tokens, safely under 1M limit)
DEFAULT_MAX_CHUNK_CHARS = 2_500_000


def should_ignore(path: Path, root: Path) -> bool:
    rel_parts = path.relative_to(root).parts
    return any(part in IGNORE_DIRS or part.startswith(".") for part in rel_parts[:-1])


def is_excluded_file(path: Path, root: Path, base_stem: str) -> bool:
    rel_posix = path.relative_to(root).as_posix()
    if path.name in IGNORE_FILES or rel_posix in IGNORE_FILES:
        return True
    # Exclude previously generated context pack files (single or multi-part)
    if path.name == f"{base_stem}.txt" or (
        path.name.startswith(f"{base_stem}_part") and path.suffix == ".txt"
    ):
        return True
    return False


def build_split_context_packs(
    project_root: Path,
    output_base: Path,
    max_chunk_chars: int = DEFAULT_MAX_CHUNK_CHARS,
) -> list[Path]:
    project_root = project_root.resolve()
    base_stem = output_base.stem
    tree_lines: list[str] = []
    file_blocks: list[str] = []
    included_count = 0
    skipped_large: list[str] = []

    for path in sorted(project_root.rglob("*")):
        if not path.is_file() or should_ignore(path, project_root):
            continue
        if is_excluded_file(path, project_root, base_stem):
            continue

        rel_path = path.relative_to(project_root)
        tree_lines.append(rel_path.as_posix())

        ext = path.suffix.lower()
        if ext in INCLUDE_EXTS or path.name in INCLUDE_NAMES:
            size = path.stat().st_size
            if size > MAX_FILE_BYTES:
                skipped_large.append(f"{rel_path.as_posix()} ({size // 1024} KB)")
                continue

            try:
                content = path.read_text(encoding="utf-8")
            except UnicodeDecodeError:
                continue

            included_count += 1
            file_blocks.append(
                f"=== FILE: {rel_path.as_posix()} ===\n{content.rstrip()}\n"
            )

    tree_section = "=== PROJECT FILE TREE ===\n" + "\n".join(tree_lines)

    # Split file_blocks into chunks under max_chunk_chars (never splitting mid-file)
    chunks: list[list[str]] = []
    current_chunk: list[str] = []
    # Reserve space in part 1 for the project file tree
    current_size = len(tree_section) + 1000

    for block in file_blocks:
        block_len = len(block) + 2
        if current_chunk and (current_size + block_len > max_chunk_chars):
            chunks.append(current_chunk)
            current_chunk = [block]
            current_size = block_len + 500
        else:
            current_chunk.append(block)
            current_size += block_len

    if current_chunk or not chunks:
        chunks.append(current_chunk)

    total_parts = len(chunks)
    written_files: list[Path] = []
    output_base.parent.mkdir(parents=True, exist_ok=True)

    # Remove old part files if the part count shrank
    for old_file in output_base.parent.glob(f"{base_stem}_part*.txt"):
        old_file.unlink()

    for idx, blocks in enumerate(chunks, start=1):
        header_lines = [
            f"# GAME PROJECT CONTEXT PACK: {project_root.name} (PART {idx} OF {total_parts})",
            f"# Total included source/config files: {included_count}",
            f"# Files in this part: {len(blocks)}",
            f"# Total files in tree: {len(tree_lines)}",
        ]
        if skipped_large:
            header_lines.append(f"# Skipped oversized files: {', '.join(skipped_large)}")

        sections = ["\n".join(header_lines)]
        if idx == 1:
            sections.append(tree_section)
        sections.append("=== SOURCE & CONFIG FILES ===\n\n" + "\n".join(blocks))

        part_path = output_base.parent / f"{base_stem}_part{idx}.txt"
        part_text = "\n\n".join(sections)
        part_path.write_text(part_text, encoding="utf-8")
        written_files.append(part_path)

    return written_files


def main() -> None:
    parser = argparse.ArgumentParser(description="Bundle a game repo into chunked LLM context packs.")
    parser.add_argument("project_dir", nargs="?", default=".", help="Path to your game project folder")
    parser.add_argument("-o", "--output", default="game_context.txt", help="Base output filename (creates _part1.txt, _part2.txt, etc.)")
    parser.add_argument("--max-chars", type=int, default=DEFAULT_MAX_CHUNK_CHARS, help="Max chars per part (default: 2500000)")
    args = parser.parse_args()

    root = Path(args.project_dir)
    if not root.is_dir():
        raise SystemExit(f"Error: Directory not found -> {root}")

    out_base = Path(args.output)
    if not out_base.is_absolute():
        out_base = (root / out_base).resolve() if args.project_dir != "." else out_base.resolve()

    parts = build_split_context_packs(root, out_base, max_chunk_chars=args.max_chars)
    for part in parts:
        chars = part.stat().st_size
        print(f"Wrote {part.name}: {chars:,} chars (~{chars // 4:,} tokens)")


if __name__ == "__main__":
    main()
