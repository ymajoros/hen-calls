# Writes the credit table of the article from data/screening.csv and data/recordings.csv.
import csv
P={'WM2':'not stated','PL1':'Poland (title)','US1':'Honolulu, USA','US2':'Honolulu, USA','CU1':'Amancio, Cuba','US4':'New Jersey, USA','TR1':'Yalova, T\\"urkiye','US3':'Madison, USA','KH2':'Thma Bang, Cambodia','KH1':'Thma Bang, Cambodia','TH1':'Huai Thap Khrua, Thailand','US5':'Pittsburgh, USA','DE2':'Freising, Germany','DE1':'Freising, Germany'}
A={'WM2':'alys (PDSounds)','PL1':'Nokia ST','US1':'user damienxw','US2':'user damienxw','CU1':'user relrelrelrel','US4':'user schoenitz','TR1':'user Mehmet','US3':'user miel00','KH1':'Gerard Chartier','KH2':'Gerard Chartier','TH1':'Sam Hambly','US5':'Connor Sites-Bowen','DE1':'Christoph Moning','DE2':'Christoph Moning'}
L={'cc0':'CC0','cc-by':'CC BY','Public domain':'Public domain'}
S={r['code']:r for r in csv.DictReader(open('data/screening.csv')) if r['code']};o=[]
for r in csv.DictReader(open('data/recordings.csv')):
    s=S[r['code']];i=('\\href{%s}{Commons}'%s['url']) if 'Commons' in s['source'] else '\\href{%s}{iNat.\\ %s}'%(s['url'],s['item'])
    o.append(' & '.join([r['code'],'junglefowl' if r['taxon']=='junglefowl' else 'domestic',r['sex'],P[r['code']],A[r['code']],L.get(s['licence'],s['licence']),i])+r' \\')
open('results/table_credits.tex','w').write('\n'.join(o)+'\n')
