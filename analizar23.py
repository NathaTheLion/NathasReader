"""Summarise Manga3DS console logs without extracting the archive."""
import sys
import re
import tarfile
import statistics
from collections import Counter

def read(archive, pattern):
    for member in archive:
        if member.isfile() and re.fullmatch(pattern,member.name.rsplit('/',1)[-1]):
            with archive.extractfile(member) as f:
                for line in f:
                    line=line.decode('utf-8','replace').strip()
                    if line:
                        yield line.split()[0],dict(re.findall(r'(\w+)=(\S+)',line))

def report(filename):
    turns=[];opens=[];events=Counter();current=None
    with tarfile.open(filename,'r:gz') as archive:
        for kind,row in read(archive,r'audit(?:19|20|21|22|23)\.log'):
            stage=row.get('stage','')
            events[stage]+=1
            if kind=='turn' and stage=='ready':
                turns.append(int(row['wait_ms']))
            elif kind=='opening' and stage=='begin':
                current=row
            elif kind=='opening' and stage in ('draw','cancel'):
                if current is None or current.get('id')!=row.get('id'):
                    continue
                elapsed=int(row['elapsed_ms'])
                if stage=='draw':
                    opens.append(elapsed)
                    print(f"{current['origin']} · índice de página {row['page']} · {elapsed} ms")
                else:
                    print(f"{current['origin']} · {row.get('reason','cancel')} · {elapsed} ms")
                current=None
    if opens:
        print(f"Aperturas completas {len(opens)} · mediana {statistics.median(opens):g} ms")
    if turns:
        print(f"Cambios de hasta 5 ms {sum(t<=5 for t in turns)}/{len(turns)} · mediana {statistics.median(turns):g} ms")
    print(f"Imágenes recuperadas del menú {events['menu_hit']} · hilos conservados {events['worker_retained']} · fallos de índice {events['index_failed']}")
    print(f"Recuperaciones de índice {events['repair_ok']} · reinicios {events['transient_restart']} · hilos conservados en la apertura {events['transient_kept']}")
    with tarfile.open(filename,'r:gz') as archive:
        codes=Counter(row.get('curl') for kind,row in read(archive,r'audit(?:19|20|21|22|23)_http\.log') if kind=='transfer19')
    if codes:
        print(f"Transferencias del lector · curl 0 {codes['0']} · canceladas {codes['42']} · timeout {codes['28']}")
    with tarfile.open(filename,'r:gz') as archive:
        for kind,row in read(archive,r'audit23_http\.log'):
            if kind=='probe23':
                source={'K':'MangaKatana','P':'MangaPill'}.get(row.get('provider'),'?')
                print(f"{source} · {row.get('stage')} · {row.get('ms')} ms · HTTP {row.get('status')} · curl {row.get('curl')}")
if __name__=='__main__':
    report(sys.argv[1])
