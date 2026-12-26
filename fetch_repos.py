from __future__ import annotations

import gzip
import json
import subprocess
from pathlib import Path


def apply_repo_patch(repo_path: Path, patch_path: Path) -> None:
    check = subprocess.run(
        ["git", "-C", repo_path, "apply", "--check", patch_path],
        capture_output=True,
    )
    if check.returncode == 0:
        subprocess.run(
            ["git", "-C", repo_path, "apply", patch_path],
            check=True,
        )
        print(f"applied {patch_path.name} to {repo_path}")
        return

    reverse_check = subprocess.run(
        ["git", "-C", repo_path, "apply", "--reverse", "--check", patch_path],
        capture_output=True,
    )
    if reverse_check.returncode == 0:
        print(f"{patch_path.name} is already applied to {repo_path}")
        return

    raise RuntimeError(f"cannot apply {patch_path} cleanly to {repo_path}")


def remove_repo_patch(repo_path: Path, patch_path: Path) -> None:
    command = ["git", "-C", repo_path, "apply", "--reverse"]
    if subprocess.run([*command, "--check", patch_path], capture_output=True).returncode == 0:
        subprocess.run([*command, patch_path], check=True)


def clone_or_update_repo(
    repo_url: str,
    repo_path: Path,
    ref: str,
    patch_path: Path | None = None,
) -> None:
    if not repo_path.exists():
        subprocess.run(["git", "clone", repo_url, repo_path], check=True)
    else:
        subprocess.run(
            ["git", "-C", repo_path, "fetch", "--tags"],
            check=True,
        )

    subprocess.run(["git", "-C", repo_path, "checkout", ref], check=True)
    if patch_path is not None:
        apply_repo_patch(repo_path, patch_path)


def compress_page(repo_path: Path, file_name: str) -> None:
    source = repo_path / file_name
    # Without the time: the same page always gives the same firmware.
    source.with_name(source.name + ".gz").write_bytes(gzip.compress(source.read_bytes(), 9, mtime=0))


def fetch_dependencies() -> None:
    script_dir = Path(__file__).resolve().parent
    with (script_dir / "repos.json").open(encoding="utf-8") as config_file:
        repos = json.load(config_file)

    for repo in repos:
        patch_path = repo.get("patch")
        page = repo.get("compressed_page")
        # A second patch, removed first: the other one is recognized only without it.
        if page and (script_dir / repo["path"]).exists():
            remove_repo_patch(script_dir / repo["path"], script_dir / page["patch"])
        clone_or_update_repo(
            repo["url"],
            script_dir / repo["path"],
            repo["ref"],
            script_dir / patch_path if patch_path else None,
        )
        if page:
            compress_page(script_dir / repo["path"], page["file"])
            apply_repo_patch(script_dir / repo["path"], script_dir / page["patch"])


if __name__ == "__main__":
    fetch_dependencies()
