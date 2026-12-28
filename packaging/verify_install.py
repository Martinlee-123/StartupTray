"""Static package checks by default. The install test is for a fresh hosted Windows runner."""
import argparse
import ctypes as c
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile
from make_msi import msi, open_db, close, sql, verify

HERE = Path(__file__).resolve().parent
OLD = "StartupTray-v0.9.12-RC1"
NEW = "StartupTray-v0.9.13-RC2"
SETUP = "-Setup-x64.msi"
PORTABLE = "-Portable-x64.zip"
SOURCE = "-Source.zip"
OLD_CODE = "{2457B461-ED28-44F5-9946-21D8EDAF9606}"
NEW_CODE = "{84CF430F-46A2-41C4-9E8E-6B3502AE58BE}"
UPGRADE = "{9A58499E-C86F-4BF7-953B-632708E9421B}"
BASE_SHA = "e9b7d81669e4ef9faf5046fd4ab38eaacf09144d74fac85e21cf0855de23b748"


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def sums(text):
    rows = [line.split("  ", 1) for line in text.splitlines()]
    result = {name: digest for digest, name in rows}
    require(len(rows) == len(result), "Duplicate checksum entry")
    return result


def digest(data):
    return hashlib.sha256(data).hexdigest()


def check_zip(path):
    with zipfile.ZipFile(path) as archive:
        names = sums(archive.read("SHA256SUMS.txt").decode("ascii"))
        require(len(archive.namelist()) == len(names) + 1 and
                set(archive.namelist()) == set(names) | {"SHA256SUMS.txt"}, "Archive manifest mismatch")
        for name, value in names.items():
            require(digest(archive.read(name)) == value, "Archive checksum mismatch")
        if path.name.endswith(PORTABLE):
            return {n: archive.read(n) for n in ("StartupTray.exe", "Start.html")}


def check_packages(folder):
    expected = sums((folder / "SHA256SUMS.txt").read_text("ascii"))
    require(expected[OLD + SETUP] == BASE_SHA, "Unexpected RC 1 installer")
    for name in (OLD + SETUP, NEW + SETUP, NEW + PORTABLE, NEW + SOURCE):
        require(digest((folder / name).read_bytes()) == expected[name], "Checksum mismatch: " + name)
    for name, code, version in [(OLD, OLD_CODE, "0.9.12"), (NEW, NEW_CODE, "0.9.13")]:
        db = open_db(folder / (name + SETUP), 0)
        try:
            props = dict(sql(db, "SELECT @Property@, @Value@ FROM @Property@", read=True))
            require(props["ProductCode"] == code and props["UpgradeCode"] == UPGRADE and
                    props["ProductVersion"] == version and "ALLUSERS" not in props, "Wrong MSI identity")
        finally:
            close(db)
    check_zip(folder / (NEW + SOURCE))
    payload = check_zip(folder / (NEW + PORTABLE))
    with tempfile.TemporaryDirectory() as scratch:
        tmp = Path(scratch)
        src = tmp / "payload"
        src.mkdir()
        for name, data in payload.items():
            (src / name).write_bytes(data)
        verify(folder / (NEW + SETUP), src, tmp)
    print("PASS archive contents, published checksums and both product identities", flush=True)
    return payload


def run_install_test(folder, payload):
    # Reject a personal or self-hosted machine even if the optional switch was supplied.
    require(os.environ.get("GITHUB_ACTIONS") == "true" and os.environ.get("RUNNER_OS") == "Windows" and
            os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted" and
            os.environ.get("GITHUB_REPOSITORY") == "Martinlee-123/StartupTray",
            "Install verification requires a fresh GitHub-hosted Windows runner")
    import winreg
    binary_dir = Path(os.environ["LOCALAPPDATA"]) / "Programs" / "StartupTray"
    exe = binary_dir / "StartupTray.exe"
    help_page = binary_dir / "Start.html"
    programs = c.create_unicode_buffer(260)
    require(c.windll.shell32.SHGetFolderPathW(None, 2, None, 0, programs) == 0, "Start menu unavailable")
    shortcut = Path(programs.value) / "StartupTray.lnk"
    msi.MsiQueryProductStateW.argtypes = [c.c_wchar_p]
    msi.MsiQueryProductStateW.restype = c.c_int
    state = msi.MsiQueryProductStateW
    require(not binary_dir.exists() and not shortcut.exists() and
            state(OLD_CODE) == state(NEW_CODE) == -1, "Runner is not clean")
    system_msi = Path(os.environ["SystemRoot"]) / "System32" / "msiexec.exe"
    with tempfile.TemporaryDirectory() as scratch:
        def invoke(label, action, target, reject=False):
            log = Path(scratch) / (label + ".log")
            result = subprocess.run([str(system_msi), action, str(target), "/qn", "/norestart",
                                     "REBOOT=ReallySuppress", "/L*v", str(log)], timeout=120)
            if reject:
                data = log.read_bytes().replace(b"\0", b"")
                require(result.returncode == 1603 and b"A newer or equal version is installed." in data,
                        "Downgrade was not rejected by the expected launch condition")
            else:
                require(result.returncode == 0, f"{label} failed with MSI code {result.returncode}")
            print("PASS", label, flush=True)

        def installed():
            require(state(NEW_CODE) == 5 and state(OLD_CODE) != 5, "Unexpected product registration")
            require(exe.read_bytes() == payload[exe.name] and help_page.read_bytes() == payload[help_page.name],
                    "Installed files differ from portable package")
            require(shortcut.is_file(), "Missing Start menu shortcut")
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\StartupTray\Installer") as key:
                location, _ = winreg.QueryValueEx(key, "Location")
                require(Path(location) == binary_dir, "Current-user folder mismatch")
            subprocess.run([sys.executable, "-B", str(HERE / "verify_demo.py"), str(exe)],
                           check=True, timeout=60)

        def removed():
            require(not exe.exists() and not help_page.exists() and not shortcut.exists() and
                    state(NEW_CODE) != 5 and state(OLD_CODE) != 5, "Leftover installation")
            try:
                with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\StartupTray\Installer") as key:
                    winreg.QueryValueEx(key, "Location")
            except FileNotFoundError:
                return
            raise RuntimeError("Installer location value was not removed")

        invoke("clean install", "/i", folder / (NEW + SETUP))
        installed()
        invoke("first removal", "/x", NEW_CODE)
        removed()
        invoke("RC 1 install", "/i", folder / (OLD + SETUP))
        require(state(OLD_CODE) == 5 and exe.exists(), "RC 1 missing")
        invoke("RC 1 to RC 2 upgrade", "/i", folder / (NEW + SETUP))
        installed()
        from verify_desktop import check_tray
        check_tray(exe)
        invoke("downgrade protection", "/i", folder / (OLD + SETUP), True)
        installed()
        invoke("final removal", "/x", NEW_CODE)
        removed()
        print("PASS installed program, demo, shortcut and uninstall verification", flush=True)


if __name__ == "__main__":
    require(__debug__, "Do not use -O")
    parser = argparse.ArgumentParser()
    parser.add_argument("--downloads", type=Path, default=HERE.parent / "downloads")
    parser.add_argument("--hosted-install", action="store_true")
    args = parser.parse_args()
    folder = args.downloads.resolve(strict=True)
    data = check_packages(folder)
    if args.hosted_install:
        run_install_test(folder, data)
