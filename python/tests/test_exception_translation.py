"""
Every interface method the bindings call is declared ``except +``.

A C++ exception that reaches a call Cython was not told about ends the
interpreter (``std::terminate``); with ``except +`` it becomes a Python
exception instead. The interface headers allow an implementation to throw
from most methods, so the declaration files (``*.pxd``) mark every method
of every interface class, and this test keeps a new declaration from
leaving the mark off.
"""

import re
from pathlib import Path

import pytest

DECLARATIONS = sorted(
    (Path(__file__).parent.parent / "_hydrocouple").glob("*.pxd"))

#: An interface class: ``IModelComponent``, ``ITimeSpan``, ...
INTERFACE = re.compile(r"I[A-Z]\w*$")


def methods(path: Path):
    """``(line number, class, declaration)`` for each method declared in an
    interface ``cppclass`` of the file, a declaration that runs over several
    lines joined into one."""
    cls, cls_indent, pending, start = None, 0, None, 0
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#")[0].rstrip()
        text = line.strip()
        if not text:
            continue
        indent = len(line) - len(line.lstrip())
        opened = re.match(r"\s*cdef cppclass (\w+)", line)
        if opened:
            cls, cls_indent, pending = opened.group(1), indent, None
            continue
        if cls is None:
            continue
        if indent <= cls_indent:
            cls, pending = None, None
            continue
        if pending is None:
            pending, start = text, number
        else:
            pending += " " + text
        if pending.count("(") > pending.count(")"):
            continue
        declaration, pending = pending, None
        if "(" in declaration and INTERFACE.match(cls):
            yield start, cls, declaration


def test_the_declaration_files_are_there():
    names = {p.name for p in DECLARATIONS}
    assert {"_core.pxd", "_spatial.pxd", "_temporal.pxd"} <= names
    total = sum(1 for path in DECLARATIONS for _ in methods(path))
    assert total > 300


@pytest.mark.parametrize("path", DECLARATIONS, ids=lambda p: p.name)
def test_every_interface_method_translates_cpp_exceptions(path):
    unguarded = [f"{path.name}:{number}: {cls}: {declaration}"
                 for number, cls, declaration in methods(path)
                 if not re.search(r"\bexcept \+", declaration)]
    assert not unguarded, (
        "declare these `except +` (`except + nogil const` on a const "
        "method):\n" + "\n".join(unguarded))
