# PlatformIO extra script: builds version.txt into the firmware as FW_VERSION (10300) and
# FW_VERSION_NAME ("1.3.0"). A changed version.txt changes the defines, so everything rebuilds.
import sys

Import("env")  # noqa: F821, SCons provides it

sys.path.insert(0, env.subst("$PROJECT_DIR/tools"))  # noqa: F821
import fw_version  # noqa: E402

try:
    name, number = fw_version.read(env.subst("$PROJECT_DIR/version.txt"))  # noqa: F821
except ValueError as e:
    sys.exit(f"version_hook: {e}")
env.Append(CPPDEFINES=[("FW_VERSION", number), ("FW_VERSION_NAME", env.StringifyMacro(name))])  # noqa: F821
