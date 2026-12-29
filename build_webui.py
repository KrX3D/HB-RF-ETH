import gzip
import os
import shutil
import subprocess
import sys

Import("env")

WEBUI_DIR = os.path.join(env.subst("$PROJECT_DIR"), "webui")
DIST_DIR = os.path.join(WEBUI_DIR, "dist")

# Embedded as <name>.gz, see platformio.ini, src/CMakeLists.txt and src/webui.cpp
EXPECTED_FILES = ["favicon.ico", "index.html", "main.css", "main.js"]


def fail(message):
    sys.stderr.write("Web UI build failed: %s\n" % message)
    env.Exit(1)


def build_web():
    npm = shutil.which("npm")
    if npm is None:
        fail("npm not found. Install Node.js 22.12 or newer.")
    if not os.path.isdir(os.path.join(WEBUI_DIR, "node_modules", "@rsbuild")):
        fail("dependencies are missing. Run 'npm ci --include=dev --ignore-scripts' in webui/ (Node.js 22.12 or newer).")

    # Never embed files of an earlier build
    shutil.rmtree(DIST_DIR, ignore_errors=True)

    print("Building web UI...")
    if subprocess.call([npm, "run", "build"], cwd=WEBUI_DIR) != 0:
        fail("'npm run build' failed, see above. It needs Node.js 22.12 or newer.")

    files = sorted(os.listdir(DIST_DIR)) if os.path.isdir(DIST_DIR) else []
    if files != EXPECTED_FILES:
        fail("expected %s in webui/dist, found %s." % (EXPECTED_FILES, files))

    for name in files:
        path = os.path.join(DIST_DIR, name)
        with open(path, "rb") as source:
            # mtime=0: the same input gives the same bytes
            data = gzip.compress(source.read(), 9, mtime=0)
        with open(path + ".gz", "wb") as target:
            target.write(data)


build_web()
