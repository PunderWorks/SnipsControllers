import subprocess

Import("env")

# The firmware version itself is FIRMWARE_SEMVER in include/firmware_version.h.
# This adds what only the build can know: the commit it came from (for the
# boot log) and whether the working tree had uncommitted changes, which
# turns the shown version into "<semver>-dev".


def git(*args):
    return subprocess.run(
        ["git", *args],
        cwd=env["PROJECT_DIR"],
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
    )


def commit_and_dirty():
    try:
        head = git("rev-parse", "--short", "HEAD")
        if head.returncode != 0:
            return "unknown", True
        # Tracked files only, like `git describe --dirty`: a stray untracked
        # file doesn't make a build "-dev".
        dirty = git("diff", "--quiet", "HEAD").returncode != 0
        return head.stdout.decode().strip(), dirty
    except Exception:
        # No git: can't show the build matches a commit, so call it -dev.
        return "unknown", True


commit, dirty = commit_and_dirty()
env.Append(CPPDEFINES=[("FIRMWARE_COMMIT", '\\"%s\\"' % commit)])
if dirty:
    env.Append(CPPDEFINES=["FIRMWARE_DIRTY"])
