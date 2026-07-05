import importlib.util
import json
import copy
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


def load_module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


reporting = load_module("report_generator", ROOT / "tools" / "report_generator.py")
traceability_generator = load_module(
    "traceability_generator", ROOT / "tools" / "traceability_generator.py"
)


def case(name="edgesense.report_tool_tests", status="passed"):
    return {"name": name, "classname": "", "time_seconds": 0.01, "status": status}


def junit_summary(cases=None):
    cases = [case()] if cases is None else cases
    return {
        "test_count": len(cases),
        "passed_count": sum(item["status"] == "passed" for item in cases),
        "failed_count": sum(item["status"] in {"failed", "error"} for item in cases),
        "skipped_count": sum(item["status"] == "skipped" for item in cases),
        "duration_seconds": sum(item["time_seconds"] for item in cases),
        "cases": cases,
    }


def fault_campaign():
    return {
        "schema": reporting.EXPECTED_FAULT_SCHEMA,
        "campaign_id": reporting.EXPECTED_CAMPAIGN_ID,
        "scenarios": [
            {"id": fault_id, "detected": True, "evidence": "verified"}
            for fault_id in sorted(reporting.EXPECTED_FAULT_IDS)
        ],
    }


def traceability_summary():
    return {"requirement_count": 1, "verified_requirement_count": 1}


class ReportingTests(unittest.TestCase):
    def test_valid_evidence_passes_with_required_counts(self):
        report = reporting.build_report(
            junit_summary(), fault_campaign(), traceability_summary()
        )
        self.assertEqual(report["overall_status"], "PASS")
        self.assertEqual(report["test_count"], 1)
        self.assertEqual(report["fault_count"], 7)
        self.assertEqual(report["detected_fault_count"], 7)
        self.assertTrue(report["report_status_reason"])

    def test_empty_test_results_are_error(self):
        report = reporting.build_report(
            junit_summary([]), fault_campaign(), traceability_summary()
        )
        self.assertEqual(report["overall_status"], "ERROR")

    def test_all_skipped_results_are_error(self):
        report = reporting.build_report(
            junit_summary([case("a", "skipped"), case("b", "skipped")]),
            fault_campaign(),
            traceability_summary(),
        )
        self.assertEqual(report["overall_status"], "ERROR")
        self.assertIn("all tests were skipped", report["report_status_reason"])

    def test_empty_fault_campaign_is_error(self):
        campaign = fault_campaign()
        campaign["scenarios"] = []
        report = reporting.build_report(
            junit_summary(), campaign, traceability_summary()
        )
        self.assertEqual(report["overall_status"], "ERROR")

    def test_missed_fault_or_failed_execution_is_fail(self):
        campaign = fault_campaign()
        campaign["scenarios"][0]["detected"] = False
        report = reporting.build_report(
            junit_summary(), campaign, traceability_summary()
        )
        self.assertEqual(report["overall_status"], "FAIL")
        report = reporting.build_report(
            junit_summary(), fault_campaign(), traceability_summary(),
            execution_status="FAIL", execution_reason="CTest failed",
        )
        self.assertEqual(report["overall_status"], "FAIL")

    def test_declared_tests_with_zero_testcases_is_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "junit.xml"
            path.write_text(
                '<testsuite tests="1" failures="0" errors="0" skipped="0"/>',
                encoding="utf-8",
            )
            with self.assertRaises(reporting.EvidenceError):
                reporting.parse_junit(path)

    def test_mismatched_declared_and_actual_test_count_is_rejected(self):
        xml = (
            '<testsuite tests="2" failures="0" errors="0" skipped="0">'
            '<testcase name="only-one"/></testsuite>'
        )
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "junit.xml"
            path.write_text(xml, encoding="utf-8")
            with self.assertRaises(reporting.EvidenceError):
                reporting.parse_junit(path)

    def test_malformed_junit_is_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "junit.xml"
            path.write_text("<not-closed", encoding="utf-8")
            with self.assertRaises(reporting.EvidenceError):
                reporting.parse_junit(path)

    def test_valid_junit_uses_actual_testcase_records(self):
        xml = (
            '<testsuite tests="3" failures="1" errors="0" skipped="1">'
            '<testcase name="pass"/><testcase name="fail"><failure/></testcase>'
            '<testcase name="skip"><skipped/></testcase></testsuite>'
        )
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "junit.xml"
            path.write_text(xml, encoding="utf-8")
            summary = reporting.parse_junit(path)
        self.assertEqual(summary["test_count"], 3)
        self.assertEqual(summary["passed_count"], 1)
        self.assertEqual(summary["failed_count"], 1)
        self.assertEqual(summary["skipped_count"], 1)

    def test_declared_failure_without_failure_child_is_rejected(self):
        self._assert_junit_mismatch(
            '<testsuite tests="1" failures="1" errors="0" skipped="0">'
            '<testcase name="pass"/></testsuite>',
            "junit_failure_count_mismatch",
        )

    def test_declared_error_without_error_child_is_rejected(self):
        self._assert_junit_mismatch(
            '<testsuite tests="1" failures="0" errors="1" skipped="0">'
            '<testcase name="pass"/></testsuite>',
            "junit_error_count_mismatch",
        )

    def test_declared_skip_without_skipped_child_is_rejected(self):
        self._assert_junit_mismatch(
            '<testsuite tests="1" failures="0" errors="0" skipped="1">'
            '<testcase name="pass"/></testsuite>',
            "junit_skipped_count_mismatch",
        )

    def test_failure_child_with_zero_declared_failures_is_rejected(self):
        self._assert_junit_mismatch(
            '<testsuite tests="1" failures="0" errors="0" skipped="0">'
            '<testcase name="failed"><failure/></testcase></testsuite>',
            "junit_failure_count_mismatch",
        )

    def test_error_child_with_zero_declared_errors_is_rejected(self):
        self._assert_junit_mismatch(
            '<testsuite tests="1" failures="0" errors="0" skipped="0">'
            '<testcase name="error"><error/></testcase></testsuite>',
            "junit_error_count_mismatch",
        )

    def test_skipped_child_with_zero_declared_skips_is_rejected(self):
        self._assert_junit_mismatch(
            '<testsuite tests="1" failures="0" errors="0" skipped="0">'
            '<testcase name="skipped"><skipped/></testcase></testsuite>',
            "junit_skipped_count_mismatch",
        )

    def test_root_testsuites_aggregate_mismatch_is_rejected(self):
        self._assert_junit_mismatch(
            '<testsuites tests="1" failures="1" errors="0" skipped="0">'
            '<testsuite tests="1" failures="0" errors="0" skipped="0">'
            '<testcase name="pass"/></testsuite></testsuites>',
            "junit_root_aggregate_mismatch",
        )

    def test_valid_matching_junit_can_produce_pass(self):
        manifest = json.loads(
            (ROOT / "tests" / "test_manifest.json").read_text(encoding="utf-8")
        )
        names = sorted({
            name
            for requirement in manifest["requirements"]
            for name in requirement["tests"]
        })
        testcases = "".join(f'<testcase name="{name}"/>' for name in names)
        xml = (
            f'<testsuites tests="{len(names)}" failures="0" errors="0" skipped="0">'
            f'<testsuite tests="{len(names)}" failures="0" errors="0" skipped="0">'
            f"{testcases}</testsuite></testsuites>"
        )
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "junit.xml"
            path.write_text(xml, encoding="utf-8")
            summary = reporting.parse_junit(path)
        traceability = reporting.parse_traceability(
            ROOT / "tests" / "test_manifest.json",
            {item["name"] for item in summary["cases"]},
        )
        report = reporting.build_report(
            summary, fault_campaign(), traceability
        )
        self.assertEqual(report["overall_status"], "PASS")

    def _assert_junit_mismatch(self, xml, expected_code):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "junit.xml"
            path.write_text(xml, encoding="utf-8")
            with self.assertRaises(reporting.EvidenceError) as caught:
                reporting.parse_junit(path)
        self.assertEqual(caught.exception.code, expected_code)
        self.assertEqual(caught.exception.details[0]["code"], expected_code)
        self.assertNotEqual(
            caught.exception.details[0]["declared"],
            caught.exception.details[0]["derived"],
        )

    def test_junit_mismatch_diagnostics_are_persisted_in_json(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            junit = root / "junit.xml"
            faults = root / "faults.json"
            output = root / "reports"
            junit.write_text(
                '<testsuite tests="1" failures="1" errors="0" skipped="0">'
                '<testcase name="edgesense.report_tool_tests"/></testsuite>',
                encoding="utf-8",
            )
            faults.write_text(json.dumps(fault_campaign()), encoding="utf-8")
            report = reporting.generate_report(
                junit, faults, ROOT / "tests" / "test_manifest.json", output
            )
        mismatch = report["evidence_diagnostics"][0]
        self.assertEqual(report["overall_status"], "ERROR")
        self.assertEqual(mismatch["code"], "junit_failure_count_mismatch")
        self.assertEqual(mismatch["declared"], 1)
        self.assertEqual(mismatch["derived"], 0)

    def test_invented_single_detected_fault_is_rejected(self):
        campaign = {
            "schema": reporting.EXPECTED_FAULT_SCHEMA,
            "campaign_id": reporting.EXPECTED_CAMPAIGN_ID,
            "scenarios": [{"id": "invented", "detected": True}],
        }
        self._assert_fault_input_rejected(campaign)

    def test_missing_fault_scenario_is_rejected(self):
        campaign = fault_campaign()
        campaign["scenarios"].pop()
        self._assert_fault_input_rejected(campaign)

    def test_unknown_fault_scenario_is_rejected(self):
        campaign = fault_campaign()
        campaign["scenarios"].append({"id": "unknown", "detected": True})
        self._assert_fault_input_rejected(campaign)

    def test_wrong_campaign_id_is_rejected(self):
        campaign = fault_campaign()
        campaign["campaign_id"] = "substituted_campaign"
        self._assert_fault_input_rejected(campaign)

    def test_missing_fault_schema_is_rejected(self):
        campaign = fault_campaign()
        del campaign["schema"]
        self._assert_fault_input_rejected(campaign)

    def test_valid_full_fault_campaign_is_accepted(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "faults.json"
            path.write_text(json.dumps(fault_campaign()), encoding="utf-8")
            parsed = reporting.parse_faults(path)
        self.assertEqual(len(parsed["scenarios"]), 7)

    def _assert_fault_input_rejected(self, campaign):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "faults.json"
            path.write_text(json.dumps(campaign), encoding="utf-8")
            with self.assertRaises(reporting.EvidenceError):
                reporting.parse_faults(path)

    def test_traceability_rejects_nonexistent_mapped_test(self):
        manifest = json.loads(
            (ROOT / "tests" / "test_manifest.json").read_text(encoding="utf-8")
        )
        manifest = copy.deepcopy(manifest)
        manifest["requirements"][0]["tests"] = ["edgesense.test_that_did_not_run"]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "manifest.json"
            path.write_text(json.dumps(manifest), encoding="utf-8")
            with self.assertRaises(reporting.EvidenceError):
                reporting.parse_traceability(path, {"edgesense.report_tool_tests"})

    def test_traceability_accepts_executed_mapped_tests(self):
        manifest = json.loads(
            (ROOT / "tests" / "test_manifest.json").read_text(encoding="utf-8")
        )
        executed = {
            test_name
            for requirement in manifest["requirements"]
            for test_name in requirement["tests"]
        }
        verified = reporting.parse_traceability(
            ROOT / "tests" / "test_manifest.json", executed
        )
        self.assertEqual(
            verified["requirement_count"], verified["verified_requirement_count"]
        )

    def test_traceability_requires_schema(self):
        manifest = json.loads(
            (ROOT / "tests" / "test_manifest.json").read_text(encoding="utf-8")
        )
        del manifest["schema"]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "manifest.json"
            path.write_text(json.dumps(manifest), encoding="utf-8")
            with self.assertRaises(reporting.EvidenceError) as caught:
                reporting.parse_traceability(path, set())
        self.assertEqual(caught.exception.code, "traceability_schema_mismatch")

    def test_traceability_requires_expected_requirement_inventory(self):
        manifest = json.loads(
            (ROOT / "tests" / "test_manifest.json").read_text(encoding="utf-8")
        )
        manifest["requirements"].pop()
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "manifest.json"
            path.write_text(json.dumps(manifest), encoding="utf-8")
            with self.assertRaises(reporting.EvidenceError) as caught:
                reporting.parse_traceability(path, set())
        self.assertEqual(
            caught.exception.code, "traceability_requirement_inventory_mismatch"
        )

    def test_malformed_inputs_generate_fresh_error_report(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            junit = root / "junit.xml"
            faults = root / "faults.json"
            output = root / "reports"
            junit.write_text("<not-closed", encoding="utf-8")
            faults.write_text("{bad json", encoding="utf-8")
            report = reporting.generate_report(
                junit, faults, ROOT / "tests" / "test_manifest.json", output
            )
            persisted = json.loads(
                (output / "validation_report.json").read_text(encoding="utf-8")
            )
        self.assertEqual(report["overall_status"], "ERROR")
        self.assertEqual(persisted["overall_status"], "ERROR")

    def test_missing_inputs_generate_fresh_error_report(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            output = root / "reports"
            report = reporting.generate_report(
                root / "missing.xml",
                root / "missing.json",
                root / "missing-manifest.json",
                output,
            )
            self.assertTrue((output / "validation_report.html").is_file())
        self.assertEqual(report["overall_status"], "ERROR")

    def test_manifest_renders_every_requirement(self):
        manifest = json.loads(
            (ROOT / "tests" / "test_manifest.json").read_text(encoding="utf-8")
        )
        rendered = traceability_generator.render(manifest)
        for requirement in manifest["requirements"]:
            self.assertIn(requirement["id"], rendered)


if __name__ == "__main__":
    unittest.main()
