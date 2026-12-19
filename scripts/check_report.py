#!/usr/bin/env python3
"""Checks the problem report (docs/PROBLEM_REPORTS.md) on one platform, with no disc: the game makes a
report (verdite1 --make-report) of files planted in its user folder, and the zip and the issue form's
link are checked: what must be in it, what must stay out (the message key, the coop id), the player's
home folder and name taken out, the link GitHub's form and short enough. CI runs it on each platform.

  check_report.py desktop BINARY   Linux, macOS or Windows: the game binary on this machine
  check_report.py android APK      the emulator or phone adb reaches; also the zip's copy into Downloads
  check_report.py ios APP          the booted iOS simulator (xcrun simctl); also the zip in Documents

The game's user folder is a scratch one on Linux (XDG_DATA_HOME); on the Mac and Windows the real one
is used, so only where CI is set: a CI runner is thrown away. A phone's is the app's own.
"""
import argparse
import getpass
import io
import os
import plistlib
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import zipfile
from pathlib import Path

FORM = "https://github.com/verdite-project/verdite1/issues/new?"
LINK_MOST = 8000
SECRET = "REPORT-CHECK-SECRET"   # in the files that must stay out of a report
SAVE_CARD = "BISLPS-00017KF"
SAVE_BYTES = bytes(range(256)) * 160   # a card's 40960 bytes
CRASH_FOLDER = "crashes/crash-report-check"
ANDROID_PACKAGE = "io.github.voicedrew11.verdite1"
RUN_SECONDS = 120


class Failed(Exception):
    pass


def check(condition, what):
    if not condition:
        raise Failed(what)


# ---- the game's report lines (libverdite/include/verdite/report_lines.h) ----

def unescape(value):
    out, i = [], 0
    while i < len(value):
        if value[i] == "\\" and i + 1 < len(value):
            out.append("\n" if value[i + 1] == "n" else value[i + 1])
            i += 2
        else:
            out.append(value[i])
            i += 1
    return "".join(out)


def report_lines(text):
    said = {}
    for line in text.splitlines():
        line = line.rstrip("\r")
        if not line.startswith("@"):
            continue
        key, _, value = line[1:].partition(" ")
        said.setdefault(key, unescape(value))
    return said


def made(said, output):
    check("error" not in said, f"the game said: {said.get('error')}")
    check("done" in said and "report-zip" in said and "report-url" in said,
          "the game did not say what it made:\n" + output[-4000:])
    return said


# ---- the files planted, and the zip they make ----

def planted(home):
    """Relative path -> bytes. The log names the home folder, which the report must take out."""
    log = f"report check: the game ran from {home}{os.sep}Games by {getpass.getuser()}\n" if home else "report check\n"
    return {
        "settings.json": b'{"report_check": true}\n',
        "kf.log": log.encode(),
        f"{CRASH_FOLDER}/report.txt": b"report check: a crash\n",
        f"{CRASH_FOLDER}/kf.log": b"report check: the crashed run's log\n",
        SAVE_CARD: SAVE_BYTES,
        "message_key": SECRET.encode(),
        "coop.id": SECRET.encode(),
    }


def plant(folder):
    for name, data in planted(home_folder()).items():
        path = Path(folder) / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def home_folder():
    return os.environ.get("USERPROFILE") if os.name == "nt" else os.path.expanduser("~")


def check_zip(data, home):
    archive = zipfile.ZipFile(io.BytesIO(data))
    names = archive.namelist()
    for name in ("README.txt", "system.txt", "environment.txt", "game.txt", "settings.json", "logs/kf.log",
                 "crash/report.txt", "crash/kf.log", f"saves/{SAVE_CARD}"):
        check(name in names, f"{name} is not in the zip: {names}")
    check(archive.read(f"saves/{SAVE_CARD}") == SAVE_BYTES, "the save is not as it was")
    for name in names:
        check("message_key" not in name and "coop.id" not in name, f"{name} must not be in a report")
        check(SECRET.encode() not in archive.read(name), f"{name} holds what must stay out of a report")
    system = archive.read("system.txt").decode()
    for fact in ("System: ", "CPU: ", "Memory: "):
        check(fact in system, f"system.txt has no '{fact}':\n{system}")
    if home:
        log = archive.read("logs/kf.log").decode()
        texts = [archive.read(n).decode(errors="replace") for n in names if n.endswith((".txt", ".json", ".log"))]
        check(all(home not in text for text in texts), "the home folder is in the zip")
        check(f"~{os.sep}Games by <user>" in log, f"the log's home folder and name were not taken out:\n{log}")
    return names


def check_link(url, zip_name, home):
    check(url.startswith(FORM), f"not the repository's form: {url[:200]}")
    check(len(url) <= LINK_MOST, f"the link is {len(url)} bytes, past {LINK_MOST}")
    query = urllib.parse.parse_qs(urllib.parse.urlsplit(url).query)
    check(query.get("template") == ["report.yml"], "the link does not name report.yml")
    check(f"Report file: {zip_name}" in query.get("details", [""])[0], "the link's Details do not name the zip")
    if home:
        check(home not in urllib.parse.unquote(url), "the home folder is in the link")


def run(command, env=None, timeout=RUN_SECONDS):
    done = subprocess.run(command, env=env, capture_output=True, text=True, errors="replace", timeout=timeout)
    return done.returncode, done.stdout + done.stderr


# ---- the platforms ----

def desktop(binary):
    env = dict(os.environ)
    scratch = None
    if sys.platform.startswith("linux"):
        scratch = tempfile.mkdtemp(prefix="report-check-")
        env["XDG_DATA_HOME"] = scratch
    elif not os.environ.get("CI"):
        raise Failed("this would plant files in your own user folder: run it where CI is set, or on Linux")
    try:
        _, output = run([binary, "--data-status"], env)
        folder = report_lines(output).get("user-folder")
        check(folder, "the game named no user folder:\n" + output)
        plant(folder)
        home = home_folder()
        crash = str(Path(folder) / CRASH_FOLDER)
        code, output = run([binary, "--make-report", crash], env)
        said = made(report_lines(output), output)
        check(code == 0, f"--make-report ended with {code}")
        zip_path = Path(said["report-zip"])
        check(zip_path.parent == Path(folder) / "reports", f"the zip is not in the user folder's reports: {zip_path}")
        names = check_zip(zip_path.read_bytes(), home)
        check_link(said["report-url"], zip_path.name, home)
        return f"{len(names)} files, a {len(said['report-url'])}-byte link"
    finally:
        if scratch:
            shutil.rmtree(scratch, ignore_errors=True)


def adb(*args, timeout=RUN_SECONDS):
    code, output = run(["adb", *args], timeout=timeout)
    check(code == 0, f"adb {' '.join(args)}: {output}")
    return output


def android_run(args):
    """The app started with `args`, until its report lines say it is done; what it said."""
    adb("shell", "am", "force-stop", ANDROID_PACKAGE)
    adb("logcat", "-c")
    # Quoted for the phone's shell, which would split them into am's own options.
    adb("shell", "am", "start", "-n", f"{ANDROID_PACKAGE}/.VerditeActivity", "-e", "args", f"'{args}'")
    deadline = time.monotonic() + RUN_SECONDS
    while time.monotonic() < deadline:
        output = adb("logcat", "-d", "-v", "raw", "-s", "Verdite1:I")
        said = report_lines(output)
        if "done" in said or "error" in said:
            return said, output
        time.sleep(2)
    raise Failed(f"the app did not finish '{args}':\n" + adb("logcat", "-d", "-t", "200")[-6000:])


def android(apk):
    adb("install", "-r", "-g", apk, timeout=300)
    # A first report, of nothing yet, says where the user folder is: <folder>/reports/<zip>.
    said, output = android_run("--make-report")
    folder = str(Path(made(said, output)["report-zip"]).parent.parent)
    staging = "/data/local/tmp/report-check"
    with tempfile.TemporaryDirectory() as local:
        plant(local)
        adb("shell", "rm", "-rf", staging)
        adb("push", f"{local}/.", staging)
    # Piped in by the shell: the app itself may not read /data/local/tmp.
    for name in planted(home_folder()):
        target = f"{folder.rstrip('/')}/{name}"
        adb("shell", f"cat {staging}/{name} | run-as {ANDROID_PACKAGE} sh -c "
                     f"'mkdir -p \"$(dirname {target})\" && cat > {target}'")
    adb("shell", "rm", "-rf", "/sdcard/Download/Verdite1")
    said, output = android_run("--make-report --hand-over")
    made(said, output)
    zip_name = Path(said["report-zip"]).name
    # logcat cuts a line past about 4000 bytes: the link's start is checked here, all of it on the desktops.
    check(said["report-url"].startswith(FORM + "template=report.yml"), "not the repository's form")
    check(f"Download/Verdite1/{zip_name}" in said.get("report-status", ""), f"not copied into Downloads: {said}")
    with tempfile.TemporaryDirectory() as local:
        adb("pull", f"/sdcard/Download/Verdite1/{zip_name}", local)
        names = check_zip((Path(local) / zip_name).read_bytes(), None)
    return f"{len(names)} files, copied into Download/Verdite1"


def simctl(*args, timeout=RUN_SECONDS):
    code, output = run(["xcrun", "simctl", *args], timeout=timeout)
    check(code == 0, f"simctl {' '.join(args)}: {output}")
    return output


def ios_run(bundle, *args):
    """The app launched with `args`, its output read until its report lines say it is done (an iOS app
    may stay open after its main returns), then stopped; what it printed."""
    launch = ["xcrun", "simctl", "launch", "--console", "--terminate-running-process", "booted", bundle, *args]
    app = subprocess.Popen(launch, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    lines = []
    reader = threading.Thread(target=lambda: lines.extend(app.stdout), daemon=True)
    reader.start()
    deadline = time.monotonic() + RUN_SECONDS
    while time.monotonic() < deadline and app.poll() is None:
        said = report_lines("".join(lines))
        if "done" in said or "error" in said:
            break
        time.sleep(1)
    run(["xcrun", "simctl", "terminate", "booted", bundle])
    if app.poll() is None:
        app.kill()
    reader.join(timeout=5)
    output = "".join(lines)
    said = report_lines(output)
    check("done" in said or "error" in said, f"the app did not finish {' '.join(args)}:\n" + output[-6000:])
    return output


def ios(app):
    info = plistlib.loads((Path(app) / "Info.plist").read_bytes())
    check(info.get("UIFileSharingEnabled") is True, "Info.plist does not show Documents in the Files app")
    bundle = info["CFBundleIdentifier"]
    simctl("install", "booted", app, timeout=300)
    documents = Path(simctl("get_app_container", "booted", bundle, "data").strip()) / "Documents"
    # A first report, of nothing yet, says where the user folder is: <folder>/reports/<zip>.
    output = ios_run(bundle, "--make-report")
    folder = Path(made(report_lines(output), output)["report-zip"]).parent.parent
    check(folder.resolve() == documents.resolve(), f"the user folder is not Documents: {folder}")
    plant(documents)
    output = ios_run(bundle, "--make-report", "--hand-over")
    said = made(report_lines(output), output)
    zip_path = Path(said["report-zip"])
    check(zip_path.parent.resolve() == (documents / "reports").resolve(), f"the zip is not in Documents/reports: {zip_path}")
    check("Files app" in said.get("report-status", ""), f"the page would not point at the Files app: {said}")
    names = check_zip(zip_path.read_bytes(), None)
    check_link(said["report-url"], zip_path.name, None)
    return f"{len(names)} files in Documents/reports"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("platform", choices=["desktop", "android", "ios"])
    parser.add_argument("path", help="the game binary, the APK or the .app")
    args = parser.parse_args()
    try:
        said = {"desktop": desktop, "android": android, "ios": ios}[args.platform](args.path)
    except (Failed, subprocess.TimeoutExpired) as failure:
        print(f"check_report: FAILED ({args.platform}): {failure}", file=sys.stderr)
        return 1
    print(f"check_report: the report works ({args.platform}: {said})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
