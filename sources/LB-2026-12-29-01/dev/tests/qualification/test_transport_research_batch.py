"""Synthetic transport-batch fixtures; no real SDK, compiler, vendor checkout or board."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import run_transport_research_batch as batch
from qualify_sdk_transport import MBEDTLS_COMMIT, MBEDTLS_TREE, SDK_BLOBS

SOURCE = {"commit": "a" * 40, "tree": "b" * 40, "submodule_status": ""}
SDK = {"commit": batch.CANDIDATE, "tree": batch.SDK_TREE, "submodule_status": ""}
# Exact enriched producer shape with synthetic SHA256 values: local preflight
# independently supplies real content hashes in a native batch.
TRANSPORT_SDK = dict(SDK, mbedtls_checkout={"commit": MBEDTLS_COMMIT, "tree": MBEDTLS_TREE,
                                            "submodule_status": ""},
                     selected_inputs={name: {"git_blob": blob, "sha256": hashlib.sha256(name.encode()).hexdigest()}
                                      for name, blob in SDK_BLOBS.items()})


def ident(commit, tree):
    return {"commit": commit, "tree": tree}


class TransportBatchTest(unittest.TestCase):
    def fake(self, root, *, mqtt=False, dsp=False, fail=(), interrupt=None, omit=(), mutations=None):
        invoked = {}
        requested = {"managed_components": mqtt, "dsp_host_ansi": dsp}
        base = {"schema": 1, "status": "PASS", "source_checkout": SOURCE, "flash_authorized": False}
        transport_base = dict(base, target="esp32", sdk_checkout=SDK, physical="NOT RUN", product_composition="NOT RUN",
                              managed_component_manager="disabled", elf_bin_content_equivalence="NOT ATTESTED")
        reports = {
            "sdk_transport": dict(transport_base, sdk_checkout=TRANSPORT_SDK, kind="sdk-transport-qualification-compile-link-only",
                tls_psa_runtime="NOT RUN", websocket_runtime="NOT RUN", authentication_authorization="NOT RUN",
                certificate_hostname_time_policy_runtime="NOT RUN", network_interoperability="NOT RUN",
                credentials_provisioning="NOT RUN", security_release_approval="NOT RUN"),
            "managed_components": dict(transport_base, kind="managed-components-qualification-compile-link-only",
                mqtt_checkout=ident(batch.MQTT_COMMIT, batch.MQTT_TREE),
                cjson_wrapper_checkout=dict(ident(batch.WRAPPER_COMMIT, batch.WRAPPER_TREE),
                    nested_cjson=ident(batch.CJSON_COMMIT, batch.CJSON_TREE)),
                mqtt_tls_connection_session_event_fragment_outbox_behavior="NOT RUN",
                cjson_parse_print_allocation_limits_runtime="NOT RUN", license_release_approval="NOT RUN",
                registry_artifact_hash_lockfile_release_pins="NOT ATTESTED"),
            "dsp_host_ansi": dict(base, kind="esp-dsp-host-ansi-numeric-research",
                dsp_checkout=ident(batch.DSP_COMMIT, batch.DSP_TREE), actual_backend_execution="HOST_ANSI_ONLY",
                physical="NOT_RUN", hardware_performance="NOT_RUN", ae32_execution="NOT_RUN",
                product_composition="NOT_RUN", network_used=False),
        }
        for name, patch in (mutations or {}).items():
            reports[name].update(patch)

        def runner(name, command, scratch, env, limit):
            invoked[name] = command
            self.assertEqual(env["IDF_COMPONENT_MANAGER"], "0")
            self.assertGreater(limit, 0)
            (scratch / (name + ".stdout.log")).write_bytes(b"fixture stdout\n")
            (scratch / (name + ".stderr.log")).write_bytes(b"")
            if name in reports and name not in omit:
                path = scratch / batch.RECEIPTS[name]
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(json.dumps(reports[name]).encode())
                (path.parent / "must_not_bundle.elf").write_bytes(b"not evidence")
            status = "INTERRUPTED" if name == interrupt else "FAIL" if name in fail else "PASS"
            return {"name": name, "status": status, "returncode": 0 if status == "PASS" else 1}

        steps = batch.execute_steps(root, SOURCE, SDK, TRANSPORT_SDK, root, {"IDF_COMPONENT_MANAGER": "0"},
                                    root / "mqtt" if mqtt else None, root / "wrapper" if mqtt else None,
                                    root / "esp-dsp" if dsp else None, runner)
        return steps, invoked, requested

    def test_default_requires_fixtures_and_transport_only(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, invoked, requested = self.fake(root)
            self.assertEqual(tuple(invoked), batch.REQUIRED)
            self.assertEqual(steps["managed_components"]["status"], "NOT RUN")
            self.assertEqual(steps["dsp_host_ansi"]["status"], "NOT RUN")
            self.assertEqual(invoked["sdk_transport"][-2:], ["--output", str(root / batch.TRANSPORT_BUILD)])
            self.assertEqual(steps["sdk_transport"]["receipt"], batch.TRANSPORT_RECEIPT)
            self.assertTrue(batch.batch_passed(steps, True, requested))
            self.assertFalse(batch.batch_passed(steps, False, requested))
            self.assertFalse(batch.batch_passed(steps, True, dict(requested, dsp_host_ansi=True)))
            for name in batch.EXCLUDED:
                self.assertEqual(steps[name]["status"], "NOT RUN")

    def test_optional_paths_are_independently_required(self):
        for mqtt, dsp in ((True, False), (False, True), (True, True)):
            with self.subTest(mqtt=mqtt, dsp=dsp), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, invoked, requested = self.fake(root, mqtt=mqtt, dsp=dsp)
                self.assertTrue(batch.batch_passed(steps, True, requested))
                if mqtt:
                    self.assertIn("--mqtt", invoked["managed_components"])
                    self.assertIn("--cjson-wrapper", invoked["managed_components"])
                    self.assertEqual(invoked["managed_components"][-1], str(root / batch.MANAGED_BUILD))
                if dsp:
                    self.assertIn("--source-root", invoked["dsp_host_ansi"])
                    self.assertEqual(invoked["dsp_host_ansi"][invoked["dsp_host_ansi"].index("--source-commit") + 1], SOURCE["commit"])
                    self.assertIn("--esp-dsp", invoked["dsp_host_ansi"])
                    self.assertEqual(invoked["dsp_host_ansi"][-1], str(root / batch.DSP_RECEIPT))

    def test_managed_requires_paired_paths(self):
        for mqtt, wrapper in ((Path("mqtt"), None), (None, Path("wrapper"))):
            with self.subTest(mqtt=mqtt, wrapper=wrapper), self.assertRaises(ValueError):
                batch.requested_steps(mqtt, wrapper, None)

    def test_failed_fixture_gates_only_its_candidate(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked, requested = self.fake(Path(folder).resolve(), mqtt=True, dsp=True, fail=("fixture_sdk_transport",))
            self.assertNotIn("sdk_transport", invoked)
            self.assertEqual(steps["sdk_transport"]["status"], "NOT RUN")
            for name in batch.OPTIONAL:
                self.assertEqual(steps[name]["status"], "PASS")
            self.assertFalse(batch.batch_passed(steps, True, requested))

    def test_failed_batch_fixture_gates_all_actual_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked, requested = self.fake(Path(folder).resolve(), mqtt=True, dsp=True, fail=("fixture_transport_batch",))
            self.assertEqual(tuple(invoked), tuple(n for n, _ in batch.FIXTURES))
            self.assertFalse(batch.batch_passed(steps, True, requested))

    def test_failed_child_does_not_hide_independent_good_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked, requested = self.fake(Path(folder).resolve(), mqtt=True, dsp=True, fail=("managed_components",))
            self.assertEqual(steps["managed_components"]["status"], "FAIL")
            self.assertEqual(steps["sdk_transport"]["status"], "PASS")
            self.assertEqual(steps["dsp_host_ansi"]["status"], "PASS")
            self.assertFalse(batch.batch_passed(steps, True, requested))

    def test_missing_receipt_fails_success_exit(self):
        for name in batch.RECEIPTS:
            with self.subTest(name=name), tempfile.TemporaryDirectory() as folder:
                steps, invoked, requested = self.fake(Path(folder).resolve(), mqtt=True, dsp=True, omit=(name,))
                self.assertEqual(steps[name]["status"], "FAIL")
                self.assertFalse(batch.batch_passed(steps, True, requested))

    def test_false_identity_or_scope_in_receipt_rejected(self):
        mutations = (("sdk_transport", {"source_checkout": {}}),
                     ("sdk_transport", {"sdk_checkout": {}}),
                     ("sdk_transport", {"websocket_runtime": "PASS"}),
                     ("sdk_transport", {"flash_authorized": True}),
                     ("sdk_transport", {"schema": True}),
                     ("managed_components", {"mqtt_checkout": {}}),
                     ("managed_components", {"cjson_wrapper_checkout": ident(batch.WRAPPER_COMMIT, batch.WRAPPER_TREE)}),
                     ("managed_components", {"managed_component_manager": "enabled"}),
                     ("dsp_host_ansi", {"dsp_checkout": {}}),
                     ("dsp_host_ansi", {"actual_backend_execution": "TARGET"}),
                     ("dsp_host_ansi", {"network_used": True}),
                     ("dsp_host_ansi", {"ae32_execution": "PASS"}))
        for name, mutation in mutations:
            with self.subTest(name=name, mutation=mutation), tempfile.TemporaryDirectory() as folder:
                steps, _, requested = self.fake(Path(folder).resolve(), mqtt=True, dsp=True, mutations={name: mutation})
                self.assertEqual(steps[name]["status"], "FAIL")
                self.assertFalse(batch.batch_passed(steps, True, requested))

    def test_enriched_sdk_receipt_matches_independent_preflight(self):
        for replacement in (SDK,
                            dict(TRANSPORT_SDK, mbedtls_checkout={}),
                            dict(TRANSPORT_SDK, selected_inputs={}),
                            dict(TRANSPORT_SDK, selected_inputs={**TRANSPORT_SDK["selected_inputs"],
                                next(iter(SDK_BLOBS)): {"git_blob": next(iter(SDK_BLOBS.values())), "sha256": "0" * 64}})):
            with self.subTest(replacement=replacement), tempfile.TemporaryDirectory() as folder:
                steps, _, requested = self.fake(Path(folder).resolve(), mqtt=True,
                    mutations={"sdk_transport": {"sdk_checkout": replacement}})
                self.assertEqual(steps["sdk_transport"]["status"], "FAIL")
                self.assertEqual(steps["managed_components"]["status"], "PASS")
                self.assertFalse(batch.batch_passed(steps, True, requested))
        with tempfile.TemporaryDirectory() as folder:
            steps, _, requested = self.fake(Path(folder).resolve(), mqtt=True)
            self.assertTrue(batch.batch_passed(steps, True, requested))
        with tempfile.TemporaryDirectory() as folder:
            steps, _, requested = self.fake(Path(folder).resolve(), mqtt=True,
                mutations={"managed_components": {"sdk_checkout": TRANSPORT_SDK}})
            self.assertEqual(steps["managed_components"]["status"], "FAIL")
            self.assertFalse(batch.batch_passed(steps, True, requested))

    def test_interruption_skips_all_later_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked, requested = self.fake(Path(folder).resolve(), mqtt=True, dsp=True, interrupt="fixture_managed_components")
            self.assertEqual(tuple(invoked), ("fixture_sdk_transport", "fixture_managed_components"))
            self.assertEqual(steps["sdk_transport"]["reason"], "batch interrupted")
            self.assertFalse(batch.batch_passed(steps, True, requested))

    def test_archive_allowlist_manifest_and_no_overwrite(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, _, requested = self.fake(root, mqtt=True, dsp=True)
            self.assertTrue(batch.batch_passed(steps, True, requested))
            output = root / "result.zip"
            (root / "unrelated.stdout.log").write_bytes(b"not evidence")
            summary = {"status": "PASS", "steps": steps}
            batch.write_evidence(root, output, summary)
            self.assertEqual(summary["status"], "PASS")
            expected = set(batch.RECEIPTS.values()) | {n + s for n in batch.LOG_STEPS for s in (".stdout.log", ".stderr.log")} | {"summary.json", "sha256-manifest.json"}
            with zipfile.ZipFile(output) as archive:
                self.assertEqual(set(archive.namelist()), expected)
                self.assertIsNone(archive.testzip())
                manifest = json.loads(archive.read("sha256-manifest.json"))["files"]
                self.assertEqual(set(manifest), expected - {"sha256-manifest.json"})
                for name, metadata in manifest.items():
                    raw = archive.read(name)
                    self.assertEqual(len(raw), metadata["bytes"])
                    self.assertEqual(hashlib.sha256(raw).hexdigest(), metadata["sha256"])
            with self.assertRaises(ValueError):
                batch.write_evidence(root, output, summary)

    def test_archive_missing_replaced_or_aliased_evidence_fails(self):
        for variant in ("missing", "replaced", "directory"):
            with self.subTest(variant=variant), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, _, _ = self.fake(root, mqtt=True)
                receipt = root / batch.MANAGED_RECEIPT
                if variant == "missing":
                    receipt.unlink()
                elif variant == "replaced":
                    receipt.write_bytes(b"{}")
                else:
                    receipt.unlink()
                    receipt.mkdir()
                summary = {"status": "PASS", "steps": steps}
                output = root / "result.zip"
                batch.write_evidence(root, output, summary)
                self.assertEqual(summary["status"], "FAIL")
                with zipfile.ZipFile(output) as archive:
                    self.assertEqual(json.loads(archive.read("summary.json"))["status"], "FAIL")
                    if variant != "replaced":
                        self.assertNotIn(batch.MANAGED_RECEIPT, archive.namelist())

    def test_vendor_path_safety(self):
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder).resolve()
            root, sdk, mqtt, wrapper, dsp = (base / p for p in ("source", "sdk", "mqtt", "wrapper", "dsp"))
            for p in (root, sdk, mqtt, wrapper, dsp):
                p.mkdir()
            out = base / "result.zip"
            self.assertEqual(batch.prepare_vendor_inputs(root, sdk, out, mqtt, wrapper, dsp), (mqtt, wrapper, dsp))
            for inputs, output in (((Path("mqtt"), wrapper, dsp), out),
                                   ((dsp, wrapper, None), out),
                                   ((mqtt, root, None), out),
                                   ((mqtt, wrapper, wrapper), out),
                                   ((mqtt, wrapper, None), mqtt / "x.zip")):
                with self.subTest(inputs=inputs, output=output), self.assertRaises(ValueError):
                    batch.prepare_vendor_inputs(root, sdk, output, *inputs)


if __name__ == "__main__":
    unittest.main()
