# stacks.py FILE [N]: one line per busy thread of a photograph that dscsym.py has named
import re,sys
for b in open(sys.argv[1],errors='replace').read().split('-- where: ')[1:]:
    f=re.findall(r'#\d+ pc (\S+) ?(\S*)',b); top=b.split('\n')[0]
    if len(f)<3 or 'workq_kern' in top: continue
    print('T',b.split()[1],top.split()[4][:60],'|',' < '.join((y or x).replace('`<redacted>','') for x,y in f[:int(sys.argv[2]) if len(sys.argv)>2 else 14])[:700])
