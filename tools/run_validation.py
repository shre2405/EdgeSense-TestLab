#!/usr/bin/env python3
"""End-to-end local/CI validation entry point for EdgeSense-TestLab."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

from report_generator import generate_report

ROOT = Path(__file__).resolve().parents[1]


def run(command: list[str], *, cwd: Path = ROOT) -> int:
    print(f"[EdgeSense] {' '.join(command)}", flush=True)
    return subprocess.run(command, cwd=cwd, check=False).returncode


def clean_reports(reports_dir: Path) -> None:
    if reports_dir == ROOT or reports_dir.parent == reports_dir:
        raise ValueError(f"unsafe reports directory: {reports_dir}")
    if reports_dir.exists():
        shutil.rmtree(reports_dir)
    reports_dir.mkdir(parents=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build")
    parser.add_argument("--reports-dir", type=Path, default=ROOT / "reports")
    parser.add_argument("--configuration", default="Release")
    parser.add_argument("--generator", default="Ninja")
    args = parser.parse_args()

    build_dir = args.build_dir.resolve()
    reports_dir = args.reports_dir.resolve()
    clean_reports(reports_dir)
    execution_status = "PASS"
    reasons: list[str] = []

    configure_result = run([
        "cmake", "-S", str(ROOT), "-B", str(build_dir), "-G", args.generator,
        f"-DCMAKE_BUILD_TYPE={args.configuration}",
        "-DEDGESENSE_WARNINGS_AS_ERRORS=ON",
        f"-DPython3_EXECUTABLE={sys.executable}",
    ])
    build_succeeded = False
    if configure_result != 0:
        execution_status = "ERROR"
        reasons.append(f"CMake configure failed with exit code {configure_result}")
    else:
        build_result = run([
            "cmake", "--build", str(build_dir), "--config", args.configuration, "--parallel"
        ])
        if build_result != 0:
            execution_status = "ERROR"
            reasons.append(f"build failed with exit code {build_result}")
        else:
            build_succeeded = True

    if build_succeeded:
        test_result = run([
            "ctest", "--test-dir", str(build_dir), "-C", args.configuration,
            "--output-on-failure", "--output-junit", str(reports_dir / "junit.xml"),
        ])
        if test_result != 0:
            execution_status = "FAIL"
            reasons.append(f"CTest failed with exit code {test_result}")

        executable = build_dir / (
            "edgesense_scenarios.exe" if os.name == "nt" else "edgesense_scenarios"
        )
        scenario_result = run([str(executable), str(reports_dir)])
        if scenario_result != 0:
            execution_status = "FAIL"
            reasons.append(f"fault campaign failed with exit code {scenario_result}")

    traceability_result = run([
        sys.executable, str(ROOT / "tools" / "traceability_generator.py"),
        "--manifest", str(ROOT / "tests" / "test_manifest.json"),
        "--output", str(ROOT / "docs" / "traceability_matrix.md"),
    ])
    if traceability_result != 0:
        execution_status = "ERROR"
        reasons.append(f"traceability generation failed with exit code {traceability_result}")

    report = generate_report(
        reports_dir / "junit.xml",
        reports_dir / "fault_campaign_raw.json",
        ROOT / "tests" / "test_manifest.json",
        reports_dir,
        execution_status=execution_status,
        execution_reason="; ".join(reasons),
    )
    print(
        f"[EdgeSense] Validation {report['overall_status']}. "
        f"Reports: {reports_dir}. Reason: {report['report_status_reason']}"
    )
    return {"PASS": 0, "FAIL": 1, "ERROR": 2}[report["overall_status"]]


if __name__ == "__main__":
    raise SystemExit(main())
