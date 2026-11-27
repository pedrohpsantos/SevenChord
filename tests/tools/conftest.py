"""Shared setup for the tests of the helper tools in tools/.

The tools import third-party packages that are only needed on the bench (bleak for Bluetooth,
winrt for the Windows synthesizer). The tests exercise the pure logic, so those packages are
replaced by empty stand-ins when they are not installed (as on a CI runner).
"""

import sys
import types
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parents[2] / "tools"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

try:
    import bleak  # noqa: F401
except ImportError:
    stub = types.ModuleType("bleak")
    stub.BleakClient = object
    stub.BleakScanner = object
    sys.modules["bleak"] = stub
