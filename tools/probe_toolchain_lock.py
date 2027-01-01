#!/usr/bin/env python3
"""Produce an observed tool inventory; never report an unavailable tool as locked."""
import argparse
import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def observe(name, version_args):
    path = shutil.which(name)
    if not path:
        return {"state": "MISSING", "path": None, "version_output": None}
    try:
        completed = subprocess.run([path, *version_args], capture_output=True,
                                   timeout=10, check=False, text=True)
        output = (completed.stdout + completed.stderr).strip().splitlines()[:8]
        return {"state": "PRESENT" if completed.returncode == 0 else "UNVERIFIED",
                "path": str(Path(path).resolve()),
                "sha256": sha256(Path(path).resolve()),
                "version_output": output, "exit_code": completed.returncode}
    except (OSError, subprocess.TimeoutExpired) as e:
        return {"state": "UNVERIFIED", "path": path, "error": str(e)}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--env-doc", type=Path, required=True)
    p.add_argument("--intake", type=Path)
    a = p.parse_args()
    tools = {name: observe(name, args) for name,args in [
        ("git",["--version"]),("g++",["--version"]),("gcc",["--version"]),
        ("cmake",["--version"]),("ninja",["--version"]),("clang++",["--version"]),
        ("java",["-version"]),("javac",["-version"]),("gradle",["--version"]),
        ("adb",["version"]),("sdkmanager",["--version"]),("zstd",["--version"]),
        ("readelf",["--version"]),("rclone",["version"]),
    ]}
    sdk = Path(os.environ.get("ANDROID_SDK_ROOT","/nonexistent"))
    ndk = Path(os.environ.get("ANDROID_NDK_HOME","/nonexistent"))
    props = ndk / "source.properties"
    revision = None
    if props.is_file():
        for line in props.read_text().splitlines():
            if line.startswith("Pkg.Revision"):
                revision = line.split("=",1)[1].strip()
    clang = ndk/"toolchains/llvm/prebuilt/linux-x86_64/bin/clang++"
    android = {"ndk_required":"27.2.12479018","ndk_observed":revision,
               "ndk_clang_exists":clang.is_file(),"sdk_android34_exists":(sdk/"platforms/android-34/android.jar").is_file(),
               "build_tools_34_exists":(sdk/"build-tools/34.0.0/zipalign").is_file()}
    intake = json.loads(a.intake.read_text()) if a.intake else None
    host_ok = all(tools[t]["state"] == "PRESENT" for t in ("g++","cmake","ninja"))
    apk_ok = (revision==android["ndk_required"] and android["ndk_clang_exists"]
              and android["sdk_android34_exists"] and android["build_tools_34_exists"]
              and all(tools[t]["state"]=="PRESENT" for t in ("java","javac","gradle")))
    result={"schema_version":1,"collected_at":dt.datetime.now(dt.timezone.utc).isoformat(),
            "status":"OBSERVED_COMPLETE" if host_ok and apk_ok else "PARTIAL_BLOCKED",
            "host_cmake_ninja_ready":host_ok,"android_toolchain_ready":apk_ok,
            "tools":tools,"android":android,"verified_toolpool_intake":intake}
    a.out.parent.mkdir(parents=True,exist_ok=True)
    a.out.write_text(json.dumps(result,indent=2,ensure_ascii=False)+"\n")
    rows = ["# Observed environment", "", f"Tool lock: **{result['status']}**",
            "", "| Tool | State | Path |", "|---|---|---|"]
    rows += [f"| {n} | {v['state']} | {v.get('path') or '—'} |" for n,v in tools.items()]
    rows += ["",f"Host CMake/Ninja: {host_ok}",f"Android SDK/NDK/Gradle: {apk_ok}",
             "", "Observed presence is not APK or device acceptance. Unavailable items remain blocked.",
             "Host direct GCC testing is separately recorded in artifacts/."]
    a.env_doc.write_text("\n".join(rows)+"\n")
    print(result["status"])

if __name__ == "__main__": main()
