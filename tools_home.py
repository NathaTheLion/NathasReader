"""Install the exact Linux x86_64 tools used by the successful v0.2.0 build.

Direct release assets avoid unauthenticated GitHub REST API rate limits.
An existing tool on PATH still takes precedence.
"""
import io
import pathlib
import shutil
import time
import urllib.request
import zipfile

TOOLS = {
    'makerom': 'https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.16.1/makerom-linux_x86_64-v0.16.1.zip',
    'bannertool': 'https://github.com/diasurgical/bannertool/releases/download/1.2.0/bannertool.zip',
}


def get(url):
    for attempt in range(3):
        try:
            request = urllib.request.Request(url, headers={'User-Agent': 'NathasReader-build'})
            with urllib.request.urlopen(request, timeout=60) as response:
                return response.read()
        except OSError:
            if attempt == 2:
                raise
            time.sleep(2 ** attempt)


def install(name, url):
    if shutil.which(name):
        return
    target = pathlib.Path('.home-tools') / name
    print('Downloading', url, flush=True)
    data = get(url)
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        for member in archive.namelist():
            if member.split('/')[-1] != name:
                continue
            binary = archive.read(member)
            if binary[:5] != b'\x7fELF\x02' or binary[18:20] != b'\x3e\x00':
                continue
            target.parent.mkdir(exist_ok=True)
            tmp = target.with_suffix('.tmp')
            tmp.write_bytes(binary)
            tmp.chmod(0o755)
            tmp.replace(target)
            return
    raise RuntimeError(f'{name}: Linux x86_64 executable not found in release archive')


if __name__ == '__main__':
    for name, url in TOOLS.items():
        install(name, url)
