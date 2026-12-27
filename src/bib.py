# Builds references.bib from Crossref records. Input: data/references.txt, one "key DOI [year]" per line.
import json,re,sys,time,urllib.request as u,urllib.parse as q,concurrent.futures as c,html
L=[l.split() for l in open('data/references.txt') if l.strip() and l[0]!='#']
def get(e):
    for k in range(4):
        try:return json.load(u.urlopen(u.Request('https://api.crossref.org/works/'+q.quote(e[1],safe=''),headers={'User-Agent':'research-script/1.0'}),timeout=25))['message']
        except Exception as x:err=x;time.sleep(1.5*(k+1))
    print('MISSING',e,err,file=sys.stderr)
def t(s):
    s=html.unescape(html.unescape(s));s=re.sub(r'</?(i|em|b|sup|sub|scp)[^>]*>','',s);s=re.sub(r'<[^>]+>','',s);s=re.sub(r'\s+',' ',s).strip()
    for a,b in(('&',r'\&'),('%',r'\%'),('_',r'\_'),('#',r'\#'),('\u2010','-'),('\u2011','-'),('\u2013','--'),('\u2014','---'),('\u2019',"'"),('\u2018','`'),('\u201c','``'),('\u201d',"''"),('\u00a0',' ')):s=s.replace(a,b)
    return s
def nm(a):
    f=lambda s:' '.join(w.capitalize() if len(w)>3 and w.isupper() else w for w in t(s).split())
    return f"{f(a['family'])}, {re.sub(r'(?<=[.])[a-z](?=[.]|$)',lambda m:m[0].upper(),f(a.get('given','')))}" if 'family' in a else '{'+t(a.get('name',''))+'}'
with c.ThreadPoolExecutor(5) as p:R=list(p.map(get,L))
# Crossref records with typographic slips, or online dates instead of print dates (checked against PubMed or the publisher).
KZ='Realistic three-dimensional avian vocal tract model demonstrates how shape affects sound filtering ({\\em Passer domesticus})'
FIX={'Konishi1963':{'title':'The Role of Auditory Feedback in the Vocal Behavior of the Domestic Fowl'},'Wilden1998':{'title':'Subharmonics, Biphonation, and Deterministic Chaos in Mammal Vocalization'},'Aubin2000':{'title':'Penguins use the two-voice system to recognize each other'},
'Krakauer2009':{'title':'Vocal and anatomical evidence for two-voiced sound production in the greater sage-grouse {\\em Centrocercus urophasianus}'},'Zollinger2008':{'title':'Two-voice complexity from a single side of the syrinx in northern mockingbird {\\em Mimus polyglottos} vocalizations'},
'Youngren1974':{'title':'Repetitive Vocalizations Evoked by Local Electrical Stimulation of Avian Brains. III. Evoked Activity in the Tracheal Muscles of the Chicken ({\\em Gallus gallus})','year':'1974','volume':'9','number':'6','pages':'393--421'},
'Peek1975':{'title':'Repetitive Vocalizations Evoked by Electrical Stimulation of Avian Brains. IV. Evoked and Spontaneous Activity in Expiratory and Inspiratory Nerves and Muscles of the Chicken ({\\em Gallus gallus})','year':'1975','volume':'12','number':'1-2','pages':'1--41'},
'Collias1987':{'pages':'510--524'},'Kazemi2023':{'title':KZ},'Guei2023':{'title':'ECOGEN: Bird sounds generation using deep learning'},'Soster2025':{'title':'Automated detection of broiler vocalizations: a machine learning approach for broiler chicken vocalization monitoring'},'Karakashian1988':{'title':'Audience effects on alarm calling in chickens ({\\em Gallus gallus})'},'Huber1978':{'title':'Das akustische Ethogramm der adulten H{\\"u}hner','booktitle':'Akustische Ethogramme von H{\\"u}hnern'}}
o=[]
for e,m in zip(L,R):
    if not m:continue
    y=e[2] if len(e)>2 else str((m.get('published-print')or m.get('issued'))['date-parts'][0][0]);ty=m['type'];g=[('author',' and '.join(nm(a) for a in m.get('author',[]))),('title','{'+t(m['title'][0]+(': '+m['subtitle'][0] if m.get('subtitle') and m['subtitle'][0] not in m['title'][0] else ''))+'}'),('year',y)]
    v=t((m.get('container-title')or m.get('institution')and[m['institution'][0]['name']]or[''])[0]);kind='article' if ty in('journal-article','posted-content') else 'inproceedings' if ty in('proceedings-article','book-chapter') else 'misc'
    g+=[('booktitle' if kind=='inproceedings' else 'journal' if kind=='article' else 'howpublished',v or t(m.get('publisher','')))]
    for a,b in(('volume','volume'),('issue','number')):
        if m.get(a):g.append((b,t(m[a])))
    pg=m.get('page')or m.get('article-number')
    if pg:g.append(('pages',re.sub(r'(?<=\d)-(?=\w?\d)','--',pg)))
    g.append(('doi',m['DOI']));F=FIX.get(e[0],{});g=[(a,('{'+F[a]+'}' if a=='title' else F[a]) if a in F else b) for a,b in g]+[(a,b) for a,b in F.items() if a not in dict(g)];o.append(f"@{kind}{{{e[0]},\n"+',\n'.join(f'  {a} = {{{b}}}' for a,b in g if b)+'\n}\n')
    print(e[0],y,'|',g[1][1][:90],'|',v[:40],m.get('volume'),pg)
extra=open('data/references_extra.bib').read() if __import__('os').path.exists('data/references_extra.bib') else ''
import unicodedata
AC={0x300:'`',0x301:"'",0x302:'^',0x303:'~',0x304:'=',0x306:'u',0x307:'.',0x308:'"',0x30a:'r',0x30b:'H',0x30c:'v',0x327:'c',0x328:'k',0x323:'d'}
SP={'\u0142':'{\\l}','\u0141':'{\\L}','\u00f8':'{\\o}','\u00d8':'{\\O}','\u00df':'{\\ss}','\u00e6':'{\\ae}','\u00e5':'{\\aa}','\u0131':'{\\i}'}
def tex(s):
    r=''
    for ch in s:
        d=unicodedata.normalize('NFD',ch)
        if ord(ch)<128:r+=ch
        elif ch in SP:r+=SP[ch]
        elif len(d)==2 and ord(d[1]) in AC:r+='{\\'+AC[ord(d[1])]+'{'+('\\i' if d[0]=='i' else d[0])+'}}'
        else:print('NON-ASCII',repr(ch),file=sys.stderr);r+=ch
    return r
open('references.bib','w').write(tex('\n'.join(o)+'\n'+extra))
