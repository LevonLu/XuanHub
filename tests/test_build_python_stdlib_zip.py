# test_build_python_stdlib_zip.py — 随包标准库字节码 zip 生成规则的回归测试
import contextlib
import importlib.util
import io
import marshal
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
import zipfile


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "build_python_stdlib_zip", ROOT / "scripts" / "build_python_stdlib_zip.py")
BUILDER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BUILDER)

PACKAGE = "_xuanhub_zip_sample"
LEAF = "_xuanhub_zip_leaf"
COMPILED = ["os.py", PACKAGE + "/__init__.py", PACKAGE + "/mod.py",
            LEAF + "/__init__.py", LEAF + "/inner/__init__.py"]
EXPECTED_ENTRIES = sorted(name[:-3] + ".pyc" for name in COMPILED)
UNTOUCHED = [PACKAGE + "/data.txt", "site-packages/example.py"]
STAGE_CONTENTS = ["Lib", "XuanHub.exe", "barplugin.dll", "python.exe"]
ZIP_NAME = "python%d%d.zip" % sys.version_info[:2]


@contextlib.contextmanager
def _working_directory(path):
    previous = os.getcwd()
    os.chdir(path)
    try:
        yield
    finally:
        os.chdir(previous)


def _write(root, relative, text):
    target = root / relative
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(text, encoding="utf-8")


def _layout(root):
    return sorted(path.relative_to(root).as_posix()
                  for path in root.rglob("*") if path.is_file())


def _directories(root):
    return sorted(path.relative_to(root).as_posix()
                  for path in root.rglob("*") if path.is_dir())


def _run_main(lib_dir, output):
    stderr = io.StringIO()
    argv = ["build_python_stdlib_zip.py", str(lib_dir), str(output)]
    with mock.patch.object(sys, "argv", argv):
        with contextlib.redirect_stderr(stderr):
            status = BUILDER.main()
    return status, stderr.getvalue()


class BuildPythonStdlibZipTests(unittest.TestCase):
    def setUp(self):
        self._temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self._temporary.cleanup)
        base = Path(self._temporary.name)
        self.stage = base.resolve() / "bundle" / "staging"
        self.stage.mkdir(parents=True)
        self.lib = self.stage / "Lib"
        self.work = base / "unrelated-working-directory"
        self.work.mkdir()
        self.output = self.stage / ZIP_NAME
        self.partial = self.stage / (ZIP_NAME + ".partial")
        self.interpreter = sys.executable
        for name in STAGE_CONTENTS[1:]:
            (self.stage / name).touch()
        executable = mock.patch.object(sys, "executable", str(self.stage / "python.exe"))
        executable.start()
        self.addCleanup(executable.stop)
        self._write_sources()

    def _write_sources(self):
        _write(self.lib, "os.py", "MARK = 'os'\n")
        _write(self.lib, PACKAGE + "/__init__.py", "INIT = True\n")
        _write(self.lib, PACKAGE + "/mod.py", "def divide(zero):\n    return 1 / zero\n")
        # 只含 .py 的包：源码编走后连同它的子包目录一起腾空。
        _write(self.lib, LEAF + "/__init__.py", "LEAF = True\n")
        _write(self.lib, LEAF + "/inner/__init__.py", "INNER = True\n")
        for relative, text in zip(UNTOUCHED, ("kept\n", "NAME = 'example'\n")):
            _write(self.lib, relative, text)

    def _build(self, relative):
        # 打包脚本传来的路径跟随调用方的工作目录，可能相对也可能绝对；两种写法结果必须相同，
        # 且与调用方的工作目录无关，所以统一在一个无关的目录里调用。
        if relative:
            lib_arg = os.path.relpath(self.lib, self.work)
            output_arg = os.path.relpath(self.output, self.work)
        else:
            lib_arg, output_arg = str(self.lib), str(self.output)
        with _working_directory(self.work):
            return BUILDER.build(lib_arg, output_arg)

    def _assert_archive_is_self_contained(self, expected):
        with zipfile.ZipFile(self.output) as archive:
            self.assertEqual(sorted(archive.namelist()), expected)
            for name in archive.namelist():
                # 字节码记录的源文件名就是归档名去掉 c：相对 zip 根目录，不含任何本机路径。
                code = marshal.loads(archive.read(name)[16:])
                self.assertEqual(code.co_filename.replace("\\", "/"), name[:-1])
        self.assertEqual(BUILDER.misplaced_sources(str(self.output)), [])

    def test_archive_holds_only_lib_relative_names(self):
        for relative in (False, True):
            with self.subTest(relative_paths=relative):
                if relative:
                    self.output.unlink()
                    self._write_sources()
                self.assertEqual(self._build(relative), len(EXPECTED_ENTRIES))

                self._assert_archive_is_self_contained(EXPECTED_ENTRIES)
                # 只有编入 zip 的源码被删；数据文件与非包目录保持原样，旁边不留半成品。
                self.assertEqual(_layout(self.lib), sorted(UNTOUCHED))
                # 腾空的子包目录一并清掉；仍有数据文件的目录保留。
                self.assertEqual(_directories(self.lib), [PACKAGE, "site-packages"])
                self.assertEqual(sorted(path.name for path in self.lib.parent.iterdir()),
                                 sorted(STAGE_CONTENTS + [ZIP_NAME]))

    def test_interpreter_imports_from_archive_with_clean_traceback(self):
        self._build(relative=False)
        # zipimport 实际加载的是 zip 里的字节码；traceback 里的文件名相对 zip 根目录。
        script = (
            "import sys\n"
            "sys.path.insert(0, sys.argv[1])\n"
            "import %s as package\n"
            "import %s.mod as module\n"
            "print(package.INIT, module.divide.__code__.co_filename.replace(chr(92), '/'))\n"
            "module.divide(0)\n" % (PACKAGE, PACKAGE))
        completed = subprocess.run(
            [self.interpreter, "-I", "-B", "-c", script, str(self.output)],
            capture_output=True, text=True, timeout=60)
        self.assertEqual(completed.returncode, 1, completed.stderr)
        self.assertIn("True %s/mod.py" % PACKAGE, completed.stdout)
        stderr = completed.stderr.replace("\\", "/")
        self.assertIn('File "%s/mod.py", line 2, in divide' % PACKAGE, stderr)
        self.assertIn("ZeroDivisionError", stderr)
        self.assertNotIn("unrelated-working-directory", stderr)

    def test_uncompilable_source_stays_loose(self):
        _write(self.lib, "broken.py", "def (:\n")
        stderr = io.StringIO()
        with contextlib.redirect_stderr(stderr):
            entries = self._build(relative=False)
        # 语法错误的文件不进 zip，散装源码留在包里照常可导入；其余模块不受影响。
        self.assertEqual(entries, len(EXPECTED_ENTRIES))
        self.assertIn("kept uncompiled source: broken.pyc (SyntaxError)", stderr.getvalue())
        self._assert_archive_is_self_contained(EXPECTED_ENTRIES)
        self.assertEqual(_layout(self.lib), sorted(UNTOUCHED + ["broken.py"]))

    def test_failed_build_keeps_sources_and_leaves_no_archive(self):
        sources = _layout(self.lib)
        # 最后一个源码读不出来时，已经完成大部分编译，但尚未发布。
        real_compile = BUILDER.py_compile.compile
        pending = [len(EXPECTED_ENTRIES) - 1]

        def flaky_compile(*args, **kwargs):
            if pending[0] == 0:
                raise OSError("source unreadable")
            pending[0] -= 1
            return real_compile(*args, **kwargs)

        with mock.patch.object(BUILDER.py_compile, "compile", side_effect=flaky_compile):
            status, stderr = _run_main(self.lib, self.output)
        self.assertEqual(status, 1)
        self.assertIn("loose sources kept", stderr)
        self.assertEqual(_layout(self.lib), sources)
        self.assertEqual(sorted(path.name for path in self.stage.iterdir()), sorted(STAGE_CONTENTS))

    def test_partial_cleanup_failure_is_fatal(self):
        real_remove = os.remove

        def locked_partial(path):
            if Path(path) == self.partial:
                raise PermissionError(13, "sharing violation", path)
            real_remove(path)

        with (mock.patch.object(BUILDER.py_compile, "compile", side_effect=OSError()),
              mock.patch.object(BUILDER.os, "remove", side_effect=locked_partial)):
            status, stderr = _run_main(self.lib, self.output)
        self.assertEqual(status, 3)
        self.assertIn("could not remove partial stdlib zip: sharing violation", stderr)
        self.assertNotIn("loose sources kept", stderr)
        self.assertTrue(self.partial.is_file())
        self.assertFalse(self.output.exists())
        self.assertEqual(_layout(self.lib), sorted(COMPILED + UNTOUCHED))

    def test_loose_source_cleanup_failure_after_one_deletion_is_fatal(self):
        first_source = LEAF + "/__init__.py"
        locked_source = LEAF + "/inner/__init__.py"
        real_remove = os.remove

        def locked_file(path):
            if Path(path) == self.lib / locked_source:
                raise PermissionError(13, "sharing violation", path)
            real_remove(path)

        with mock.patch.object(BUILDER.os, "remove", side_effect=locked_file):
            status, stderr = _run_main(self.lib, self.output)
        self.assertEqual(status, 3)
        self.assertIn("published, loose source cleanup failed: sharing violation", stderr)
        self.assertNotIn(str(self.stage), stderr)
        self.assertNotIn("loose sources kept", stderr)
        self._assert_archive_is_self_contained(EXPECTED_ENTRIES)
        self.assertFalse(self.partial.exists())
        self.assertEqual(_layout(self.lib), sorted(set(COMPILED + UNTOUCHED) - {first_source}))

    def _assert_refused(self, lib_dir, output):
        with self.assertRaises(BUILDER.InvalidStage):
            BUILDER.build(str(lib_dir), str(output))
        status, stderr = _run_main(lib_dir, output)
        self.assertEqual(status, 2)
        self.assertIn("refusing", stderr)

    def test_output_must_be_the_versioned_zip_next_to_lib(self):
        for choice in ("python999.zip", "python-unrelated.zip", "missing/" + ZIP_NAME):
            with self.subTest(choice=choice):
                output = self.stage / choice
                self._assert_refused(self.lib, output)
                self.assertFalse(output.exists())
        unrelated_zip = self.work / ZIP_NAME
        unrelated_zip.write_bytes(b"keep")
        self._assert_refused(self.lib, unrelated_zip)
        self.assertEqual(unrelated_zip.read_bytes(), b"keep")
        self.assertEqual(_layout(self.lib), sorted(COMPILED + UNTOUCHED))

    def test_existing_output_or_partial_is_refused_and_preserved(self):
        for dest in (self.output, self.partial):
            with self.subTest(dest=dest.name):
                dest.write_bytes(b"keep")
                self._assert_refused(self.lib, self.output)
                self.assertEqual(dest.read_bytes(), b"keep")
                dest.unlink()
        self.assertEqual(_layout(self.lib), sorted(COMPILED + UNTOUCHED))

    def test_only_staging_with_the_bundle_markers_and_its_interpreter_is_accepted(self):
        other_lib = self.stage / "OtherLib"
        _write(other_lib, "os.py", "MARK = 'os'\n")
        self._assert_refused(other_lib, self.output)
        self.assertEqual(_layout(other_lib), ["os.py"])
        for marker in ("XuanHub.exe", "barplugin.dll", "python.exe", "Lib/os.py"):
            with self.subTest(marker=marker):
                path = self.stage / marker
                data = path.read_bytes()
                path.unlink()
                self._assert_refused(self.lib, self.output)
                path.write_bytes(data)
        with mock.patch.object(sys, "executable", self.interpreter):
            self._assert_refused(self.lib, self.output)
        self.assertEqual(_layout(self.lib), sorted(COMPILED + UNTOUCHED))

    def _link_directory(self, link, target):
        if sys.platform == "win32":
            completed = subprocess.run(
                ["cmd.exe", "/d", "/c", "mklink", "/J", str(link), str(target)],
                capture_output=True, timeout=60)
            self.assertEqual(completed.returncode, 0, completed.stderr)
        else:
            link.symlink_to(target, target_is_directory=True)

    def test_linked_lib_cannot_escape_staging(self):
        outside_lib = self.work / "Lib"
        self.lib.rename(outside_lib)
        self._link_directory(self.lib, outside_lib)
        self._assert_refused(self.lib, self.output)
        self.assertEqual(_layout(outside_lib), sorted(COMPILED + UNTOUCHED))
        self.assertFalse(self.output.exists())

    def test_junction_in_staging_ancestors_is_refused(self):
        alias = self.work / "alias"
        self._link_directory(alias, self.stage.parent)
        linked_stage = alias / self.stage.name
        with mock.patch.object(sys, "executable", str(linked_stage / "python.exe")):
            self._assert_refused(linked_stage / "Lib", linked_stage / ZIP_NAME)
        self.assertEqual(_layout(self.lib), sorted(COMPILED + UNTOUCHED))
        self.assertFalse(self.output.exists())

    def test_linked_nested_package_cannot_escape_staging(self):
        outside = self.work / "source"
        _write(outside, "protected.py", "KEEP = True\n")
        self._link_directory(self.lib / PACKAGE / "linked", outside)
        self._assert_refused(self.lib, self.output)
        self.assertEqual(_layout(outside), ["protected.py"])
        self.assertFalse(self.output.exists())


if __name__ == "__main__":
    unittest.main()
