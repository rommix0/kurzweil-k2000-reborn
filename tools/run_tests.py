"""Run all the checks, many at once: python tools/run_tests.py [-j N] [--build build-app] [text | =name | -text]...

Each check runs in its own process, the slowest first (their times of the last run are kept in the build folder), as many
at a time as there are cores. Those that measure time, and k2_rt_tests, run alone at the end. With texts only the checks
whose names hold one of them run, as with the test programs themselves, and k2_rt_tests does not."""
import argparse, concurrent.futures, json, os, pathlib, subprocess, sys, time

ALONE = {"app_no_late_blocks", "app_first_start", "fx_speed"}  # they time themselves: a busy computer fails them


def find(build, name):
    for p in sorted(build.rglob(name + (".exe" if os.name == "nt" else ""))):
        if p.is_file() and os.access(p, os.X_OK) and "CMakeFiles" not in p.parts:
            return p
    sys.exit(f"{name} not found in {build}: build it first")


def run(program, name):
    start = time.monotonic()
    done = subprocess.run([str(program), "=" + name], capture_output=True, text=True, errors="replace")
    took = time.monotonic() - start
    ok = done.returncode == 0 and f"[  OK  ] {name}" in done.stdout
    return name, ok, took, done.stdout + done.stderr


def main():
    args = argparse.ArgumentParser()
    args.add_argument("-j", type=int, default=os.cpu_count() or 4)
    args.add_argument("--build", default="build-app")
    args.add_argument("texts", nargs="*")
    a = args.parse_args()
    build = pathlib.Path(a.build)
    times_file = build / "test-times.json"
    times = json.loads(times_file.read_text()) if times_file.exists() else {}

    programs = [find(build, "k2_tests"), find(build, "k2_app_tests")]
    todo = []  # (program, name)
    for program in programs:
        texts = a.texts or (["app_"] if "app" in program.name else [])  # the app's own "speed" is run by hand
        names = subprocess.run([str(program), "--list", *texts], capture_output=True, text=True).stdout.split()
        todo += [(program, n) for n in names]
    todo.sort(key=lambda t: -times.get(t[1], 1e9))  # unknown ones first: they may be long
    together = [t for t in todo if t[1] not in ALONE]
    alone = [t for t in todo if t[1] in ALONE]

    start, failed, count = time.monotonic(), [], 0

    def finished(name, ok, took, output):
        nonlocal count
        count += 1
        times[name] = took
        if not ok:
            failed.append(name)
            print(output.rstrip())
        print(f"[{count}/{len(todo)}] {'ok  ' if ok else 'FAIL'} {name} ({took:.1f} s)", flush=True)

    with concurrent.futures.ThreadPoolExecutor(a.j) as pool:
        for f in concurrent.futures.as_completed([pool.submit(run, p, n) for p, n in together]):
            finished(*f.result())
    for p, n in alone:
        finished(*run(p, n))
    if not a.texts:
        rt = subprocess.run([str(find(build, "k2_rt_tests"))], capture_output=True, text=True, errors="replace")
        print(rt.stdout.rstrip().splitlines()[-1] if rt.stdout.strip() else "k2_rt_tests: no output")
        if rt.returncode:
            failed.append("k2_rt_tests")
            print(rt.stdout + rt.stderr)

    times_file.write_text(json.dumps(times, indent=0, sort_keys=True))
    print(f"{count - len([f for f in failed if f != 'k2_rt_tests'])} passed, {len(failed)} failed, in {time.monotonic() - start:.0f} s")
    if failed:
        print("Failed: " + " ".join(failed))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
