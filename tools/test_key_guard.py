# PlatformIO extra script: refuses to build the normal firmware while include/update_key.h holds
# the TEST key, since a Stick on the test key can never take a real update (ARCHITECTURE.md, 12a).
# The test build (m5stick-c-test) is exempt. Set ALLOW_TEST_KEY=1 to build it anyway, as CI does
# until the real key lands.
import os
import re
import sys

Import("env")  # noqa: F821, SCons provides it

header = env.subst("$PROJECT_DIR/include/update_key.h")  # noqa: F821
test = re.search(r"UPDATE_KEY_IS_TEST\s*=\s*(true|false)", open(header).read())
if not test:
    sys.exit(f"test_key_guard: {header} has no UPDATE_KEY_IS_TEST")
if test.group(1) == "true" and env["PIOENV"] != "m5stick-c-test" and os.environ.get("ALLOW_TEST_KEY") != "1":  # noqa: F821
    sys.exit("test_key_guard: include/update_key.h holds the TEST key, so this Stick could never take a real "
             "update. Put the real key in first (ARCHITECTURE.md, 12a, \"Your signing key\"), or set "
             "ALLOW_TEST_KEY=1 for a build that will not be given away.")
