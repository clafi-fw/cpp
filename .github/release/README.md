# Application release notes

The Release workflow reads each application's `version.txt`. To supply notes for a version,
place a Markdown file at `release-notes/<version>.md` beside `version.txt`. Start with a
factual summary, then include `### Breaking Changes` and `### What's Changed`. Use the latter
for the applicable **New**, **Improved** and **Fixed** bullets. Include changes in the shared
framework here when they affect the application.

For sections without authored text, the workflow uses commits that touched the application
directory since its previous release tag. It skips version and release-note edits. It reads
breaking changes from
`BREAKING CHANGE:` or `BREAKING-CHANGE:` entries and conventional commit subjects marked with
`!`. A first release links to the history at its tag.

The workflow adds the version, UTC date, download links, verification instructions and changelog
link. Each release has its own `SHA256SUMS.txt` for the Windows ZIP and Linux tarball. A dry run
saves the generated notes and checksums in the `release-notes-and-checksums` workflow artifact.

## Linux symbols

The Linux build writes stripped executables to `bin/` and matching `<App>.debug` files to
`symbols/` under the work directory. The Release workflow saves the symbol files in a separate
`linux-symbols` Actions artifact, grouped by application and version. The release archives
contain the stripped executables. Repository readers can download workflow artifacts until
they expire. Save a copy from the release run for long-term use.

To investigate a crash, place the matching `<App>.debug` beside the executable or in its
`.debug/` subdirectory. GDB checks the file against the executable's debug link. Use the
files from the same build. The symbol file preserves the names and debug information present
in the Release build.
