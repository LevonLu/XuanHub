# build_python_stdlib_zip.py — 把随包分发的 Python 标准库源码预编译为单个字节码 zip
#
# 用法（由 package_portable.ps1 用随包的那个 python.exe 调用）：
#   python -I -B build_python_stdlib_zip.py <staging/Lib> <输出 pythonXY.zip>
#
# 解释器启动时把 <prefix>/pythonXY.zip 排在 Lib/ 之前，因此 worker、doctor 与
# 子任务进程都不必每次启动重新编译标准库。
#
# 收录规则：Lib 顶层的 .py，以及顶层包目录（含 __init__.py）下的全部 .py；
# site-packages 这类非包目录和数据文件不动。编入 zip 的散装源码随后删除。
#
# 产物只含 .pyc。归档名与代码对象里的源文件名（co_filename，traceback 会显示它）
# 都是相对 Lib 目录的名字，不嵌入打包机的任何目录。这里不用 PyZipFile.writepy：
# 它拿源文件的磁盘路径当 co_filename，还会复用源码旁已有的缓存字节码。
#
# 单个文件有语法错误时保留其散装源码。发布前失败可以回退，但必须清理半成品；
# 发布后清理源码失败时中止打包，因为散装源码可能已经部分删除。
from __future__ import annotations

import marshal
import os
import py_compile
import stat
import sys
import tempfile
import zipfile

# .pyc 头部固定 16 字节（magic 4 字节、flags 4 字节、mtime 或源码哈希，Python 3.7 起）。
_PYC_HEADER_SIZE = 16


class InvalidStage(ValueError):
    """目录或归档路径不符合打包约定。"""


class LooseSourcesKept(RuntimeError):
    """发布前失败，散装源码完整，可以继续打包。"""


class IncompleteCleanup(RuntimeError):
    """未能清理半成品或已编入归档的散装源码。"""


def _plain_mode(path: str) -> int:
    """返回普通文件或目录的模式，拒绝链接和 Windows 重解析点。"""
    try:
        info = os.lstat(path)
    except FileNotFoundError:
        return 0
    if (stat.S_ISLNK(info.st_mode)
            or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT):
        raise InvalidStage("staging contains a symbolic link or reparse point")
    return info.st_mode


def _require_absent(output: str) -> None:
    try:
        os.lstat(output)
    except FileNotFoundError:
        return
    raise InvalidStage("output zip and its .partial file must be absent")


def _validate_stage(lib_dir: str, output: str) -> None:
    stage = os.path.dirname(lib_dir)
    expected = os.path.join(stage, "python%d%d.zip" % sys.version_info[:2])
    if os.path.basename(lib_dir) != "Lib" or os.path.normcase(output) != os.path.normcase(expected):
        raise InvalidStage("expected staged Lib and its sibling pythonXY.zip for this interpreter")
    if (not stat.S_ISDIR(_plain_mode(stage))
            or os.path.normcase(os.path.realpath(stage, strict=True)) != os.path.normcase(stage)
            or not stat.S_ISDIR(_plain_mode(lib_dir))
            or not stat.S_ISREG(_plain_mode(os.path.join(lib_dir, "os.py")))):
        raise InvalidStage("expected a real staging directory with Lib/os.py")

    for marker in ("XuanHub.exe", "barplugin.dll", "python.exe"):
        if not stat.S_ISREG(_plain_mode(os.path.join(stage, marker))):
            raise InvalidStage(f"staging is missing the regular file {marker}")
    executable = os.path.join(stage, "python.exe")
    if os.path.normcase(os.path.abspath(sys.executable)) != os.path.normcase(executable):
        raise InvalidStage("run the builder with staging's python.exe")

    _require_absent(output)
    _require_absent(output + ".partial")


def _stdlib_sources(lib_dir: str) -> list[tuple[str, str]]:
    """返回 (源码绝对路径, 归档名) 列表，归档名相对 Lib 目录、使用 / 分隔。"""
    def raise_walk_error(error: OSError) -> None:
        raise error

    sources: list[tuple[str, str]] = []
    for entry in sorted(os.listdir(lib_dir)):
        if entry in ("site-packages", "__pycache__"):
            continue
        path = os.path.join(lib_dir, entry)
        mode = _plain_mode(path)
        if stat.S_ISREG(mode) and entry.endswith(".py"):
            sources.append((path, entry[:-3] + ".pyc"))
        elif stat.S_ISDIR(mode) and stat.S_ISREG(_plain_mode(os.path.join(path, "__init__.py"))):
            for root, dirs, files in os.walk(path, onerror=raise_walk_error):
                dirs[:] = sorted(name for name in dirs if name != "__pycache__")
                for name in dirs:
                    _plain_mode(os.path.join(root, name))
                for name in sorted(files):
                    source = os.path.join(root, name)
                    if name.endswith(".py") and stat.S_ISREG(_plain_mode(source)):
                        relative = os.path.relpath(root, lib_dir)
                        sources.append((source,
                                        "%s/%s.pyc" % (relative.replace("\\", "/"), name[:-3])))
    return sources


def misplaced_sources(archive_path: str) -> list[str]:
    """返回 co_filename 与归档名不一致的条目。"""
    misplaced: list[str] = []
    with zipfile.ZipFile(archive_path) as archive:
        for name in archive.namelist():
            code = marshal.loads(archive.read(name)[_PYC_HEADER_SIZE:])
            if code.co_filename.replace("\\", "/") != name[:-1]:
                misplaced.append("%s -> %s" % (name, code.co_filename))
    return misplaced


def _compile_sources(sources: list[tuple[str, str]], archive: zipfile.ZipFile) -> list[str]:
    compiled: list[str] = []
    with tempfile.TemporaryDirectory(prefix="xuanhub-stdlib-zip-") as scratch:
        cache = os.path.join(scratch, "module.pyc")
        for source, arcname in sources:
            try:
                # co_filename 记成对应的源码名（去掉 c），与普通 pyc 的习惯一致。
                py_compile.compile(
                    source, cache, dfile=arcname[:-1], doraise=True, optimize=0,
                    invalidation_mode=py_compile.PycInvalidationMode.CHECKED_HASH)
            except py_compile.PyCompileError as error:
                if not isinstance(error.exc_value, SyntaxError):
                    raise
                # zip 里不放源码；该模块继续从散装源码加载。
                print("kept uncompiled source: %s (%s)" % (arcname, error.exc_type_name),
                      file=sys.stderr)
                continue
            with open(cache, "rb") as handle:
                archive.writestr(arcname, handle.read())
            compiled.append(source)
    return compiled


def _remove_loose_sources(lib_dir: str, compiled: list[str]) -> None:
    directories: set[str] = set()
    for source in compiled:
        os.remove(source)
        parent = os.path.dirname(source)
        while parent != lib_dir:
            directories.add(parent)
            parent = os.path.dirname(parent)

    # 只检查可能因删除源码而变空的目录，自底向上清理。
    for directory in sorted(directories, key=lambda path: path.count(os.sep), reverse=True):
        if not os.listdir(directory):
            os.rmdir(directory)


def _failure_reason(error: Exception) -> str:
    # OSError 自带的文件名可能是打包机上的绝对路径。
    if isinstance(error, OSError) and error.strerror:
        return error.strerror
    return type(error).__name__


def build(lib_dir: str, output: str) -> int:
    """生成 zip 并删除已编入的散装源码，返回 zip 条目数。失败时抛出异常。"""
    lib_dir = os.path.abspath(lib_dir)
    output = os.path.abspath(output)
    _validate_stage(lib_dir, output)
    partial = output + ".partial"
    created_partial = False
    try:
        sources = _stdlib_sources(lib_dir)
        with open(partial, "xb") as handle:
            created_partial = True
            with zipfile.ZipFile(handle, "w", compression=zipfile.ZIP_DEFLATED) as archive:
                compiled = _compile_sources(sources, archive)
        if misplaced_sources(partial):
            raise ValueError("bytecode records a path outside the archive")
        _require_absent(output)
        # Windows 上 rename 不会覆盖已存在的目标。
        os.rename(partial, output)
    except Exception as error:
        if created_partial:
            try:
                os.remove(partial)
            except FileNotFoundError:
                pass
            except OSError as cleanup_error:
                raise IncompleteCleanup(
                    "could not remove partial stdlib zip: " + _failure_reason(cleanup_error)
                ) from cleanup_error
        if isinstance(error, InvalidStage):
            raise
        # 仅在能确认没有归档和半成品时，允许使用未改动的散装源码。
        _require_absent(output)
        _require_absent(partial)
        raise LooseSourcesKept(_failure_reason(error)) from error

    try:
        _remove_loose_sources(lib_dir, compiled)
    except Exception as error:
        raise IncompleteCleanup(
            "stdlib zip published, loose source cleanup failed: " + _failure_reason(error)
        ) from error
    return len(compiled)


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: build_python_stdlib_zip.py <Lib dir> <output zip>", file=sys.stderr)
        return 2
    lib_dir, output = sys.argv[1], sys.argv[2]
    try:
        entries = build(lib_dir, output)
        size_mb = os.path.getsize(output) / 1048576
        print("stdlib zip: %s, %d module(s), %.2f MB, %d loose source(s) removed" % (
            os.path.basename(output), entries, size_mb, entries))
    except InvalidStage as error:
        print("refusing: %s" % error, file=sys.stderr)
        return 2
    except LooseSourcesKept as error:
        print("error: stdlib zip generation failed, loose sources kept: %s" % error,
              file=sys.stderr)
        return 1
    except IncompleteCleanup as error:
        print("error: %s" % error, file=sys.stderr)
        return 3
    except Exception as error:
        print("error: stdlib zip staging failed: %s" % _failure_reason(error), file=sys.stderr)
        return 3
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
