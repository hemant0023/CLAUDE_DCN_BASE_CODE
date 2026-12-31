"""On the PC, in ESP32_DCN_BASE_CLAUDE: python3 up3.py. Writes step 30 over step 29 in pieces of 28 s, start it again until it says END. A file that Czarai changed is not written, it is listed as OWN."""
import zipfile,hashlib,io,os,json,time
T0=time.time(); P='ESP32_DCN_BASE/'; S='_to_delete/up4.json'; Z=zipfile.ZipFile('_to_delete/pc_step30.zip'); L=lambda n:{l[66:]:l[:64] for l in Z.read(n).decode().splitlines()}
old,new=L('old.sha'),L('new.sha'); gone=Z.read('gone.txt').decode().split(); z=zipfile.ZipFile(io.BytesIO(Z.read('project.zip'))); st=json.load(open(S)) if os.path.exists(S) else {}
def sha(p):
    try: return hashlib.sha256(open(p,'rb').read()).hexdigest()
    except FileNotFoundError: return None
for k in sorted(set(new)|set(gone)):
    if k in st: continue
    if time.time()-T0>28: break
    h=sha(P+k)
    if k in gone:
        if h==old.get(k): os.makedirs('_to_delete/step29',exist_ok=True); os.replace(P+k,'_to_delete/step29/'+os.path.basename(k)); st[k]='moved'
        else: st[k]='OWN' if h else 'same'
    elif h==new[k]: st[k]='same'
    elif h==old.get(k):
        os.makedirs(os.path.dirname(P+k) or '.',exist_ok=True); d=z.read(k); open(P+k,'wb').write(d); st[k]='written' if sha(P+k)==new[k] else 'BAD'
    else: st[k]='OWN'
json.dump(st,open(S,'w')); from collections import Counter; print(Counter(st.values()),[k for k,v in st.items() if v in('OWN','BAD')],'END' if len(st)==len(set(new)|set(gone)) else 'again')
