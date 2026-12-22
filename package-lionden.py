import pathlib
import sys
import tarfile
import subprocess
import io

# Ship the original pinned sources alongside the integration scripts.
prefix = "LionDen-source/"
with tarfile.open("LionDen-source.tar.gz", "w:gz") as out:
    with subprocess.Popen(["git", "archive", "--format=tar", "--prefix="+prefix, "HEAD"], stdout=subprocess.PIPE) as proc:
        with tarfile.open(fileobj=proc.stdout, mode="r|") as src:
            for item in src:
                out.addfile(item, src.extractfile(item) if item.isfile() else None)
        if proc.wait():
            sys.exit("git archive failed")
    for name in ("ani3ds", "ffmpeg"):
        archive, = pathlib.Path(".lionden").glob(name+"-*.tar.gz")
        out.add(archive, arcname=prefix+".lionden/"+archive.name)
