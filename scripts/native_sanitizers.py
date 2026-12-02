"""
native_sanitizers.py — PlatformIO pre-build extra script for env:native.

Builds the native unit tests with AddressSanitizer and
UndefinedBehaviorSanitizer, so a test that writes past an array, reads freed
memory, overflows a signed integer, or shifts a negative value fails instead
of passing by luck.

UBSan is made fatal (-fno-sanitize-recover) so undefined behaviour fails
the test run rather than only printing a warning. Added to both compile and
link flags here because SCons routes -fsanitize into CCFLAGS only when it
comes from build_flags (the same reason native_coverage_linkflags.py exists).

Set NO_SANITIZERS=1 to build without them (e.g. to rule them out when
chasing a toolchain problem).
"""

Import("env")  # noqa: F821 — SCons Import
import os

if not os.environ.get("NO_SANITIZERS"):
    flags = [
        "-fsanitize=address,undefined",
        "-fno-sanitize-recover=undefined",
        "-fno-omit-frame-pointer",
    ]
    env.Append(CCFLAGS=flags + ["-g"], LINKFLAGS=flags)
