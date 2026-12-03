import argparse
import os
from pathlib import Path
from google import genai
from google.genai import types
from pydantic import BaseModel


class FileEdit(BaseModel):
    path: str
    content: str
    reason: str


class GameDevPlan(BaseModel):
    ideas_and_summary: str
    edits: list[FileEdit]


def load_context_pack(context_file: Path) -> str:
    if not context_file.is_file():
        raise FileNotFoundError(f"Context pack not found: {context_file}")
    return context_file.read_text(encoding="utf-8", errors="replace")


def request_dev_plan(
    client: genai.Client,
    model: str,
    goal: str,
    context_text: str,
) -> GameDevPlan:
    prompt = f"""Development Goal:
{goal}

Project Context Pack:
{context_text}

Analyze the project context, suggest practical game development improvements aligned with the goal, and provide exact, complete file contents for any files that should be created or updated."""

    response = client.models.generate_content(
        model=model,
        contents=prompt,
        config=types.GenerateContentConfig(
            system_instruction=(
                "You are an experienced game programmer and designer. "
                "Give clear, actionable development ideas and return complete, "
                "valid file contents for requested edits."
            ),
            response_mime_type="application/json",
            response_schema=GameDevPlan,
        ),
    )

    if not response.text:
        raise RuntimeError("Model returned an empty response.")

    return GameDevPlan.model_validate_json(response.text)


def apply_plan(plan: GameDevPlan, project_root: Path, auto_apply: bool = False) -> None:
    project_root = project_root.resolve()

    print("\n=== IDEAS & SUMMARY ===")
    print(plan.ideas_and_summary)

    if not plan.edits:
        print("\nNo file edits proposed.")
        return

    print(f"\n=== PROPOSED EDITS ({len(plan.edits)}) ===")
    for idx, edit in enumerate(plan.edits, start=1):
        target = (project_root / edit.path).resolve()

        # Block path traversal outside the game repository root
        if project_root not in target.parents and target != project_root:
            print(f"[{idx}] Skipped unsafe path outside repo: {edit.path}")
            continue

        print(f"\n[{idx}] File: {edit.path}")
        print(f"    Reason: {edit.reason}")
        print(f"    Lines: {len(edit.content.splitlines())}")

        if not auto_apply:
            answer = input("    Apply this change? [y/N]: ").strip().lower()
            if answer != "y":
                print("    Skipped.")
                continue

        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(edit.content, encoding="utf-8")
        print(f"    Wrote {edit.path}")


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Use game_context.txt with Gemini to propose and apply game changes."
    )
    parser.add_argument(
        "--repo",
        default="/home/rickard/Documents/GitHub/depthofdejenol",
        help="Path to the game repository root",
    )
    parser.add_argument(
        "--context",
        default=None,
        help="Path to game_context.txt (defaults to <repo>/game_context.txt)",
    )
    parser.add_argument(
        "--model",
        default="gemini-4-neon",
        help="Gemini model ID (default: gemini-4-neon)",
    )
    parser.add_argument(
        "--goal",
        required=True,
        help="What you want to improve or add in the game",
    )
    parser.add_argument(
        "--auto-apply",
        action="store_true",
        help="Apply all proposed edits without interactive prompts",
    )
    args = parser.parse_args()

    api_key = os.environ.get("GEMINI_API_KEY")
    if not api_key:
        raise SystemExit("Error: Set GEMINI_API_KEY in your environment first.")

    repo_root = Path(args.repo).resolve()
    context_path = Path(args.context).resolve() if args.context else (repo_root / "game_context.txt")

    context_text = load_context_pack(context_path)
    print(f"Loaded {context_path} ({len(context_text):,} chars, ~{len(context_text) // 4:,} tokens)")

    with genai.Client(api_key=api_key) as client:
        plan = request_dev_plan(
            client=client,
            model=args.model,
            goal=args.goal,
            context_text=context_text,
        )

    apply_plan(plan, repo_root, auto_apply=args.auto_apply)


if __name__ == "__main__":
    main()
