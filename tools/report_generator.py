#!/usr/bin/env python3
"""Generate fail-closed JSON, HTML, and Markdown validation evidence."""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import html
import json
from pathlib import Path
import xml.etree.ElementTree as ET


class EvidenceError(ValueError):
    """Raised when an input is missing, malformed, or structurally incomplete."""

    def __init__(self, message: str, *, code: str = "evidence_error", details=None):
        super().__init__(f"{code}: {message}")
        self.code = code
        self.details = list(details or [])


EXPECTED_FAULT_SCHEMA = "edgesense.fault-campaign.v1"
EXPECTED_CAMPAIGN_ID = "edgesense_fault_campaign_v1"
EXPECTED_FAULT_IDS = {
    "sensor_timeout",
    "corrupt_reading",
    "spi_write_failure",
    "mqtt_disconnect",
    "low_battery",
    "ota_checksum_mismatch",
    "watchdog_timeout",
}
EXPECTED_TRACEABILITY_SCHEMA = "edgesense.traceability.v1"
EXPECTED_REQUIREMENT_IDS = {
    "REQ-SEN-001", "REQ-SEN-002", "REQ-SEN-003",
    "REQ-STO-001", "REQ-STO-002", "REQ-STO-003",
    "REQ-COM-001", "REQ-COM-002", "REQ-DIA-001",
    "REQ-OTA-001", "REQ-OTA-002", "REQ-WDG-001",
    "REQ-FLT-001", "REQ-REP-001",
}


def _declared_count(element, attribute: str, scope: str) -> int | None:
    if attribute not in element.attrib:
        return None
    try:
        value = int(element.attrib[attribute])
    except ValueError as error:
        raise EvidenceError(
            f"{scope} has invalid {attribute} count",
            code="junit_invalid_aggregate_count",
            details=[{
                "code": "junit_invalid_aggregate_count",
                "scope": scope,
                "field": attribute,
                "declared": element.attrib[attribute],
                "derived": None,
            }],
        ) from error
    if value < 0:
        raise EvidenceError(
            f"{scope} has negative {attribute} count",
            code="junit_invalid_aggregate_count",
            details=[{
                "code": "junit_invalid_aggregate_count",
                "scope": scope, "field": attribute,
                "declared": value, "derived": None,
            }],
        )
    return value


def _validate_aggregate(element, derived: dict, scope: str, *, root=False) -> None:
    codes = {
        "tests": "junit_test_count_mismatch",
        "failures": "junit_failure_count_mismatch",
        "errors": "junit_error_count_mismatch",
        "skipped": "junit_skipped_count_mismatch",
    }
    for field in ("tests", "failures", "errors", "skipped"):
        declared = _declared_count(element, field, scope)
        if declared is not None and declared != derived[field]:
            code = "junit_root_aggregate_mismatch" if root else codes[field]
            detail = {
                "code": code,
                "scope": scope,
                "field": field,
                "declared": declared,
                "derived": derived[field],
            }
            raise EvidenceError(
                f"{scope} declared {field}={declared} but testcase evidence "
                f"derives {field}={derived[field]}",
                code=code,
                details=[detail],
            )


def parse_junit(path: Path) -> dict:
    if not path.is_file():
        raise EvidenceError(f"missing JUnit input: {path}")
    try:
        root = ET.parse(path).getroot()
    except (ET.ParseError, OSError) as error:
        raise EvidenceError(f"malformed JUnit input: {error}") from error
    if root.tag == "testsuite":
        suites = [root]
    elif root.tag == "testsuites":
        suites = list(root.findall("testsuite"))
    else:
        raise EvidenceError(f"unsupported JUnit root element: {root.tag}")
    if not suites:
        raise EvidenceError("JUnit input contains no test suites")

    cases = []
    for suite in suites:
        suite_cases = list(suite.findall("testcase"))
        suite_derived = {
            "tests": len(suite_cases),
            "failures": sum(case.find("failure") is not None for case in suite_cases),
            "errors": sum(case.find("error") is not None for case in suite_cases),
            "skipped": sum(case.find("skipped") is not None for case in suite_cases),
        }
        _validate_aggregate(
            suite, suite_derived, f"testsuite:{suite.get('name', 'unnamed')}"
        )
        for case in suite_cases:
            if case.find("error") is not None:
                status = "error"
            elif case.find("failure") is not None:
                status = "failed"
            elif case.find("skipped") is not None:
                status = "skipped"
            else:
                status = "passed"
            try:
                duration = float(case.get("time", 0.0))
            except ValueError as error:
                raise EvidenceError("JUnit testcase has invalid duration") from error
            name = case.get("name")
            if not name:
                raise EvidenceError("JUnit testcase is missing a name")
            cases.append({
                "name": name,
                "classname": case.get("classname", ""),
                "time_seconds": duration,
                "status": status,
            })
    if not cases:
        raise EvidenceError("JUnit contains zero testcase records")
    if root.tag == "testsuites":
        root_derived = {
            "tests": len(cases),
            "failures": sum(case["status"] == "failed" for case in cases),
            "errors": sum(case["status"] == "error" for case in cases),
            "skipped": sum(case["status"] == "skipped" for case in cases),
        }
        _validate_aggregate(root, root_derived, "testsuites:root", root=True)
    test_count = len(cases)
    passed_count = sum(case["status"] == "passed" for case in cases)
    failed_count = sum(case["status"] in {"failed", "error"} for case in cases)
    skipped_count = sum(case["status"] == "skipped" for case in cases)
    return {
        "test_count": test_count,
        "passed_count": passed_count,
        "failed_count": failed_count,
        "skipped_count": skipped_count,
        "duration_seconds": round(sum(case["time_seconds"] for case in cases), 6),
        "cases": cases,
    }


def parse_faults(path: Path) -> dict:
    if not path.is_file():
        raise EvidenceError(f"missing fault campaign input: {path}")
    try:
        faults = json.loads(path.read_text(encoding="utf-8"))
    except (json.JSONDecodeError, OSError, UnicodeError) as error:
        raise EvidenceError(f"malformed fault campaign input: {error}") from error
    if not isinstance(faults, dict):
        raise EvidenceError("fault campaign input must be a JSON object")
    schema = faults.get("schema")
    campaign = faults.get("campaign_id")
    scenarios = faults.get("scenarios")
    if schema != EXPECTED_FAULT_SCHEMA:
        raise EvidenceError(
            f"fault campaign schema must be {EXPECTED_FAULT_SCHEMA}"
        )
    if campaign != EXPECTED_CAMPAIGN_ID:
        raise EvidenceError(
            f"fault campaign ID must be {EXPECTED_CAMPAIGN_ID}"
        )
    if not isinstance(scenarios, list):
        raise EvidenceError("fault campaign scenarios must be an array")
    seen_ids = set()
    for scenario in scenarios:
        if not isinstance(scenario, dict):
            raise EvidenceError("fault scenario must be an object")
        scenario_id = scenario.get("id")
        if not isinstance(scenario_id, str) or not scenario_id or scenario_id in seen_ids:
            raise EvidenceError("fault scenario IDs must be non-empty and unique")
        if not isinstance(scenario.get("detected"), bool):
            raise EvidenceError(f"fault scenario {scenario_id} has invalid detected status")
        seen_ids.add(scenario_id)
    missing = EXPECTED_FAULT_IDS - seen_ids
    unknown = seen_ids - EXPECTED_FAULT_IDS
    if missing:
        raise EvidenceError(
            "fault campaign is missing expected scenarios: " + ", ".join(sorted(missing))
        )
    if unknown:
        raise EvidenceError(
            "fault campaign contains unknown scenarios: " + ", ".join(sorted(unknown))
        )
    return faults


def parse_traceability(path: Path, executed_tests: set[str]) -> dict:
    if not path.is_file():
        raise EvidenceError(f"missing traceability manifest: {path}")
    try:
        manifest = json.loads(path.read_text(encoding="utf-8"))
    except (json.JSONDecodeError, OSError, UnicodeError) as error:
        raise EvidenceError(f"malformed traceability manifest: {error}") from error
    if not isinstance(manifest, dict) or manifest.get("schema") != EXPECTED_TRACEABILITY_SCHEMA:
        raise EvidenceError(
            f"traceability schema must be {EXPECTED_TRACEABILITY_SCHEMA}",
            code="traceability_schema_mismatch",
        )
    requirements = manifest.get("requirements") if isinstance(manifest, dict) else None
    if not isinstance(requirements, list) or not requirements:
        raise EvidenceError("traceability manifest has no requirements")
    requirement_ids = [
        requirement.get("id") for requirement in requirements
        if isinstance(requirement, dict)
    ]
    if len(requirement_ids) != len(set(requirement_ids)):
        raise EvidenceError(
            "traceability requirement IDs must be unique",
            code="traceability_requirement_inventory_mismatch",
        )
    if set(requirement_ids) != EXPECTED_REQUIREMENT_IDS:
        missing = EXPECTED_REQUIREMENT_IDS - set(requirement_ids)
        unknown = set(requirement_ids) - EXPECTED_REQUIREMENT_IDS
        raise EvidenceError(
            "traceability requirement inventory mismatch; "
            f"missing={sorted(missing)} unknown={sorted(unknown)}",
            code="traceability_requirement_inventory_mismatch",
        )
    verified = 0
    for requirement in requirements:
        if not isinstance(requirement, dict):
            raise EvidenceError("traceability requirement must be an object")
        requirement_id = requirement.get("id")
        mapped_tests = requirement.get("tests")
        if not isinstance(requirement_id, str) or not requirement_id:
            raise EvidenceError("traceability requirement is missing an ID")
        if not isinstance(mapped_tests, list) or not mapped_tests:
            raise EvidenceError(f"{requirement_id} has no mapped tests")
        nonexistent = [
            name for name in mapped_tests
            if not isinstance(name, str) or name not in executed_tests
        ]
        if nonexistent:
            raise EvidenceError(
                f"{requirement_id} maps to tests absent from JUnit evidence: "
                + ", ".join(str(name) for name in nonexistent)
            )
        verified += 1
    return {
        "requirement_count": len(requirements),
        "verified_requirement_count": verified,
    }


def build_report(
    junit: dict | None,
    faults: dict | None,
    traceability: dict | None,
    *,
    execution_status: str = "PASS",
    execution_reason: str = "",
    input_errors: list[str] | None = None,
    input_diagnostics: list[dict] | None = None,
) -> dict:
    input_errors = list(input_errors or [])
    input_diagnostics = list(input_diagnostics or [])
    junit = junit or {
        "test_count": 0, "passed_count": 0, "failed_count": 0,
        "skipped_count": 0, "duration_seconds": 0.0, "cases": [],
    }
    scenarios = faults.get("scenarios", []) if isinstance(faults, dict) else []
    cases = junit.get("cases", []) if isinstance(junit, dict) else []
    if not isinstance(cases, list) or not cases:
        input_errors.append("JUnit evidence contains no actual testcase records")
    else:
        actual_passed = sum(case.get("status") == "passed" for case in cases)
        actual_failed = sum(case.get("status") in {"failed", "error"} for case in cases)
        actual_skipped = sum(case.get("status") == "skipped" for case in cases)
        if int(junit.get("test_count", -1)) != len(cases):
            input_errors.append("JUnit test count does not match testcase records")
        if int(junit.get("passed_count", -1)) != actual_passed:
            input_errors.append("JUnit passed count does not match testcase records")
        if int(junit.get("failed_count", -1)) != actual_failed:
            input_errors.append("JUnit failed count does not match testcase records")
        if int(junit.get("skipped_count", -1)) != actual_skipped:
            input_errors.append("JUnit skipped count does not match testcase records")
    if isinstance(faults, dict):
        scenario_ids = {
            item.get("id") for item in scenarios if isinstance(item, dict)
        }
        if faults.get("schema") != EXPECTED_FAULT_SCHEMA:
            input_errors.append("fault campaign schema/version marker is invalid")
        if faults.get("campaign_id") != EXPECTED_CAMPAIGN_ID:
            input_errors.append("fault campaign ID is invalid")
        if scenario_ids != EXPECTED_FAULT_IDS:
            input_errors.append("fault campaign scenario inventory is incomplete or unknown")
    if not isinstance(traceability, dict):
        input_errors.append("verified traceability evidence is missing")
        traceability = {"requirement_count": 0, "verified_requirement_count": 0}
    elif (
        traceability.get("requirement_count", 0) <= 0
        or traceability.get("verified_requirement_count") != traceability.get("requirement_count")
    ):
        input_errors.append("traceability requirements are not fully verified")
    test_count = int(junit.get("test_count", 0))
    passed_count = int(junit.get("passed_count", 0))
    failed_count = int(junit.get("failed_count", 0))
    skipped_count = int(junit.get("skipped_count", 0))
    fault_count = len(scenarios)
    detected_fault_count = sum(
        1 for scenario in scenarios if scenario.get("detected") is True
    )

    if input_errors:
        status = "ERROR"
        reason_parts = []
        if execution_reason:
            reason_parts.append(execution_reason)
        reason_parts.extend(input_errors)
        reason = "; ".join(reason_parts)
    elif execution_status == "ERROR":
        status = "ERROR"
        reason = execution_reason or "validation infrastructure failed"
    elif test_count == 0:
        status = "ERROR"
        reason = "zero tests ran"
    elif skipped_count == test_count:
        status = "ERROR"
        reason = "all tests were skipped"
    elif fault_count == 0:
        status = "ERROR"
        reason = "zero fault scenarios ran"
    elif execution_status == "FAIL":
        status = "FAIL"
        reason = execution_reason or "validation command failed"
    elif failed_count > 0:
        status = "FAIL"
        reason = f"{failed_count} automated test(s) failed"
    elif detected_fault_count != fault_count:
        status = "FAIL"
        reason = f"{fault_count - detected_fault_count} fault scenario(s) were not detected"
    elif passed_count + failed_count + skipped_count != test_count:
        status = "ERROR"
        reason = "test counts are internally inconsistent"
    else:
        status = "PASS"
        reason = "all required tests and fault scenarios passed"

    return {
        "project": "EdgeSense-TestLab",
        "report_schema": "edgesense.validation-report.v2.2",
        "generated_utc": datetime.now(timezone.utc).isoformat(),
        "overall_status": status,
        "report_status_reason": reason,
        "test_count": test_count,
        "passed_count": passed_count,
        "failed_count": failed_count,
        "skipped_count": skipped_count,
        "fault_count": fault_count,
        "detected_fault_count": detected_fault_count,
        "evidence_diagnostics": input_diagnostics,
        "test_summary": junit,
        "fault_injection": {
            "schema": faults.get("schema", "unavailable") if faults else "unavailable",
            "campaign_id": faults.get("campaign_id", "unavailable") if faults else "unavailable",
            "scenarios": scenarios,
        },
        "traceability": traceability,
    }


def render_html(report: dict) -> str:
    cases = report["test_summary"].get("cases", [])
    scenarios = report["fault_injection"]["scenarios"]
    test_rows = "".join(
        f"<tr><td>{html.escape(case['name'])}</td><td>{case['status']}</td>"
        f"<td>{case['time_seconds']:.4f}</td></tr>" for case in cases
    ) or '<tr><td colspan="3">No valid test evidence</td></tr>'
    fault_rows = "".join(
        f"<tr><td>{html.escape(str(item.get('id', 'unknown')))}</td>"
        f"<td>{'DETECTED' if item.get('detected') is True else 'MISSED'}</td>"
        f"<td>{html.escape(str(item.get('evidence', '')))}</td>"
        f"<td>{html.escape(str(item.get('health_state', '')))}</td></tr>"
        for item in scenarios
    ) or '<tr><td colspan="4">No valid fault evidence</td></tr>'
    status_class = report["overall_status"].lower()
    return f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>EdgeSense-TestLab Validation Report</title>
<style>
body{{font:15px/1.45 system-ui,sans-serif;margin:0;background:#f3f6f8;color:#17212b}}
header{{background:#132f3f;color:white;padding:28px 6vw}}main{{max-width:1100px;margin:24px auto;padding:0 24px}}
.cards{{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:14px}}
.card{{background:white;border:1px solid #d9e2e8;border-radius:8px;padding:18px}}
.metric{{font-size:28px;font-weight:700}}.pass{{color:#198754}}.fail,.error{{color:#c62828}}
table{{width:100%;border-collapse:collapse;background:white;margin:12px 0 28px}}
th,td{{padding:9px 12px;border:1px solid #d9e2e8;text-align:left}}th{{background:#e9f0f4}}
code{{background:#e9f0f4;padding:2px 5px}}small{{color:#61717c}}
</style></head><body>
<header><h1>EdgeSense-TestLab</h1><p>Host-based firmware validation evidence</p></header>
<main><div class="cards">
<div class="card"><small>Overall status</small><div class="metric {status_class}">{report['overall_status']}</div></div>
<div class="card"><small>Tests passed</small><div class="metric">{report['passed_count']}/{report['test_count']}</div></div>
<div class="card"><small>Tests skipped</small><div class="metric">{report['skipped_count']}</div></div>
<div class="card"><small>Faults detected</small><div class="metric">{report['detected_fault_count']}/{report['fault_count']}</div></div>
<div class="card"><small>Requirements verified</small><div class="metric">{report['traceability']['verified_requirement_count']}/{report['traceability']['requirement_count']}</div></div>
</div>
<p><strong>Status reason:</strong> {html.escape(report['report_status_reason'])}</p>
<h2>Automated test results</h2><table><thead><tr><th>Test</th><th>Status</th><th>Seconds</th></tr></thead>
<tbody>{test_rows}</tbody></table>
<h2>Fault-injection campaign</h2><table><thead><tr><th>Fault</th><th>Detection</th><th>Evidence</th><th>Health</th></tr></thead>
<tbody>{fault_rows}</tbody></table>
<p><small>Schema: <code>{report['report_schema']}</code> &middot; Generated {report['generated_utc']}</small></p>
</main></body></html>"""


def render_fault_summary(report: dict) -> str:
    lines = [
        "# Fault-Injection Summary", "",
        f"Campaign: `{report['fault_injection']['campaign_id']}`", "",
        f"Report status: **{report['overall_status']}** — {report['report_status_reason']}", "",
        f"Detection result: **{report['detected_fault_count']}/{report['fault_count']}**", "",
        "| Fault | Detected | Evidence | Health state |",
        "|---|---:|---|---|",
    ]
    for item in report["fault_injection"]["scenarios"]:
        lines.append(
            f"| `{item.get('id', 'unknown')}` | {'Yes' if item.get('detected') is True else 'No'} | "
            f"`{item.get('evidence', '')}` | {item.get('health_state', '')} |"
        )
    lines.append("")
    return "\n".join(lines)


def generate_report(
    junit_path: Path,
    faults_path: Path,
    traceability_path: Path,
    output_dir: Path,
    *,
    execution_status: str = "PASS",
    execution_reason: str = "",
) -> dict:
    input_errors = []
    input_diagnostics = []
    junit = None
    faults = None
    traceability = None
    try:
        junit = parse_junit(junit_path)
    except EvidenceError as error:
        input_errors.append(str(error))
        input_diagnostics.extend(
            error.details or [{"code": error.code, "source": "junit"}]
        )
    try:
        faults = parse_faults(faults_path)
    except EvidenceError as error:
        input_errors.append(str(error))
        input_diagnostics.extend(
            error.details or [{"code": error.code, "source": "fault_campaign"}]
        )
    try:
        executed_tests = {
            case["name"] for case in junit.get("cases", [])
        } if junit else set()
        traceability = parse_traceability(traceability_path, executed_tests)
    except EvidenceError as error:
        input_errors.append(str(error))
        input_diagnostics.extend(
            error.details or [{"code": error.code, "source": "traceability"}]
        )
    report = build_report(
        junit, faults, traceability, execution_status=execution_status,
        execution_reason=execution_reason, input_errors=input_errors,
        input_diagnostics=input_diagnostics,
    )
    output_dir.mkdir(parents=True, exist_ok=True)
    (output_dir / "validation_report.json").write_text(
        json.dumps(report, indent=2) + "\n", encoding="utf-8"
    )
    (output_dir / "validation_report.html").write_text(render_html(report), encoding="utf-8")
    (output_dir / "fault_injection_summary.md").write_text(
        render_fault_summary(report), encoding="utf-8"
    )
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--junit", type=Path, required=True)
    parser.add_argument("--faults", type=Path, required=True)
    parser.add_argument("--traceability", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--execution-status", choices=("PASS", "FAIL", "ERROR"), default="PASS")
    parser.add_argument("--execution-reason", default="")
    args = parser.parse_args()
    report = generate_report(
        args.junit, args.faults, args.traceability, args.output_dir,
        execution_status=args.execution_status,
        execution_reason=args.execution_reason,
    )
    print(
        f"Generated {report['overall_status']} validation report in {args.output_dir}: "
        f"{report['report_status_reason']}"
    )
    return {"PASS": 0, "FAIL": 1, "ERROR": 2}[report["overall_status"]]


if __name__ == "__main__":
    raise SystemExit(main())
