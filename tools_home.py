import os,io,zipfile,hashlib,json,urllib.request,pathlib,shutil
def get(url):
 with urllib.request.urlopen(url,timeout=60) as f:return f.read()
for name,repos in [('makerom',['3DSGuy/Project_CTR']),('bannertool',['Steveice10/bannertool','diasurgical/bannertool'])]:
 if shutil.which(name):continue
 target=pathlib.Path('.home-tools')/name
 for repo in repos:
  try:
   releases=json.loads(get('https://api.github.com/repos/'+repo+'/releases?per_page=30'))
   assets=[a for r in releases if not r['prerelease'] for a in r['assets'] if a['name'].lower().endswith('.zip') and name in a['name'].lower() and ('linux' in a['name'].lower() or a['name'].lower()=='bannertool.zip') and 'arm' not in a['name'].lower()]
   for a in assets:
    print('Descargando',a['browser_download_url'])
    data=get(a['browser_download_url'])
    if a.get('digest') and a['digest']!='sha256:'+hashlib.sha256(data).hexdigest():raise ValueError('Hash incorrecto')
    with zipfile.ZipFile(io.BytesIO(data)) as z:
     for n in z.namelist():
      if n.split('/')[-1]!=name:continue
      x=z.read(n)
      if x[:5]==b'\x7fELF\x02' and x[18:20]==b'\x3e\x00':
       target.parent.mkdir(exist_ok=True);target.write_bytes(x);target.chmod(0o755)
       break
    if target.exists():break
   if target.exists():break
  except Exception as e:print(repo,e)
 if not target.exists():raise SystemExit('Falta '+name+' para Linux x86_64. Instálalo en PATH.')
