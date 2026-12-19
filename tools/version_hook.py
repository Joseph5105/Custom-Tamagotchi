# PlatformIO extra script: builds version.txt into the firmware as FW_VERSION (10300) and
# FW_VERSION_NAME ("1.3.0"). A changed version.txt changes the defines, so everything rebuilds.
# The test build alone takes TAMA_FW_VERSION=1.3.0 in place of version.txt, for ota_check.py's images.
import os
import sys

Import("env")  # noqa: F821, SCons provides it

sys.path.insert(0, env.subst("$PROJECT_DIR/tools"))  # noqa: F821
import fw_version  # noqa: E402

override = os.environ.get("TAMA_FW_VERSION") if env["PIOENV"] == "m5stick-c-test" else None  # noqa: F821
try:
    if override:
        name, number = fw_version.parse(override)
    else:
        name, number = fw_version.read(env.subst("$PROJECT_DIR/version.txt"))  # noqa: F821
except ValueError as e:
    sys.exit(f"version_hook: {e}")
env.Append(CPPDEFINES=[("FW_VERSION", number), ("FW_VERSION_NAME", env.StringifyMacro(name))])  # noqa: F821
