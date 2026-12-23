import pathlib
import sys
import tarfile
import subprocess
import io
import copy

# Ship the original pinned sources alongside the integration scripts.
prefix = "LionDen-source/"
with tarfile.open("LionDen-source.tar.gz", "w:gz") as out:
    with subprocess.Popen(["git", "archive", "--format=tar", "--prefix="+prefix, "HEAD"], stdout=subprocess.PIPE) as proc:
        with tarfile.open(fileobj=proc.stdout, mode="r|") as src:
            for item in src:
                if item.name == prefix + "include/app/version.h":
                    # CI stamps the version after checkout. Preserve the exact
                    # built header, rather than the minimum version in Git.
                    src.extractfile(item).read()
                    data = pathlib.Path("include/app/version.h").read_bytes()
                    generated = copy.copy(item)
                    generated.size = len(data)
                    out.addfile(generated, io.BytesIO(data))
                else:
                    out.addfile(item, src.extractfile(item) if item.isfile() else None)
        if proc.wait():
            sys.exit("git archive failed")
    for name in ("ani3ds", "ffmpeg"):
        archive, = pathlib.Path(".lionden").glob(name+"-*.tar.gz")
        out.add(archive, arcname=prefix+".lionden/"+archive.name)
