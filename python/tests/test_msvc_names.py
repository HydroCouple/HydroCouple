"""
No name in the Cython sources is a keyword of Microsoft's compiler.

Cython copies attribute and variable names into the C++ it writes. MSVC
reserves some with a single leading underscore, so ``_sptr`` as a field name
compiled everywhere but on Windows.
"""

import re
from pathlib import Path

import pytest

SOURCE_DIR = Path(__file__).resolve().parent.parent / "_hydrocouple"
SOURCES = sorted([*SOURCE_DIR.glob("*.pyx"), *SOURCE_DIR.glob("*.pxd")])

#: Microsoft-specific keywords in the one-underscore spelling it also accepts.
KEYWORDS = """asm assume based cdecl declspec except fastcall finally
    forceinline identifier if_exists if_not_exists inline int8 int16 int32
    int64 leave multiple_inheritance ptr32 ptr64 single_inheritance sptr
    stdcall super try unaligned uptr uuidof vectorcall virtual_inheritance
    w64""".split()
RESERVED = re.compile(rf"\b_(?:{'|'.join(KEYWORDS)})\b")


@pytest.mark.skipif(not SOURCES, reason="needs the Cython sources")
def test_no_name_is_an_msvc_keyword():
    found = [f"{path.name}:{number}: {match.group()}"
             for path in SOURCES
             for number, line in enumerate(
                 path.read_text(encoding="utf-8").splitlines(), 1)
             for match in RESERVED.finditer(line)]
    assert not found, found
