#!/usr/bin/env python3
"""
Validates the standalone growbox_controller ESPHome component:
  1. Compiles all Python modules in components/growbox_controller/ via py_compile.
  2. Parses every cg.add(...) / setter name reference via AST and confirms the
     corresponding C++ method exists in growbox_controller.h.
  3. Parses example YAMLs (and workspace esphome_growbox_controller.yaml if present)
     with a stub !secret YAML tag to confirm valid YAML syntax and schema keys.
"""
import ast
import os
import py_compile
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
COMP_DIR = os.path.join(ROOT, "components", "growbox_controller")
HEADER_PATH = os.path.join(COMP_DIR, "growbox_controller.h")
WORKSPACE_ROOT = os.path.abspath(os.path.join(ROOT, ".."))


def check_py_compile():
    py_files = sorted(f for f in os.listdir(COMP_DIR) if f.endswith(".py"))
    assert len(py_files) == 8, f"Expected 8 Python files, found {py_files}"
    for fn in py_files:
        path = os.path.join(COMP_DIR, fn)
        py_compile.compile(path, doraise=True)
    print(f"PY_COMPILE OK: {len(py_files)} component Python modules")
    return py_files


def extract_cpp_methods(header_text: str) -> set[str]:
    # Match declarations like: void set_foo(...), void register_bar(...), void add_profile(...)
    return set(re.findall(r"\b(?:void|bool|float|int|uint32_t|uint8_t)\s+([a-z_][a-z0-9_]*)\s*\(", header_text))


def check_python_to_cpp_bindings(py_files: list[str], cpp_methods: set[str]):
    checked = 0
    missing = []
    for fn in py_files:
        path = os.path.join(COMP_DIR, fn)
        with open(path, "r", encoding="utf-8") as fh:
            tree = ast.parse(fh.read(), filename=path)

        for node in ast.walk(tree):
            # Direct attribute calls on `hub`: hub.set_*(...), hub.add_profile(...), hub.register_*(...)
            if isinstance(node, ast.Attribute) and isinstance(node.value, ast.Name) and node.value.id == "hub":
                checked += 1
                if node.attr not in cpp_methods:
                    missing.append((fn, node.attr))
            # Direct `num.set_key(...)`, `sw.set_key(...)`, `btn.set_key(...)`
            if isinstance(node, ast.Attribute) and isinstance(node.value, ast.Name) and node.value.id in ("num", "sw", "btn"):
                checked += 1
                if node.attr not in cpp_methods:
                    missing.append((fn, f"{node.value.id}.{node.attr}"))
            # String literals in *_DEFS tuples: ("conf_key", "set_foo_sensor")
            if isinstance(node, ast.Tuple) and len(node.elts) == 2:
                elt = node.elts[1]
                if isinstance(elt, ast.Constant) and isinstance(elt.value, str) and elt.value.startswith("set_"):
                    checked += 1
                    if elt.value not in cpp_methods:
                        missing.append((fn, elt.value))

    assert not missing, f"Missing C++ methods referenced by Python codegen: {missing}"
    print(f"BINDINGS OK: {checked} Python->C++ references verified against growbox_controller.h")


def check_enum_parity():
    core_hdr = os.path.join(COMP_DIR, "control_engine.h")
    with open(core_hdr, "r", encoding="utf-8") as fh:
        core_text = fh.read()

    for py_name, enum_name in [("number.py", "SetpointKey"), ("switch.py", "SwitchKey"), ("button.py", "ButtonKey")]:
        m = re.search(rf"enum class {enum_name}\s*:\s*uint8_t\s*\{{([^}}]+)\}}", core_text)
        assert m, f"Could not find enum {enum_name}"
        cpp_vals = set(re.findall(r"\b([A-Z][A-Z0-9_]+)\b", m.group(1)))
        cpp_vals.discard("COUNT")

        with open(os.path.join(COMP_DIR, py_name), "r", encoding="utf-8") as fh:
            py_text = fh.read()
        py_vals = set(re.findall(rf"{enum_name}\.([A-Z][A-Z0-9_]+)", py_text))
        assert py_vals == cpp_vals, f"{enum_name} mismatch: py={sorted(py_vals)} cpp={sorted(cpp_vals)}"
        print(f"ENUM PARITY OK: {enum_name} ({len(cpp_vals)} keys)")


def check_yamls():
    try:
        import yaml
    except ImportError:
        print("YAML CHECK SKIPPED: PyYAML not installed")
        return

    class _Loader(yaml.SafeLoader):
        pass

    _Loader.add_constructor("!secret", lambda loader, node: f"SECRET:{loader.construct_scalar(node)}")
    _Loader.add_constructor("!include", lambda loader, node: f"INCLUDE:{loader.construct_scalar(node)}")

    yamls = [
        os.path.join(ROOT, "examples", "growbox_controller_full.yaml"),
        os.path.join(ROOT, "examples", "growbox_controller_minimal.yaml"),
    ]
    ws_yaml = os.path.join(WORKSPACE_ROOT, "esphome_growbox_controller.yaml")
    if os.path.exists(ws_yaml):
        yamls.append(ws_yaml)
    for yp in yamls:
        assert os.path.exists(yp), f"Missing YAML: {yp}"
        with open(yp, "r", encoding="utf-8") as fh:
            data = yaml.load(fh.read(), Loader=_Loader)
        assert isinstance(data, dict) and "growbox_controller" in data, f"Missing growbox_controller hub in {yp}"
        assert "external_components" in data, f"Missing external_components in {yp}"
        print(f"YAML OK: {os.path.relpath(yp, WORKSPACE_ROOT)}")


def check_domain_agnostic():
    banned = [
        "germinat",
        "seedling",
        "microgreen",
        "vegetat",
        "flower",
        "fruit",
        "harden",
        "herb",
        "pheno",
        "crop",
        "phyto",
        "canopy",
        "sprout",
        "bab8",
    ]
    scan_dirs = [COMP_DIR, os.path.join(ROOT, "examples")]
    hits = []
    files_scanned = 0
    for d in scan_dirs:
        for fn in sorted(os.listdir(d)):
            if not fn.endswith((".py", ".h", ".cpp", ".yaml", ".yml")):
                continue
            path = os.path.join(d, fn)
            files_scanned += 1
            with open(path, "r", encoding="utf-8") as fh:
                lower = fh.read().lower()
            for term in banned:
                if term in lower:
                    hits.append((os.path.relpath(path, ROOT), term))
    assert not hits, f"Found banned domain-specific terms: {hits}"
    print(f"DOMAIN-AGNOSTIC OK: {files_scanned} files scanned, 0 banned terms found")


def main():
    py_files = check_py_compile()
    with open(HEADER_PATH, "r", encoding="utf-8") as fh:
        cpp_methods = extract_cpp_methods(fh.read())
    check_python_to_cpp_bindings(py_files, cpp_methods)
    check_enum_parity()
    check_domain_agnostic()
    check_yamls()
    print("PASS: All schema, binding, enum-parity, domain-agnostic, and YAML checks passed.")


if __name__ == "__main__":
    main()
