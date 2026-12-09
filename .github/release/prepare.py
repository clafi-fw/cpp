import hashlib
import json
import os
import re
import subprocess
from datetime import datetime, timezone
from pathlib import Path


CHANGE_LABELS = {"feat": "New", "add": "New", "fix": "Fixed", "fixes": "Fixed",
                 "improve": "Improved", "perf": "Improved"}


def git(*args):
    return subprocess.check_output(["git", *args], encoding="utf-8")


def previous_tag(app, version, revision):
    prefix = f"{app}-v"
    tags = git("tag", "--merged", revision, "--sort=-version:refname", "--list", prefix + "*")
    current = tuple(map(int, version.split(".")))
    for tag in tags.splitlines():
        number = tag.removeprefix(prefix)
        if re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", number) and tuple(map(int, number.split("."))) < current:
            return tag
    return None


def change_notes(app, directory, version, previous, revision, repository):
    breaking = []
    changes = []
    summary = f"This is the first Windows and Linux release of {app}."
    if previous:
        history = git("log", "--no-merges", "--format=%H%x00%s%x00%b", "-z",
                      f"{previous}..{revision}", "--", directory.as_posix(),
                      f":(exclude){directory.as_posix()}/version.txt",
                      f":(exclude){directory.as_posix()}/release-notes/**")
        fields = history.split("\0")[:-1]
        for start in range(0, len(fields), 3):
            commit, subject, body = fields[start:start + 3]
            if not changes:
                summary = f'The latest change recorded for {app} is “{subject}”.'
            reference = f"([{commit[:8]}]({repository}/commit/{commit}))"
            verb = re.match(r"\w+", subject)
            label = CHANGE_LABELS.get(verb[0].lower()) if verb else None
            prefix = f"**{label}:** " if label else ""
            changes.append(f"* {prefix}{subject} {reference}")
            notices = re.findall(r"^BREAKING[ -]CHANGE:[ \t]*(\S[^\n]*(?:\n[ \t]+[^\n]+)*)",
                                 body, flags=re.MULTILINE)
            if not notices and re.match(r"^\w+(?:\([^)]*\))?!:", subject):
                notices = [subject.split(":", 1)[1].strip()]
            for notice in notices:
                breaking.append(f"* {' '.join(notice.split())} {reference}")
        if not changes:
            summary = f"{app} {version} rebuilds the application for Windows x64 and Linux x86-64."
            changes.append(f"* Rebuilt from revision [{revision[:8]}]({repository}/commit/{revision}).")
    else:
        changes.append(f"* **New:** Initial release of {app} for Windows and Linux.")

    authored = directory / "release-notes" / f"{version}.md"
    text = authored.read_text(encoding="utf-8-sig") if authored.is_file() else ""
    introduction, _, change_text = f"\n{text.strip()}\n".partition("\n### What's Changed\n")
    introduction, _, breaking_text = introduction.partition("\n### Breaking Changes\n")
    return "\n\n".join([
        introduction.strip() or summary,
        "### Breaking Changes", breaking_text.strip() or "\n".join(breaking) or "None recorded.",
        "### What's Changed", change_text.strip() or "\n".join(changes),
    ])


def prepare(entry, repository, revision, date):
    app, version, tag = entry["app"], entry["version"], entry["tag"]
    previous = previous_tag(app, version, revision)
    content = change_notes(app, Path(entry["dir"]), version, previous, revision, repository)
    windows = f"{app}-{version}-windows-x64.zip"
    linux = f"{app}-{version}-linux-x86_64.tar.gz"
    out = Path("release-metadata") / app
    out.mkdir(parents=True, exist_ok=True)
    checksums = []
    for name in (linux, windows):
        with (Path("dist") / name).open("rb") as archive:
            digest = hashlib.file_digest(archive, "sha256").hexdigest()
        checksums.append(f"{digest}  {name}\n")
    (out / "SHA256SUMS.txt").write_bytes("".join(checksums).encode("ascii"))

    download = f"{repository}/releases/download/{tag}"
    changelog = f"{repository}/compare/{previous}...{tag}" if previous else f"{repository}/commits/{tag}"
    notes = [
        f"## v{version} — {date}", "", content, "", "### Downloads & Verification", "",
        f"* **Windows 10 and 11 (x64):** Unpack the ZIP and run `{app}.exe`. [{windows}]({download}/{windows})",
        f"* **Linux (x86-64, Wayland):** Unpack the archive and run `./{app}` from the extracted folder. "
        "The build requires glibc 2.35 or later and a CPU with AVX2 and FMA. "
        f"Run `./clafi-check.sh` to check your system. [{linux}]({download}/{linux})",
        "* **Verify:** Compare the SHA-256 hash of your download with the entry for its filename in "
        f"[`SHA256SUMS.txt`]({download}/SHA256SUMS.txt).", "",
    ]
    sites = {"WhatsClip": "https://whatsclip.app", "SeeDocs": "https://seedocs.app"}
    if app in sites:
        notes.extend([f"[{app} website]({sites[app]})", ""])
    notes.extend([f"**Full Changelog:** {changelog}", ""])
    (out / "notes.md").write_text("\n".join(notes), encoding="utf-8")


if __name__ == "__main__":
    repository = f"{os.environ['GITHUB_SERVER_URL']}/{os.environ['GITHUB_REPOSITORY']}"
    date = datetime.now(timezone.utc).date()
    for entry in json.loads(os.environ["APPS"]):
        prepare(entry, repository, os.environ["GITHUB_SHA"], date)
