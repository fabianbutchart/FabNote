#!/usr/bin/env python3
"""Run clang-tidy across FabNote C/C++ sources using a sanitized compilation database."""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile

IMPL_EXTENSIONS = frozenset({".c", ".cc", ".cpp", ".cxx"})
HEADER_EXTENSIONS = frozenset({".h", ".hh", ".hpp", ".hxx"})
CANDIDATE_BUILD_DIRS = (
    "build/linux-wayland",
    "build/linux-wayland-debug",
    "build/windows-arm64",
    "build",
    "cmake-build-debug",
)
STRIP_EXACT_FLAGS = frozenset({
    "-mno-direct-extern-access",
    "-fmodules-ts",
    "-fno-fat-lto-objects",
    "-fdeps-format=p1689r5",
})
STRIP_FLAG_PREFIXES = (
    "-fmodule-mapper=",
    "-fdeps-format=",
    "-fconcepts-diagnostics-depth=",
)
WINDOWS_LLVM_CLANG_TIDY = Path(r"C:\Program Files\LLVM\bin\clang-tidy.exe")


def find_repo_root() -> Path:
    """Return the repository root directory."""
    return Path(__file__).resolve().parent.parent


def resolve_build_dir(repo_root: Path, explicit_dir: str | None) -> Path:
    """Locate the CMake build directory containing compile_commands.json."""
    if explicit_dir is not None:
        candidate = Path(explicit_dir)
        if not candidate.is_absolute():
            cwd_candidate = (Path.cwd() / candidate).resolve()
            repo_candidate = (repo_root / candidate).resolve()
            candidate = cwd_candidate if cwd_candidate.exists() else repo_candidate
        else:
            candidate = candidate.resolve()
        db_path = candidate / "compile_commands.json"
        if not db_path.is_file():
            raise RuntimeError(
                f"Missing {db_path}. Configure CMake with CMAKE_EXPORT_COMPILE_COMMANDS=ON "
                "(e.g., `cmake --preset linux-wayland` or `cmake --preset windows-arm64`)."
            )
        return candidate

    best_dir: Path | None = None
    best_mtime = -1.0
    for rel in CANDIDATE_BUILD_DIRS:
        candidate = (repo_root / rel).resolve()
        db_path = candidate / "compile_commands.json"
        if db_path.is_file():
            mtime = db_path.stat().st_mtime
            if mtime > best_mtime:
                best_mtime = mtime
                best_dir = candidate

    if best_dir is None:
        raise RuntimeError(
            "Could not locate compile_commands.json in candidate build directories. "
            "Configure first (e.g., `cmake --preset linux-wayland` or "
            "`cmake --preset windows-arm64`) or pass `--build-dir <path>`."
        )
    return best_dir


def resolve_clang_tidy(explicit_tool: str | None) -> str:
    """Locate the clang-tidy executable."""
    if explicit_tool is not None:
        found = shutil.which(explicit_tool)
        if found:
            return found
        candidate = Path(explicit_tool)
        if candidate.is_file():
            return str(candidate)
        raise RuntimeError(f"clang-tidy executable not found: {explicit_tool}")

    found = shutil.which("clang-tidy")
    if found:
        return found
    if os.name == "nt" and WINDOWS_LLVM_CLANG_TIDY.is_file():
        return str(WINDOWS_LLVM_CLANG_TIDY)

    raise RuntimeError(
        "clang-tidy was not found on PATH. Install LLVM/clang-tidy or pass `--clang-tidy <path>`."
    )


def should_strip_flag(flag: str) -> bool:
    """Return True if a compiler flag is GCC-only and rejected by Clang."""
    return flag in STRIP_EXACT_FLAGS or flag.startswith(STRIP_FLAG_PREFIXES)


def needs_command_rewrite(command: str) -> bool:
    """Quickly check whether a command string contains any unsupported GCC flags."""
    return any(tok in command for tok in STRIP_EXACT_FLAGS) or any(
        prefix in command for prefix in STRIP_FLAG_PREFIXES
    )


def sanitize_entry(entry: dict) -> dict:
    """Strip GCC-only flags from a compile_commands.json entry."""
    updated = dict(entry)
    if "arguments" in updated and isinstance(updated["arguments"], list):
        updated["arguments"] = [
            arg for arg in updated["arguments"] if not should_strip_flag(arg)
        ]
    if "command" in updated and isinstance(updated["command"], str):
        cmd = updated["command"]
        if os.name == "nt":
            if needs_command_rewrite(cmd):
                parts = shlex.split(cmd, posix=False)
                filtered = [arg for arg in parts if not should_strip_flag(arg)]
                updated["command"] = subprocess.list2cmdline(filtered)
        else:
            parts = shlex.split(cmd, posix=True)
            filtered = [arg for arg in parts if not should_strip_flag(arg)]
            updated["command"] = shlex.join(filtered)
    return updated


def load_sanitized_entries(
    repo_root: Path, build_dir: Path
) -> list[tuple[Path, dict]]:
    """Filter and sanitize project translation units from compile_commands.json."""
    db_path = build_dir / "compile_commands.json"
    entries = json.loads(db_path.read_text(encoding="utf-8"))

    src_root = (repo_root / "src").resolve()
    tests_root = (repo_root / "tests").resolve()
    build_root = build_dir.resolve()

    by_file: dict[Path, dict] = {}
    for entry in entries:
        raw_file = entry.get("file")
        if not raw_file:
            continue
        file_path = Path(raw_file)
        if not file_path.is_absolute():
            directory = Path(entry.get("directory") or build_dir)
            file_path = directory / file_path
        resolved_file = file_path.resolve()

        if resolved_file.suffix.lower() not in IMPL_EXTENSIONS:
            continue
        if not (resolved_file.is_relative_to(src_root) or resolved_file.is_relative_to(tests_root)):
            continue
        if resolved_file.is_relative_to(build_root):
            continue

        if resolved_file not in by_file:
            sanitized = sanitize_entry(entry)
            sanitized["file"] = str(resolved_file)
            by_file[resolved_file] = sanitized

    if not by_file:
        raise RuntimeError(
            f"No project C/C++ translation units found in {db_path}."
        )

    return sorted(by_file.items(), key=lambda item: str(item[0]))


def find_header_dependents(header_path: Path, project_tus: list[Path]) -> list[Path]:
    """Find translation units whose source text includes the given header basename."""
    header_name = header_path.name
    matches: list[Path] = []
    for tu in project_tus:
        try:
            text = tu.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        for line in text.splitlines():
            stripped = line.lstrip()
            if stripped.startswith("#") and "include" in stripped[1:] and header_name in stripped:
                matches.append(tu)
                break
    return matches if matches else list(project_tus)


def resolve_targets(
    repo_root: Path, raw_paths: list[str], project_tus: list[Path]
) -> list[Path]:
    """Resolve CLI path filters into a sorted deduplicated list of translation units."""
    if not raw_paths:
        return list(project_tus)

    tu_set = set(project_tus)
    selected: set[Path] = set()

    for raw in raw_paths:
        candidate = Path(raw)
        if not candidate.is_absolute():
            cwd_path = (Path.cwd() / candidate).resolve()
            repo_path = (repo_root / candidate).resolve()
            if cwd_path.exists():
                resolved = cwd_path
            elif repo_path.exists():
                resolved = repo_path
            else:
                raise RuntimeError(f"Path does not exist: {raw}")
        else:
            resolved = candidate.resolve()
            if not resolved.exists():
                raise RuntimeError(f"Path does not exist: {raw}")

        if resolved.is_dir():
            dir_matches = [tu for tu in project_tus if tu.is_relative_to(resolved)]
            if not dir_matches:
                raise RuntimeError(
                    f"Directory contains no project translation units: {raw}"
                )
            selected.update(dir_matches)
        elif resolved.is_file():
            suffix = resolved.suffix.lower()
            if suffix in IMPL_EXTENSIONS:
                if resolved not in tu_set:
                    raise RuntimeError(
                        f"File is not a tracked project translation unit: {raw}"
                    )
                selected.add(resolved)
            elif suffix in HEADER_EXTENSIONS:
                selected.update(find_header_dependents(resolved, project_tus))
            else:
                raise RuntimeError(f"Unsupported file type for linting: {raw}")
        else:
            raise RuntimeError(f"Unsupported path: {raw}")

    return sorted(selected, key=lambda path: str(path))


def run_clang_tidy_unit(
    clang_tidy: str,
    db_dir: Path,
    repo_root: Path,
    tu_path: Path,
    fix: bool,
) -> tuple[Path, int, str]:
    """Run clang-tidy on a single translation unit."""
    cmd = [clang_tidy, "-p", str(db_dir), "--quiet"]
    if fix:
        cmd.append("--fix")
    else:
        cmd.append("--warnings-as-errors=*")
    cmd.append(str(tu_path))

    proc = subprocess.run(
        cmd,
        cwd=repo_root,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )
    return tu_path, proc.returncode, proc.stdout


def parse_args(argv: list[str]) -> argparse.Namespace:
    """Parse command-line arguments."""
    parser = argparse.ArgumentParser(
        description="Run clang-tidy on FabNote C/C++ source files."
    )
    parser.add_argument(
        "--build-dir",
        help="CMake build directory containing compile_commands.json.",
    )
    parser.add_argument(
        "--clang-tidy",
        help="Path to the clang-tidy executable.",
    )
    parser.add_argument(
        "--fix",
        action="store_true",
        help="Apply clang-tidy fixes sequentially, then run a verification pass.",
    )
    parser.add_argument(
        "-j",
        "--jobs",
        type=int,
        default=None,
        help="Number of parallel workers for check mode.",
    )
    parser.add_argument(
        "paths",
        nargs="*",
        help="Optional source files, headers, or directories to lint.",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    """Entry point for the FabNote lint runner."""
    args = parse_args(sys.argv[1:] if argv is None else argv)
    if args.jobs is not None and args.jobs < 1:
        print("lint.py: --jobs must be at least 1", file=sys.stderr)
        return 1

    repo_root = find_repo_root()
    try:
        build_dir = resolve_build_dir(repo_root, args.build_dir)
        clang_tidy = resolve_clang_tidy(args.clang_tidy)
        sanitized_entries = load_sanitized_entries(repo_root, build_dir)
        project_tus = [tu for tu, _ in sanitized_entries]
        targets = resolve_targets(repo_root, args.paths, project_tus)
    except RuntimeError as exc:
        print(f"lint.py: {exc}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="fabnote-clang-tidy-") as tmp_dir:
        tmp_path = Path(tmp_dir)
        db_payload = [entry for _, entry in sanitized_entries]
        (tmp_path / "compile_commands.json").write_text(
            json.dumps(db_payload, indent=2),
            encoding="utf-8",
        )

        if args.fix:
            for tu in targets:
                _, rc, output = run_clang_tidy_unit(
                    clang_tidy, tmp_path, repo_root, tu, fix=True
                )
                if rc != 0 and output.strip():
                    print(output, end="" if output.endswith("\n") else "\n", file=sys.stderr)

        jobs = args.jobs if args.jobs is not None else min(os.cpu_count() or 4, len(targets))
        jobs = max(1, min(jobs, len(targets)))

        results: list[tuple[Path, int, str]]
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            results = list(
                pool.map(
                    lambda tu: run_clang_tidy_unit(
                        clang_tidy, tmp_path, repo_root, tu, fix=False
                    ),
                    targets,
                )
            )

    failures = [res for res in results if res[1] != 0 or res[2].strip()]
    if failures:
        for _, _, output in sorted(failures, key=lambda item: str(item[0])):
            if output.strip():
                print(output, end="" if output.endswith("\n") else "\n", file=sys.stderr)
        print(
            f"clang-tidy: failed on {len(failures)}/{len(targets)} files",
            file=sys.stderr,
        )
        return 1

    print(f"clang-tidy: checked {len(targets)} files (0 warnings)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
