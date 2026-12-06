"""Build the end-user ZIP (pocket-v1.0.0.zip) from this repository. Needs only Python 3.
   python3 -I scripts/package.py <output directory>"""
import hashlib, os, sys, zipfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = sys.argv[1]
top = "pocket-v1.0.0"
def read(p): return open(os.path.join(root, p), "rb").read()
readme = read("README.md").decode()
readme = readme[:readme.index("<!-- download -->")] + readme[readme.index("<!-- /download -->") + len("<!-- /download -->\n\n"):]   # the repository page only
a = readme.index("## More documentation"); b = readme.index("## License and acknowledgments")
readme = readme[:a] + "## More documentation\n\n[Control reference](docs/CONTROL_REFERENCE.md) · [Audio investigation](docs/audio-suppression-investigation.md) · [Release notes](RELEASE_NOTES.md). Source, build instructions, architecture and test results: the project's repository.\n\n" + readme[b:]
readme = readme.replace("1. Download `pocket-v1.0.0.zip` from the Releases page and check it against the published checksum.", "1. Check `pocket.pack` against `SHA256SUMS.txt` (`shasum -a 256 -c SHA256SUMS.txt` on macOS and Linux).")
readme = readme.replace("[docs/CONTROL_REFERENCE.md](docs/CONTROL_REFERENCE.md)", "[docs/CONTROL_REFERENCE.md](docs/CONTROL_REFERENCE.md)")
install = read("INSTALLATION.md").decode().replace("(cd dist && shasum -a 256 -c SHA256SUMS.txt)", "shasum -a 256 -c SHA256SUMS.txt")
pack = read("dist/pocket.pack")
files = {
    "pocket.pack": pack,
    "README.md": readme.encode(),
    "INSTALLATION.md": install.encode(),
    "KNOWN_LIMITATIONS.md": read("KNOWN_LIMITATIONS.md"),
    "RELEASE_NOTES.md": read("RELEASE_NOTES.md"),
    "LICENSE": read("LICENSE"),
    "NOTICE.md": read("NOTICE.md"),
    "THIRD-PARTY.md": read("THIRD-PARTY.md"),
    "docs/CONTROL_REFERENCE.md": read("docs/CONTROL_REFERENCE.md"),
    "docs/audio-suppression-investigation.md": read("docs/audio-suppression-investigation.md"),
}
files["SHA256SUMS.txt"] = ("%s  pocket.pack\n" % hashlib.sha256(pack).hexdigest()).encode()
os.makedirs(out, exist_ok=True)
path = os.path.join(out, top + ".zip")
with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
    for name in sorted(files):
        i = zipfile.ZipInfo(top + "/" + name, (2026, 1, 1, 0, 0, 0)); i.compress_type = zipfile.ZIP_DEFLATED; i.external_attr = 0o644 << 16
        z.writestr(i, files[name])
open(path + ".sha256", "w").write("%s  %s\n" % (hashlib.sha256(open(path, "rb").read()).hexdigest(), top + ".zip"))
print(path)
